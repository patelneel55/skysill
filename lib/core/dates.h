// Dates as the web services write them. Everything is UTC.
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>

inline int64_t daysSince1970(int y, int m, int d) {
  y -= m <= 2;
  const int era = y / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * int64_t{146097} + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

// "2026-12-31" or "2026-12-31T07:15:44Z". 0 if it is neither.
inline int64_t readTime(const std::string& s) {
  int y = 0, mo = 0, d = 0, h = 0, mi = 0, sec = 0;
  const int n = std::sscanf(s.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &d, &h, &mi, &sec);
  if (n < 3 || mo < 1 || mo > 12 || d < 1 || d > 31) return 0;
  return daysSince1970(y, mo, d) * 86400 + h * 3600 + mi * 60 + sec;
}

inline std::string writeTime(int64_t t) {
  const int64_t z = t / 86400 + 719468;
  const int era = static_cast<int>(z / 146097), doe = static_cast<int>(z - era * int64_t{146097});
  const int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  const int d = doy - (153 * mp + 2) / 5 + 1, m = mp + (mp < 10 ? 3 : -9), y = yoe + era * 400 + (m <= 2), s = static_cast<int>(t % 86400);
  char buf[40];
  std::snprintf(buf, sizeof buf, "%04d-%02d-%02dT%02d:%02d:%02dZ", y, m, d, s / 3600, s / 60 % 60, s % 60);
  return buf;
}
