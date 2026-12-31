// How the app reaches the internet. The device and the simulator each bring
// their own. `get` returns at once; `done` runs later on the app's own thread.
#pragma once
#include <functional>
#include <string>

class HttpClient {
 public:
  virtual ~HttpClient() = default;
  virtual void get(const std::string& url, std::function<void(int status, const std::string& body)> done) = 0;
};
