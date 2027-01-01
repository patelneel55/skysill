#include "sky.h"

#include <algorithm>
#include <cmath>

bool SunTimes::up(int minute) const { return ((minute - rise) % 1440 + 1440) % 1440 < length; }

// The sunrise equation. See https://en.wikipedia.org/wiki/Sunrise_equation
SunTimes sunTimes(double lat, double lon, int64_t day, int utcOffsetSec) {
  constexpr double rad = 3.14159265358979323846 / 180;
  const double n = static_cast<double>(day) - 10957 + .0008 - lon / 360;  // days since noon on 1 January 2000
  const double anomaly = std::fmod(357.5291 + .98560028 * n, 360) * rad;
  const double center = 1.9148 * std::sin(anomaly) + .02 * std::sin(2 * anomaly) + .0003 * std::sin(3 * anomaly);
  const double along = std::fmod(anomaly / rad + center + 180 + 102.9372, 360) * rad;
  const double noonUtc = 720 - lon * 4 + 1440 * (.0053 * std::sin(anomaly) - .0069 * std::sin(2 * along));
  const double tilt = std::asin(std::sin(along) * std::sin(23.4397 * rad));
  // The sun counts as up once its top edge shows, bent a little by the air.
  const double c = (std::sin(-.833 * rad) - std::sin(lat * rad) * std::sin(tilt)) / (std::cos(lat * rad) * std::cos(tilt));
  const double noon = noonUtc + utcOffsetSec / 60.0;
  const double half = c >= 1 ? 0 : c <= -1 ? 720 : std::acos(c) / rad * 4;
  return {static_cast<int>(std::lround(noon - half)), static_cast<int>(std::lround(half * 2))};
}

Weather Forecast::at(int64_t utc) const {
  if (hours.empty()) return Weather::Clear;
  const int64_t i = (utc - from + 1800) / 3600;
  return hours[static_cast<size_t>(std::clamp<int64_t>(i, 0, static_cast<int64_t>(hours.size()) - 1))];
}
