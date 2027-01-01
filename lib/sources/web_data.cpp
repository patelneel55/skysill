#include "web_data.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../third_party/ArduinoJson.h"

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
  if (json.find("\"code\":\"Ok\"") == std::string::npos) return -1;
  // The route's own total comes right before its distance. Its legs come first.
  const size_t legs = json.find("\"weight_name\"");
  const size_t at = json.find("\"duration\":", legs == std::string::npos ? 0 : legs);
  if (at == std::string::npos) return -1;
  const double seconds = std::atof(json.c_str() + at + std::strlen("\"duration\":"));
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
  const double step = std::max(w, h) / static_cast<double>(N), left = x0 + (w - N * step) / 2, top = y0 + (h - N * step) / 2;

  auto out = std::make_shared<Logo>();
  constexpr int kSub = 6;  // samples per LED, each way
  for (int j = 0; j < N; j++)
    for (int i = 0; i < N; i++) {
      double sum[3] = {};
      for (int s = 0; s < kSub * kSub; s++) {
        const int x = static_cast<int>(std::floor(left + (i + (s % kSub + .5) / kSub) * step)), y = static_cast<int>(std::floor(top + (j + (s / kSub + .5) / kSub) * step));
        if (x < 0 || y < 0 || x >= width || y >= height) continue;
        const uint8_t* p = rgba + (y * width + x) * 4;
        const double peak = std::max({p[0], p[1], p[2], uint8_t{1}}), gain = lift && peak < 170 ? 170 / peak : 1;
        for (int k = 0; k < 3; k++) sum[k] += (gain > 20 ? 170 : p[k] * gain) * p[3] / 255;
      }
      for (int k = 0; k < 3; k++) (*out)[(j * N + i) * 3 + k] = static_cast<uint8_t>(std::min(255., sum[k] / (kSub * kSub) + .5));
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
