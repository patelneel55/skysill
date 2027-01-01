// How the app reaches the internet. The device and the simulator each bring
// their own. `get` returns at once; `done` runs later on the app's own thread,
// with status 0 if there was no answer. Implementations keep requests to the
// same server at least a second apart, which the free services ask for.
#pragma once
#include <functional>
#include <string>

class HttpClient {
 public:
  using Done = std::function<void(int status, const std::string& body)>;
  virtual ~HttpClient() = default;
  // `apiKey` is sent as the x-apikey header, and never to a redirect.
  virtual void get(const std::string& url, Done done, const std::string& apiKey = "") = 0;
};
