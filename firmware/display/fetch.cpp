#include "fetch.h"

#include <esp_crt_bundle.h>
#include <esp_http_client.h>

namespace {
constexpr size_t kMost = 2000000;  // bytes

esp_err_t receive(esp_http_client_event_t* e) {
  auto& job = *static_cast<HttpJob*>(e->user_data);
  if (e->event_id != HTTP_EVENT_ON_DATA) return ESP_OK;
  const int status = esp_http_client_get_status_code(e->client);
  if (status >= 300 && status < 400) return ESP_OK;  // what comes with a redirect is not the answer
  if (job.body.size() + e->data_len > kMost) return ESP_FAIL;
  job.body.append(static_cast<const char*>(e->data), e->data_len);
  return ESP_OK;
}
}  // namespace

void fetch(HttpJob& job) {
  esp_http_client_config_t config = {};
  config.url = job.url.c_str();
  config.user_agent = "skysill-display";
  config.timeout_ms = 15000;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.event_handler = receive;
  config.user_data = &job;
  config.buffer_size = 2048, config.buffer_size_tx = 2048;
  config.disable_auto_redirect = !job.apiKey.empty();  // a key must not go to another server
  const esp_http_client_handle_t client = esp_http_client_init(&config);
  if (!client) return;
  if (!job.apiKey.empty()) esp_http_client_set_header(client, "x-apikey", job.apiKey.c_str());
  const esp_err_t result = esp_http_client_perform(client);
  if (result == ESP_OK) job.status = esp_http_client_get_status_code(client);
  else job.body.clear();
  esp_http_client_cleanup(client);
}
