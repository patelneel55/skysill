#include "web_data.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "../third_party/ArduinoJson.h"
#include "dates.h"
#include "geo.h"
#include "route_maps.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 1024
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../third_party/stb_image.h"
#pragma GCC diagnostic pop

std::string driveUrl(double lat1, double lon1, double lat2, double lon2) {
  char url[160];
  std::snprintf(url, sizeof url, "https://router.project-osrm.org/route/v1/driving/%.3f,%.3f;%.4f,%.4f?overview=false", lon1, lat1, lon2, lat2);
  return url;
}

int driveMinutesFrom(const std::string& json) {
  JsonDocument filter, doc;
  filter["code"] = true;
  filter["routes"][0]["duration"] = true;
  if (deserializeJson(doc, json, DeserializationOption::Filter(filter)) || doc["code"] != "Ok") return -1;
  const double seconds = doc["routes"][0]["duration"] | 0.0;
  return seconds > 0 && seconds < 86400 ? static_cast<int>(std::ceil(seconds / 60)) : -1;
}

std::string logoUrl(const std::string& code) {
  // The first source is best on black, but has only small print for these.
  if (code == "AS" || code == "AF") return "https://pics.avs.io/al_square/64/64/" + code + ".png";
  return "https://www.gstatic.com/flights/airline_logos/70px/" + code + ".png";
}

std::shared_ptr<const Logo> logoFromPng(const std::string& png) {
  int w = 0, h = 0, channels = 0;
  stbi_uc* rgba = stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(png.data()), static_cast<int>(png.size()), &w, &h, &channels, 4);
  if (!rgba) return nullptr;
  auto logo = logoFromPixels(rgba, w, h);
  stbi_image_free(rgba);
  return logo;
}

std::shared_ptr<const Logo> logoFromPixels(const uint8_t* rgba, int width, int height) {
  constexpr int N = 24;
  int x0 = width, y0 = height, x1 = -1, y1 = -1;
  long solid = 0;
  for (int y = 0; y < height; y++)
    for (int x = 0; x < width; x++) {
      const int alpha = rgba[(y * width + x) * 4 + 3];
      solid += alpha > 128;
      if (alpha < 32) continue;
      x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
    }
  if (x1 < 0) return nullptr;
  // Navy on clear looks fine on paper and vanishes on black, so lift it. Logos
  // with a solid background carry their own contrast.
  const bool lift = solid < .85 * width * height;
  const int w = x1 - x0 + 1, h = y1 - y0 + 1;
  const float step = std::max(w, h) / static_cast<float>(N), left = x0 + (w - N * step) / 2, top = y0 + (h - N * step) / 2;

  auto out = std::make_shared<Logo>();
  constexpr int kSub = 6;  // samples per LED, each way
  for (int j = 0; j < N; j++)
    for (int i = 0; i < N; i++) {
      float sum[3] = {};
      for (int s = 0; s < kSub * kSub; s++) {
        const int x = static_cast<int>(std::floor(left + (i + (s % kSub + .5f) / kSub) * step)), y = static_cast<int>(std::floor(top + (j + (s / kSub + .5f) / kSub) * step));
        if (x < 0 || y < 0 || x >= width || y >= height) continue;
        const uint8_t* p = rgba + (y * width + x) * 4;
        const float peak = std::max({p[0], p[1], p[2], uint8_t{1}}), gain = lift && peak < 170 ? 170 / peak : 1;
        for (int k = 0; k < 3; k++) sum[k] += (gain > 20 ? 170 : p[k] * gain) * p[3] / 255;
      }
      for (int k = 0; k < 3; k++) (*out)[(j * N + i) * 3 + k] = static_cast<uint8_t>(std::min(255.f, sum[k] / (kSub * kSub) + .5f));
    }
  return out;
}

std::string forecastUrl(double lat, double lon) {
  char url[200];
  std::snprintf(url, sizeof url, "https://api.open-meteo.com/v1/forecast?latitude=%.1f&longitude=%.1f&hourly=weather_code&past_days=1&forecast_days=2&timeformat=unixtime", lat, lon);
  return url;
}

bool readForecast(const std::string& json, Forecast& out) {
  JsonDocument doc;
  if (deserializeJson(doc, json)) return false;
  const JsonArrayConst times = doc["hourly"]["time"], codes = doc["hourly"]["weather_code"];
  if (!times.size() || times.size() != codes.size()) return false;
  out.from = times[0].as<int64_t>();
  out.hours.clear();
  Weather last = Weather::Clear;
  for (const JsonVariantConst code : codes) {
    if (!code.isNull()) {  // the World Meteorological Organization's numbers
      const int w = code.as<int>();
      last = w <= 1 ? Weather::Clear : w < 51 ? Weather::Cloudy : w >= 95 ? Weather::Storm : (w >= 71 && w <= 77) || w == 85 || w == 86 ? Weather::Snow : Weather::Rain;
    }
    out.hours.push_back(last);
  }
  return true;
}

std::string stationUrl() { return "https://celestrak.org/NORAD/elements/gp.php?CATNR=25544&FORMAT=JSON"; }

bool readOrbit(const std::string& json, Orbit& out) {
  JsonDocument doc;
  if (deserializeJson(doc, json)) return false;
  const JsonVariantConst o = doc[0];
  const std::string epoch = o["EPOCH"] | "";
  Orbit r;
  r.epoch = static_cast<double>(readTime(epoch));
  if (const size_t dot = epoch.find('.'); dot != std::string::npos) r.epoch += std::atof(epoch.c_str() + dot);
  r.turnsPerDay = o["MEAN_MOTION"] | 0.0, r.oval = o["ECCENTRICITY"] | -1.0, r.tilt = o["INCLINATION"] | 0.0;
  r.node = o["RA_OF_ASC_NODE"] | 0.0, r.nearest = o["ARG_OF_PERICENTER"] | 0.0, r.along = o["MEAN_ANOMALY"] | 0.0, r.drag = o["BSTAR"] | 0.0;
  // Anything else is not the station, and the sums would go wrong.
  if (r.epoch <= 0 || r.turnsPerDay < 14 || r.turnsPerDay > 17 || r.oval < 0 || r.oval > .05 || r.tilt < 45 || r.tilt > 60) return false;
  out = r;
  return true;
}

void WebData::ask(const std::string& what, bool forHome, const std::string& url, Utc now, std::function<void(const std::string&)> use) {
  constexpr int kAgain = 600, kOffline = 30;
  if (!http_) return;
  Asked& a = asked_[what];
  if (a.at && now >= a.at && now - a.at < a.wait) return;
  a = {now, kAgain, forHome};
  http_->get(url, [this, what, forHome, version = homeVersion_, use = std::move(use)](int status, const std::string& body) {
    if (forHome && version != homeVersion_) return;
    if (status == 200) return use(body);
    // No answer at all usually means the Wi-Fi is not up yet.
    if (const auto it = asked_.find(what); !status && it != asked_.end()) it->second.wait = kOffline;
  });
}

void WebData::clearHome() {
  hasHome_ = false;
  homeVersion_++;
  drives_.clear();
  forecast_ = {};
  forecastAt_ = 0;
  for (auto it = asked_.begin(); it != asked_.end();) it = it->second.forHome ? asked_.erase(it) : std::next(it);
}

void WebData::setHome(double lat, double lon) {
  clearHome();
  hasHome_ = true;
  lat_ = lat, lon_ = lon;
}

void WebData::forget() {
  clearHome();
  logos_.clear();
  asked_.clear();
}

Drive WebData::drive(const std::string& airport) const {
  if (const auto it = drives_.find(airport); it != drives_.end()) return {it->second, true};
  Airport a;
  if (!hasHome_ || !findAirport(airport, a)) return {};
  const double road = milesBetween(lat_, lon_, a.lat, a.lon) * 1.3;
  if (road > 250) return {};  // nobody drives that far to pick someone up
  return {static_cast<int>(std::ceil((10 + road / 40 * 60) / 5)) * 5, false};
}

void WebData::askDrive(const std::string& airport, Utc now) {
  const Drive known = drive(airport);
  Airport a;
  if (known.routed || known.minutes < 0 || !findAirport(airport, a)) return;
  ask("drive " + airport, true, driveUrl(lat_, lon_, a.lat, a.lon), now, [this, airport](const std::string& body) {
    if (const int minutes = driveMinutesFrom(body); minutes > 0) drives_[airport] = minutes;
  });
}

std::shared_ptr<const Logo> WebData::logo(const std::string& airline) const {
  const auto it = logos_.find(airline);
  return it == logos_.end() ? nullptr : it->second;
}

void WebData::askLogo(const std::string& airline, Utc now) {
  if (airline.size() != 2 || logos_.count(airline)) return;
  ask("logo " + airline, false, logoUrl(airline), now, [this, airline](const std::string& body) {
    if (auto logo = logoFromPng(body)) logos_[airline] = logo;
  });
}

void WebData::askForecast(Utc now) {
  constexpr Utc kFresh = 1800;
  if (!hasHome_ || (forecastAt_ && now >= forecastAt_ && now - forecastAt_ < kFresh)) return;
  ask("weather", true, forecastUrl(lat_, lon_), now, [this, now](const std::string& body) {
    Forecast f;
    if (readForecast(body, f)) forecast_ = std::move(f), forecastAt_ = now;
  });
}

void WebData::askStation(Utc now) {
  constexpr Utc kFresh = 86400;
  if (stationAt_ && now >= stationAt_ && now - stationAt_ < kFresh) return;
  ask("station", false, stationUrl(), now, [this, now](const std::string& body) {
    if (readOrbit(body, station_)) stationAt_ = now;
  });
}
