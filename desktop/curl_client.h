// Web requests for the simulator, through the curl command. One at a time, and
// to any one server at most one a second, which is what the free services ask for.
#pragma once
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

#include <unistd.h>

#include "http.h"

class CurlClient : public HttpClient {
 public:
  CurlClient() : shared_(std::make_shared<Shared>()) {
    std::thread([shared = shared_] { work(*shared); }).detach();
  }
  ~CurlClient() override {  // a request still running is left to finish, and its answer dropped
    std::lock_guard<std::mutex> lock(shared_->mutex);
    shared_->stop = true;
    shared_->wake.notify_one();
  }

  void get(const std::string& url, Done done, const std::string& apiKey) override {
    std::lock_guard<std::mutex> lock(shared_->mutex);
    shared_->todo.push_back({url, std::move(done), apiKey, 0, ""});
    shared_->wake.notify_one();
  }

  // Hands finished answers over, on the caller's thread.
  void deliver() {
    std::deque<Job> ready;
    {
      std::lock_guard<std::mutex> lock(shared_->mutex);
      ready.swap(shared_->finished);
    }
    for (auto& job : ready) job.done(job.status, job.body);
  }

 private:
  struct Job {
    std::string url;
    Done done;
    std::string apiKey;
    int status;
    std::string body;
  };
  struct Shared {
    std::mutex mutex;
    std::condition_variable wake;
    std::deque<Job> todo, finished;
    bool stop = false;
  };

  static void fetch(Job& job) {
    if (job.url.find_first_of("'\\\n") != std::string::npos) return;  // it goes through a shell
    std::string command = "curl -s -m 15 --max-filesize 2000000 -A skysill-display -w '%{http_code}' ";
    // A key goes in a private file, because anyone on this computer can read a
    // command line. And it must not follow a redirect to another server.
    char file[] = "/tmp/skysill-XXXXXX";
    const int fd = job.apiKey.empty() ? -1 : mkstemp(file);
    if (fd >= 0) {
      const std::string config = "header = \"x-apikey: " + job.apiKey + "\"\n";
      const bool written = write(fd, config.data(), config.size()) == static_cast<ssize_t>(config.size());
      close(fd);
      if (written) command += std::string("-K ") + file + " ";
    } else {
      command += "-L ";
    }
    FILE* pipe = popen((command + "'" + job.url + "'").c_str(), "r");
    if (!pipe) {
      if (fd >= 0) unlink(file);
      return;
    }
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, pipe)) > 0) job.body.append(buf, n);
    const bool failed = pclose(pipe) != 0;
    if (fd >= 0) unlink(file);
    if (failed || job.body.size() < 3) return;
    job.status = std::atoi(job.body.c_str() + job.body.size() - 3);
    job.body.resize(job.body.size() - 3);
  }

  static void work(Shared& s) {
    std::map<std::string, std::chrono::steady_clock::time_point> last;  // by server
    for (;;) {
      Job job;
      {
        std::unique_lock<std::mutex> lock(s.mutex);
        s.wake.wait(lock, [&] { return s.stop || !s.todo.empty(); });
        if (s.stop) return;
        job = std::move(s.todo.front());
        s.todo.pop_front();
      }
      const std::string server = job.url.substr(0, job.url.find('/', 8));
      if (last.count(server)) std::this_thread::sleep_until(last[server] + std::chrono::milliseconds(1100));
      fetch(job);
      last[server] = std::chrono::steady_clock::now();
      {
        std::lock_guard<std::mutex> lock(s.mutex);
        s.finished.push_back(std::move(job));
      }
    }
  }

  std::shared_ptr<Shared> shared_;
};
