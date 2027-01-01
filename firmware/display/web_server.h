// Serves the phone page. Its requests arrive on a thread of their own, and wait
// for the drawing loop to answer them, because App belongs to that.
#pragma once
#include <esp_http_server.h>

#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>

#include "app.h"

class WebServer {
 public:
  void begin();
  void answer(App&, Utc now);  // call this from the drawing loop
  // While a phone is on the setup network, any address leads to the page.
  void captive(bool on) { captive_ = on; }

 private:
  struct Waiting {
    Request request;
    Response response;
    bool done = false;
  };
  static esp_err_t handle(httpd_req_t*);
  esp_err_t serve(httpd_req_t*);

  std::mutex mutex_;
  std::condition_variable answered_;
  std::deque<std::shared_ptr<Waiting>> waiting_;
  std::atomic<bool> captive_{false};
};
