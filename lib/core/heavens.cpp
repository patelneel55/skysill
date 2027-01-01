#include "heavens.h"

#include <algorithm>
#include <cmath>

#include "geo.h"

namespace {
double sind(double a) { return std::sin(a * kRad); }
double cosd(double a) { return std::cos(a * kRad); }
double turn(double a) { return a - 360 * std::floor(a / 360); }
double dayNumber(double utc) { return utc / 86400 - 10957.5; }  // since noon on 1 January 2000

// From JPL's "Keplerian elements for approximate positions of the major
// planets", for the years 1800 to 2050.
struct Path {
  double size, oval, tilt, longitude, nearest, node;  // at the start of 2000
  double longitudeRate, nearestRate, nodeRate;        // in a century
};
constexpr Path kEarth = {1.00000261, .01671123, 0, 100.46457166, 102.93768193, 0, 35999.37244981, .32327364, 0};
constexpr Path kPaths[kPlanetCount] = {
    {.38709927, .20563593, 7.00497902, 252.2503235, 77.45779628, 48.33076593, 149472.67411175, .16047689, -.12534081},
    {.72333566, .00677672, 3.39467605, 181.9790995, 131.60246718, 76.67984255, 58517.81538729, .00268329, -.27769418},
    {1.52371034, .0933941, 1.84969142, -4.55343205, -23.94362959, 49.55953891, 19140.30268499, .44441088, -.29257343},
    {5.202887, .04838624, 1.30439695, 34.39644051, 14.72847983, 100.47390909, 3034.74612775, .21252668, .20469106},
    {9.53667594, .05386179, 2.48599187, 49.95424423, 92.59887831, 113.66242448, 1222.49362201, -.41897216, -.28867794}};

struct Place3 { double x, y, z; };
Place3 around(const Path& p, double day) {
  const double century = day / 36525, nearest = p.nearest + p.nearestRate * century, node = p.node + p.nodeRate * century;
  const double mean = turn(p.longitude + p.longitudeRate * century - nearest);
  double e = mean + p.oval / kRad * sind(mean);
  for (int i = 0; i < 4; i++) e -= (e - p.oval / kRad * sind(e) - mean) / (1 - p.oval * cosd(e));
  const double x = p.size * (cosd(e) - p.oval), y = p.size * std::sqrt(1 - p.oval * p.oval) * sind(e), w = nearest - node;
  const double X = x * cosd(w) - y * sind(w), Y = x * sind(w) + y * cosd(w);
  return {X * cosd(node) - Y * cosd(p.tilt) * sind(node), X * sind(node) + Y * cosd(p.tilt) * cosd(node), Y * sind(p.tilt)};
}

// From the plane that the earth goes around in, to the one of its equator.
Spot fromEcliptic(const Place3& p) {
  constexpr double kTilt = 23.4393;
  const double y = p.y * cosd(kTilt) - p.z * sind(kTilt), z = p.y * sind(kTilt) + p.z * cosd(kTilt);
  return {turn(std::atan2(y, p.x) / kRad), std::atan2(z, std::hypot(p.x, y)) / kRad};
}
Spot fromEcliptic(double lon, double lat) { return fromEcliptic(Place3{cosd(lat) * cosd(lon), cosd(lat) * sind(lon), sind(lat)}); }

double sunLongitude(double d) {
  const double g = 357.529 + .98560028 * d;
  return turn(280.459 + .98564736 * d + 1.915 * sind(g) + .02 * sind(2 * g));
}
double moonLongitude(double d) {
  const double M = 134.963 + 13.064993 * d, F = 93.272 + 13.22935 * d, D = 297.85 + 12.190749 * d, S = 357.529 + .9856 * d;
  return turn(218.316 + 13.176396 * d + 6.289 * sind(M) + 1.274 * sind(2 * D - M) + .658 * sind(2 * D) + .214 * sind(2 * M) - .186 * sind(S) - .114 * sind(2 * F));
}
double moonLatitude(double d) {
  const double M = 134.963 + 13.064993 * d, F = 93.272 + 13.22935 * d;
  return 5.128 * sind(F) + .281 * sind(M + F) + .278 * sind(M - F);
}
}  // namespace

Spot planetAt(Planet planet, double utc) {
  const double d = dayNumber(utc);
  const Place3 p = around(kPaths[static_cast<int>(planet)], d), e = around(kEarth, d);
  return fromEcliptic(Place3{p.x - e.x, p.y - e.y, p.z - e.z});
}
Spot sunAt(double utc) { return fromEcliptic(sunLongitude(dayNumber(utc)), 0); }
Spot moonAt(double utc) { return fromEcliptic(moonLongitude(dayNumber(utc)), moonLatitude(dayNumber(utc))); }
double moonPhase(double utc) { return turn(moonLongitude(dayNumber(utc)) - sunLongitude(dayNumber(utc))); }
int moonLitPercent(double phase) { return static_cast<int>(std::floor((1 - cosd(phase)) * 50 + .5)); }
double siderealAngle(double utc) { return turn(280.46062 + 360.98564737 * dayNumber(utc)); }

Look lookFrom(const HomeSpot& home, const Spot& s, double utc) {
  const double h = siderealAngle(utc) + home.lon - s.ra;
  const double up = std::asin(std::clamp(sind(s.dec) * sind(home.lat) + cosd(s.dec) * cosd(home.lat) * cosd(h), -1.0, 1.0)) / kRad;
  return {up, turn(std::atan2(-sind(h) * cosd(s.dec), sind(s.dec) * cosd(home.lat) - cosd(s.dec) * sind(home.lat) * cosd(h)) / kRad)};
}

// Within a day, only the turning of the earth matters much. So each step takes
// two cosines, and not the whole sum: this has to be quick on the ESP32.
Viewing nextViewing(const HomeSpot& home, const Spot& s, Utc now, double lowest) {
  constexpr int kStep = 900, kSteps = 96;
  constexpr double kDark = -6;  // where the sun is when the first stars show
  const Spot sun = sunAt(static_cast<double>(now) + 43200);
  struct Arc {
    double base, swing, from, needed;
    double at(double angle) const { return base + swing * cosd(angle - from); }
  };
  const Arc it = {sind(s.dec) * sind(home.lat), cosd(s.dec) * cosd(home.lat), s.ra, sind(lowest)};
  const Arc day = {sind(sun.dec) * sind(home.lat), cosd(sun.dec) * cosd(home.lat), sun.ra, sind(kDark)};
  const double start = siderealAngle(static_cast<double>(now)) + home.lon;
  Viewing v;
  for (int k = 0; k <= kSteps; k++) {
    const double angle = start + k * kStep * 360.98564737 / 86400;
    if (it.at(angle) <= it.needed || day.at(angle) >= day.needed) continue;
    v.any = true, v.now = k == 0, v.from = now + k * kStep;
    v.first = lookFrom(home, s, static_cast<double>(v.from));
    return v;
  }
  return v;
}

const char* compassName(double toward) {
  static const char* const names[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return names[static_cast<int>(std::floor(turn(toward) / 45 + .5)) % 8];
}
const char* heightName(double up) { return up > 60 ? "OVERHEAD" : up > 35 ? "HALFWAY UP" : up > 15 ? "LOW" : "VERY LOW"; }
