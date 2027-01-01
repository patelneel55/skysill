// A line of web requests. One at a time, and to any one server at most one a
// second, which is what the free services ask for. The device and the simulator
// each bring a function that does one request, which runs on a thread of its own.
#pragma once
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

#include "http.h"

struct HttpJob {
  std::string url;
  HttpClient::Done done;
  std::string apiKey;
  int status = 0;
  std::string body;
};

class HttpQueue : public HttpClient {
 public:
  using Fetch = void (*)(HttpJob&);  // fills in the status and the body

  explicit HttpQueue(Fetch fetch) : shared_(std::make_shared<Shared>()) {
    std::thread([shared = shared_, fetch] { work(*shared, fetch); }).detach();
  }
  ~HttpQueue() override {  // a request still running is left to finish, and its answer dropped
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
    std::deque<HttpJob> ready;
    {
      std::lock_guard<std::mutex> lock(shared_->mutex);
      ready.swap(shared_->finished);
    }
    for (auto& job : ready) job.done(job.status, job.body);
  }

 private:
  struct Shared {
    std::mutex mutex;
    std::condition_variable wake;
    std::deque<HttpJob> todo, finished;
    bool stop = false;
  };

  static std::string serverOf(const std::string& url) { return url.substr(0, url.find('/', 8)); }

  static void work(Shared& s, Fetch fetch) {
    std::map<std::string, std::chrono::steady_clock::time_point> last;  // by server
    for (;;) {
      HttpJob job;
      {
        std::unique_lock<std::mutex> lock(s.mutex);
        s.wake.wait(lock, [&] { return s.stop || !s.todo.empty(); });
        if (s.stop) return;
        // The first request whose server has had its rest. One slow line must
        // not hold up the others.
        const auto now = std::chrono::steady_clock::now();
        auto next = s.todo.end();
        auto soonest = now + std::chrono::seconds(2);
        for (auto it = s.todo.begin(); it != s.todo.end() && next == s.todo.end(); ++it) {
          const auto l = last.find(serverOf(it->url));
          const auto ready = l == last.end() ? now : l->second + std::chrono::milliseconds(1100);
          if (ready <= now) next = it;
          else soonest = std::min(soonest, ready);
        }
        if (next == s.todo.end()) {
          s.wake.wait_until(lock, soonest);
          continue;
        }
        job = std::move(*next);
        s.todo.erase(next);
      }
      fetch(job);
      last[serverOf(job.url)] = std::chrono::steady_clock::now();
      {
        std::lock_guard<std::mutex> lock(s.mutex);
        s.finished.push_back(std::move(job));
      }
    }
  }

  std::shared_ptr<Shared> shared_;
};
