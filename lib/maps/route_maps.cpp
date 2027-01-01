#include "route_maps.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "world.h"

namespace {
using namespace world;
constexpr float kPi = 3.14159265f, kRad = kPi / 180, kEarthKm = 6371;
constexpr float kMinKmPerPixel = 4;      // short hops stay recognizable
constexpr float kStatesUpTo = 80, kStatesMaxKm = 5000;  // beyond these, states are only clutter
constexpr float kBordersUpTo = 90;       // km per pixel; beyond this, coastlines only

struct Vec { float x, y, z; };
Vec toVec(float lat, float lon) { return {std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// Lambert azimuthal equal-area, centered halfway along the route with north up.
// The great circle becomes a straight line, and the poles and the date line
// need no special care.
struct Projection {
  Vec center, east, north;
  float scale, middleY;

  bool operator()(Vec v, float& x, float& y) const {
    const float c = dot(v, center);
    if (c < -.5f) return false;
    const float k = scale * std::sqrt(2 / (1 + c));
    x = 64 + k * dot(v, east);
    y = middleY - k * dot(v, north);
    return true;
  }
};

void line(RouteMap& m, float ax, float ay, float bx, float by) {
  if (std::max(ax, bx) < 0 || std::min(ax, bx) > 127 || std::max(ay, by) < 0 || std::min(ay, by) > 31) return;
  const int steps = std::max(1, static_cast<int>(std::ceil(std::max(std::abs(bx - ax), std::abs(by - ay)))));
  if (steps > 2000) return;
  for (int i = 0; i <= steps; i++) {
    const float f = static_cast<float>(i) / steps;
    const int x = static_cast<int>(std::floor(ax + (bx - ax) * f + .5f)), y = static_cast<int>(std::floor(ay + (by - ay) * f + .5f));
    if (x >= 0 && y >= 0 && x < 128 && y < 32) m.outline[(y * 128 + x) >> 3] |= 0x80 >> (x & 7);
  }
}

void drawArc(RouteMap& m, const Projection& project, int arc) {
  bool had = false;
  float px = 0, py = 0;
  int plon = 0;
  for (uint32_t i = kArcStart[arc - 1]; i < kArcStart[arc]; i++) {
    const int lon = kPoints[i * 2], lat = kPoints[i * 2 + 1];
    float x, y;
    const bool ok = project(toVec(lat / kUnit * kRad, lon / kUnit * kRad), x, y);
    // Shapes are cut along the date line, which is not a border.
    const bool seam = std::abs(lon) >= 180 * kUnit - 2 && std::abs(plon) >= 180 * kUnit - 2;
    if (ok && had && !seam) line(m, px, py, x, y);
    had = ok, px = x, py = y, plon = lon;
  }
}

bool contains(const Region& r, float lon, float lat) {
  if (lon < r.box[0] || lon > r.box[2] || lat < r.box[1] || lat > r.box[3]) return false;
  bool in = false;
  for (const int16_t* ref = kRefs + r.refs; ref < kRefs + (&r)[1].refs; ref++) {
    if (!*ref) continue;
    const int arc = std::abs(*ref);
    for (uint32_t i = kArcStart[arc - 1]; i + 1 < kArcStart[arc]; i++) {
      const float ax = kPoints[i * 2], ay = kPoints[i * 2 + 1], bx = kPoints[i * 2 + 2], by = kPoints[i * 2 + 3];
      if ((ay > lat) != (by > lat) && lon < ax + (lat - ay) * (bx - ax) / (by - ay)) in = !in;
    }
  }
  return in;
}
bool shown(Kind k, bool states) { return k != (states ? Kind::CountryWithStates : Kind::State); }

const Region* regionAt(float lat, float lon, bool states) {
  const Region* sea = nullptr;
  for (int i = 0; i < kRegionCount; i++) {
    const Region& r = kRegions[i];
    if (!shown(r.kind, states) || (r.kind == Kind::Water && sea) || !contains(r, lon / kRad * kUnit, lat / kRad * kUnit)) continue;
    if (r.kind != Kind::Water) return &r;
    sea = &r;
  }
  return sea;
}
}  // namespace

bool findAirport(const std::string& iata, Airport& out) {
  const AirportRow* end = kAirports + kAirportCount;
  const AirportRow* a = std::lower_bound(kAirports, end, iata, [](const AirportRow& r, const std::string& c) { return c.compare(r.code) > 0; });
  if (a == end || iata != a->code) return false;
  out = {a->code, a->city, kZones[a->zone], a->lat / kUnit, a->lon / kUnit};
  return true;
}

std::shared_ptr<const RouteMap> makeRouteMap(const std::string& from, const std::string& to, const MapFrame& frame) {
  Airport a, b;
  if (from == to || !findAirport(from, a) || !findAirport(to, b)) return nullptr;
  const Vec va = toVec(a.lat * kRad, a.lon * kRad), vb = toVec(b.lat * kRad, b.lon * kRad);
  const float angle = std::acos(std::clamp(dot(va, vb), -1.f, 1.f));
  if (angle < .001f || angle > 3.1f) return nullptr;
  const auto along = [&](float f) {
    const float p = std::sin((1 - f) * angle) / std::sin(angle), q = std::sin(f * angle) / std::sin(angle);
    return Vec{va.x * p + vb.x * q, va.y * p + vb.y * q, va.z * p + vb.z * q};
  };

  Projection project;
  project.center = along(.5f);
  const float lat0 = std::asin(std::clamp(project.center.z, -1.f, 1.f)), lon0 = std::atan2(project.center.y, project.center.x);
  project.east = {-std::sin(lon0), std::cos(lon0), 0};
  project.north = {-std::sin(lat0) * std::cos(lon0), -std::sin(lat0) * std::sin(lon0), std::cos(lat0)};
  project.scale = 1, project.middleY = frame.middleY;
  float x, y;
  project(va, x, y);
  project.scale = std::min({frame.halfWidth / std::max(1e-6f, std::abs(x - 64)), frame.halfHeight / std::max(1e-6f, std::abs(y - frame.middleY)), kEarthKm / kMinKmPerPixel});
  const bool states = kEarthKm / project.scale <= kStatesUpTo && angle * kEarthKm <= kStatesMaxKm;

  auto m = std::make_shared<RouteMap>();
  std::vector<uint8_t> uses(kArcCount + 1);
  for (int i = 0; i < kRegionCount; i++) {
    const Region& r = kRegions[i];
    if (r.kind == Kind::Water || !shown(r.kind, states)) continue;
    for (const int16_t* ref = kRefs + r.refs; ref < kRefs + (&r)[1].refs; ref++)
      if (*ref) uses[std::abs(*ref)]++;
  }
  // A line with land on one side only is a coast. The rest are borders.
  const bool borders = kEarthKm / project.scale <= kBordersUpTo;
  for (size_t arc = 1; arc < uses.size(); arc++)
    if (uses[arc] == 1 || (uses[arc] && borders)) drawArc(*m, project, arc);

  constexpr int kPath = 65, kSamples = 256;
  for (int i = 0; i < kPath; i++) {
    project(along(i / (kPath - 1.f)), x, y);
    m->path.push_back({x, y});
    const Vec v = along(std::min(i / (kPath - 1.f), .99f));  // at the end there is no way left to go
    const float lat = std::asin(std::clamp(v.z, -1.f, 1.f)), lon = std::atan2(v.y, v.x);
    const float north = dot(vb, {-std::sin(lat) * std::cos(lon), -std::sin(lat) * std::sin(lon), std::cos(lat)});
    m->course.push_back(std::fmod(std::atan2(dot(vb, {-std::sin(lon), std::cos(lon), 0}), north) / kRad + 360, 360.f));
  }
  for (int i = 0; i < kSamples && frame.names; i++) {
    const float f = (i + .5f) / kSamples;
    const Vec v = along(f);
    const Region* r = regionAt(std::asin(std::clamp(v.z, -1.f, 1.f)), std::atan2(v.y, v.x), states);
    if (!r || (!m->spans.empty() && m->spans.back().name == r->name)) continue;  // lakes keep the last name
    m->spans.push_back({m->spans.empty() ? 0 : static_cast<double>(i) / kSamples, r->name, r->kind != Kind::Water});
  }
  if (m->spans.empty()) m->spans.push_back({0, "", false});
  return m;
}

const char* zoneRule(const std::string& zone) {
  for (int i = 0; i < kZoneCount; i++) if (zone == kZones[i]) return kZoneRules[i];
  return nullptr;
}

std::string zoneNear(double lat, double lon) {
  const Vec here = toVec(static_cast<float>(lat) * kRad, static_cast<float>(lon) * kRad);
  const AirportRow* best = nullptr;
  float least = 9;
  for (const AirportRow* a = kAirports; a < kAirports + kAirportCount; a++) {
    // A straight line through the ground is precise up close, where 1 - dot is not.
    const Vec v = toVec(a->lat / kUnit * kRad, a->lon / kUnit * kRad);
    const float dx = v.x - here.x, dy = v.y - here.y, dz = v.z - here.z, far = dx * dx + dy * dy + dz * dz;
    if (far < least) least = far, best = a;
  }
  return best ? kZones[best->zone] : "";
}
