#include "network.h"

#include <ESPmDNS.h>
#include <WiFi.h>
#include <esp_random.h>

namespace {
constexpr uint32_t kTryMs = 20000, kAgainMs = 60000;
constexpr uint32_t kGoodbyeMs = 15000;  // for the phone to hear that it worked
}  // namespace

void Network::begin() {
  saved_.begin("wifi", false, "saved");
  name_ = saved_.getString("name", "").c_str();
  password_ = saved_.getString("password", "").c_str();
  WiFi.persistent(false);  // a password is only kept once it has worked
  WiFi.setHostname("skysill");
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  if (!name_.empty()) join(name_, password_);
  configTime(0, 0, "pool.ntp.org", "time.google.com");
}

std::string Network::newPassword() {
  std::string digits;
  for (int i = 0; i < 8; i++) digits += static_cast<char>('0' + esp_random() % 10);
  return digits;
}

void Network::forget() {
  saved_.clear();
  name_.clear(), password_.clear();
  WiFi.disconnect();
}

void Network::join(const std::string& name, const std::string& password) {
  WiFi.disconnect();
  WiFi.begin(name.c_str(), password.empty() ? nullptr : password.c_str());
  since_ = millis();
}

void Network::hotspot(bool on, const std::string& password) {
  if (on == hotspot_ && (!on || password == setupPassword_)) return;
  hotspot_ = on;
  setupPassword_ = password;
  if (!on) {
    dns_.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    return;
  }
  if (WiFi.status() != WL_CONNECTED) WiFi.disconnect();  // it cannot look for networks while it keeps trying one
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(kSetupNetwork, password.c_str());
  dns_.start(53, "*", WiFi.softAPIP());
}

bool Network::step(App& app) {
  const uint32_t now = millis();
  const bool online = WiFi.status() == WL_CONNECTED;

  if (app.setup() == Setup::Connecting && !joining_) {
    joining_ = true;
    join(app.wifiName(), app.wifiPassword());
  } else if (joining_) {
    // What it was on before can still be there for a moment.
    const bool there = online && now - since_ > 500 && app.wifiName() == WiFi.SSID().c_str();
    if (there) {
      name_ = app.wifiName(), password_ = app.wifiPassword();
      saved_.putString("name", name_.c_str());
      saved_.putString("password", password_.c_str());
    }
    if (there || now - since_ > kTryMs) {
      joining_ = false;
      app.wifiResult(there);
      if (!there) {
        WiFi.disconnect();
        if (app.setup() == Setup::Done) join(name_, password_);
      }
    }
  } else if (online) {
    since_ = now;
  } else if (!name_.empty() && app.setup() != Setup::NeedsWifi && now - since_ > kAgainMs) {
    join(name_, password_);
  }

  if (online && !announced_) announced_ = MDNS.begin("skysill") && MDNS.addService("http", "tcp", 80);

  // The setup network stays until the display is online, and a little longer.
  const bool asking = app.setup() == Setup::NeedsWifi || (app.setup() == Setup::Connecting && hotspot_);
  if (asking) finished_ = now;
  if (asking) hotspot(true, app.setupPassword());
  else if (hotspot_ && now - finished_ > kGoodbyeMs) hotspot(false, "");
  if (hotspot_) dns_.processNextRequest();
  return hotspot_;
}
