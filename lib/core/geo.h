// Distances and directions on the globe, in miles and degrees.
#pragma once
#include <algorithm>
#include <cmath>

constexpr double kRad = 3.14159265358979323846 / 180;

inline double milesBetween(double lat1, double lon1, double lat2, double lon2) {
  const double a = std::pow(std::sin((lat2 - lat1) * kRad / 2), 2) +
                   std::cos(lat1 * kRad) * std::cos(lat2 * kRad) * std::pow(std::sin((lon2 - lon1) * kRad / 2), 2);
  return 3959 * 2 * std::asin(std::min(1.0, std::sqrt(a)));
}

// 0 is north, 90 is east.
inline double bearingTo(double lat1, double lon1, double lat2, double lon2) {
  const double d = (lon2 - lon1) * kRad, y = std::sin(d) * std::cos(lat2 * kRad);
  const double x = std::cos(lat1 * kRad) * std::sin(lat2 * kRad) - std::sin(lat1 * kRad) * std::cos(lat2 * kRad) * std::cos(d);
  return std::fmod(std::atan2(y, x) / kRad + 360, 360);
}
