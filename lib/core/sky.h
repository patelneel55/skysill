// The sky over home: when the sun is up, and the weather.
#pragma once
#include <cstdint>
#include <vector>

// In minutes of the local day. `rise` can be outside 0 to 1439 far from the
// middle of a time zone. `length` is 0 when the sun stays down, 1440 when it
// stays up.
struct SunTimes {
  int rise = 350, length = 790;
  int set() const { return rise + length; }
  bool up(int minute) const;
};
// Good to a few minutes. `day` counts local days since 1970.
SunTimes sunTimes(double lat, double lon, int64_t day, int utcOffsetSec);

enum class Weather : uint8_t { Clear, Cloudy, Rain, Snow, Storm };

struct Forecast {
  int64_t from = 0;            // the first hour, UTC
  std::vector<Weather> hours;
  Weather at(int64_t utc) const;  // the nearest hour known, or clear when nothing is
};
