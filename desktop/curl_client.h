// Web requests for the simulator, through the curl command.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <string>

#include <unistd.h>

#include "http_queue.h"

inline void fetchWithCurl(HttpJob& job) {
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
