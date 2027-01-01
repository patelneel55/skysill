#include "web_server.h"

#include <WiFi.h>

#include <algorithm>
#include <chrono>

#include "form.h"
#include "json.h"

// The files of the page are part of the program. See platformio.ini.
extern const char kPage[] asm("_binary_data_index_html_start"), kPageEnd[] asm("_binary_data_index_html_end");
extern const char kFont[] asm("_binary_data_overpass_woff2_start"), kFontEnd[] asm("_binary_data_overpass_woff2_end");

namespace {
constexpr size_t kLongestForm = 4096;
constexpr char kBusy[] = R"({"error":"The display is busy. Try again in a moment."})";

std::string header(httpd_req_t* r, const char* name) {
  const size_t length = httpd_req_get_hdr_value_len(r, name);
  std::string value(length, 0);
  if (length) httpd_req_get_hdr_value_str(r, name, &value[0], length + 1);
  return value;
}

esp_err_t send(httpd_req_t* r, int status, const char* type, const char* body, size_t length) {
  const std::string line = std::to_string(status) + (status == 200 ? " OK" : " Error");
  httpd_resp_set_status(r, line.c_str());
  httpd_resp_set_type(r, type);
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_send(r, body, static_cast<ssize_t>(length));
}

// The strongest of each name first.
std::string networks() {
  const int found = WiFi.scanNetworks();
  struct Network {
    std::string name;
    int signal;
    bool locked;
  };
  std::vector<Network> all;
  for (int i = 0; i < found; i++) {  // they come strongest first
    const std::string name = WiFi.SSID(i).c_str();
    const bool known = std::any_of(all.begin(), all.end(), [&](const Network& n) { return n.name == name; });
    if (!name.empty() && !known) all.push_back({name, WiFi.RSSI(i), WiFi.encryptionType(i) != WIFI_AUTH_OPEN});
  }
  WiFi.scanDelete();
  JsonWriter j;
  j.array();
  for (const Network& n : all) j.object().field("name", n.name).field("bars", n.signal > -60 ? 3 : n.signal > -72 ? 2 : 1).field("locked", n.locked).end();
  return j.end().text();
}
}  // namespace

void WebServer::begin() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.uri_match_fn = httpd_uri_match_wildcard;
  config.stack_size = 8192;
  config.lru_purge_enable = true;  // phones leave connections open
  httpd_handle_t server = nullptr;
  if (httpd_start(&server, &config) != ESP_OK) {
    log_e("the web server did not start");
    return;
  }
  for (const httpd_method_t method : {HTTP_GET, HTTP_POST}) {
    httpd_uri_t all = {};
    all.uri = "/*", all.method = method, all.handler = handle, all.user_ctx = this;
    httpd_register_uri_handler(server, &all);
  }
}

esp_err_t WebServer::handle(httpd_req_t* r) { return static_cast<WebServer*>(r->user_ctx)->serve(r); }

esp_err_t WebServer::serve(httpd_req_t* r) {
  const auto job = std::make_shared<Waiting>();
  Request& q = job->request;
  const std::string target = r->uri;
  const size_t mark = target.find('?');
  q.method = r->method == HTTP_POST ? "POST" : "GET";
  q.path = target.substr(0, mark);
  q.host = header(r, "Host"), q.origin = header(r, "Origin");
  if (mark != std::string::npos) readForm(target.substr(mark + 1), q.params);

  if (q.method == "GET" && q.path == "/") return send(r, 200, "text/html; charset=utf-8", kPage, kPageEnd - kPage);
  if (q.method == "GET" && q.path == "/overpass.woff2") return send(r, 200, "font/woff2", kFont, kFontEnd - kFont);
  if (q.path.compare(0, 5, "/api/")) {
    if (!captive_) return send(r, 404, "text/plain", "Not found.", 10);
    // Phones look for a page of their own to see if they are online. Sent here
    // instead, they open the setup page by themselves.
    httpd_resp_set_status(r, "302 Found");
    httpd_resp_set_hdr(r, "Location", "http://192.168.4.1/");
    return httpd_resp_send(r, nullptr, 0);
  }
  if (q.method == "GET" && q.path == "/api/networks") {
    const std::string found = networks();
    return send(r, 200, "application/json", found.data(), found.size());
  }

  if (r->content_len > kLongestForm) return send(r, 413, "text/plain", "Too long.", 9);
  std::string form(r->content_len, 0);
  for (size_t at = 0; at < form.size();) {
    const int got = httpd_req_recv(r, &form[at], form.size() - at);
    if (got <= 0) return ESP_FAIL;
    at += got;
  }
  readForm(form, q.params);

  std::unique_lock<std::mutex> lock(mutex_);
  waiting_.push_back(job);
  if (!answered_.wait_for(lock, std::chrono::seconds(10), [&] { return job->done; })) {
    waiting_.erase(std::remove(waiting_.begin(), waiting_.end(), job), waiting_.end());
    lock.unlock();
    return send(r, 503, "application/json", kBusy, sizeof kBusy - 1);
  }
  lock.unlock();
  return send(r, job->response.status, job->response.type.c_str(), job->response.body.data(), job->response.body.size());
}

void WebServer::answer(App& app, Utc now) {
  std::unique_lock<std::mutex> lock(mutex_);
  while (!waiting_.empty()) {
    const auto job = waiting_.front();
    waiting_.pop_front();
    lock.unlock();
    Response response = app.handle(job->request, now);
    lock.lock();
    job->response = std::move(response);
    job->done = true;
    answered_.notify_all();
  }
}
