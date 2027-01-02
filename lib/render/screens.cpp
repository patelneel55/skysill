#include "screens.h"

#include <algorithm>
#include <array>
#include <bitset>

#include "../third_party/qrcodegen.hpp"
#include "art.h"
#include "heavens.h"
#include "tail.gen.h"

using namespace art;

namespace {
constexpr Rgb kRadarRing = 0x1f5a3c;
constexpr double kCircle = 6.283;  // in double: in float, some dots of the radar land one over

void progressLine(Canvas& c, int from, int to, int y, double progress) {
  const int x = roundHalfUp(from + (to - from) * progress);
  for (int i = from; i <= to; i++)
    if (i <= x || i % 3 == 0) c.px(i, y, i <= x ? kAmber : kGrey);
  c.rect(x - 4, y - 2, 9, 5, kBlack);
  smallPlane(c, x, y);
}

// The airline's logo if the user added one, otherwise a tail in its color.
void airlineMark(Canvas& c, int x, int y, const FlightView& v) {
  if (v.logo) {
    for (int i = 0; i < 24 * 24; i++) {
      const uint8_t* p = &(*v.logo)[i * 3];
      c.px(x + i % 24, y + i / 24, Rgb(p[0] << 16 | p[1] << 8 | p[2]));
    }
    return;
  }
  const Rgb tint = v.tailColor;
  for (int i = 0; i < 24 * 24; i++) {
    const int m = taildata::kMask[i];
    const uint8_t* o = &taildata::kOverlay[i * 3];
    const auto mix = [&](int channel, int base) { return std::min(255, (channel * m + 127) / 255 + base); };
    c.px(x + i % 24, y + i / 24, Rgb(mix(tint.r, o[0]) << 16 | mix(tint.g, o[1]) << 8 | mix(tint.b, o[2])));
  }
}

// Times are dimmed when the data behind them is old.
Rgb timeColor(const FlightView& v) {
  if (v.stale) return kGrey;
  return v.late && !v.landed() ? kAmber : kGreen;
}

// Fills the region around a point. Regions that leak across most of the map,
// where the outline has a gap, are left unfilled.
void fillRegion(Canvas& c, const RouteMap& map, MapPoint seed, Rgb color) {
  constexpr size_t kLeak = 700;
  std::bitset<Canvas::W * Canvas::H> seen;
  std::array<int16_t, kLeak> region;  // also the queue: everything after `next` still has neighbors to look at
  size_t count = 0, next = 0;
  bool leaked = false;
  const auto visit = [&](int x, int y) {
    if (x < 0 || y < 0 || x >= Canvas::W || y >= Canvas::H) return;
    const int n = y * Canvas::W + x;
    if (seen[n] || map.border(x, y)) return;
    seen[n] = true;
    if (count == kLeak) leaked = true;
    else region[count++] = static_cast<int16_t>(n);
  };
  visit(roundHalfUp(seed.x), roundHalfUp(seed.y));
  while (next < count && !leaked) {
    const int x = region[next] % Canvas::W, y = region[next] / Canvas::W;
    next++;
    visit(x - 1, y), visit(x + 1, y), visit(x, y - 1), visit(x, y + 1);
  }
  if (leaked) return;
  for (size_t i = 0; i < count; i++) c.px(region[i] % Canvas::W, region[i] / Canvas::W, color);
}

// "1H34", or minutes with the given unit
std::string compact(int m, const char* unit) {
  if (m < 60) return std::to_string(m) + unit;
  const std::string mm = std::to_string(m % 60);
  return std::to_string(m / 60) + "H" + (mm.size() < 2 ? "0" : "") + mm;
}

// The last column each drawing reaches, counted from its tail.
int shapeLength(AircraftShape s) {
  switch (s) {
    case AircraftShape::Narrow: return 63;
    case AircraftShape::NarrowLong: return 74;
    case AircraftShape::NarrowShort: return 52;
    case AircraftShape::Wide: return 75;
    case AircraftShape::Turboprop: return 55;
    case AircraftShape::RearJet: return 60;
    case AircraftShape::Jumbo747:
    case AircraftShape::A380: return 76;
  }
  return 63;
}

// Side views, nose to the right. `bob` moves the plane up or down a row.
void drawShape(Canvas& c, AircraftShape shape, int X, int bob, double t, Rgb tail) {
  constexpr Rgb kBody = 0xe8edf6, kWing = 0x9aa6bd, kDarkWing = 0x74819b, kEngine = 0xaab5c9, kLightEngine = 0xc3cddf;
  constexpr Rgb kIntake = 0x5b657b, kCockpit = 0x1b3d70;
  const auto windows = [&](int from, int to, int y) { for (int x = from; x < to; x += 2) c.px(X + x, y, 0x5479b5); };
  const auto engine = [&](int x, int y, int w, int h, Rgb color) {
    c.rect(x, y, w, h, color);
    c.rect(x + w - 1, y, 1, h, kIntake);
    c.rect(x - 1, y + 1, 1, h - 2, kIntake);
  };
  int beaconX = X, beaconY = 0;
  switch (shape) {
    case AircraftShape::Narrow:
    case AircraftShape::NarrowLong:
    case AircraftShape::NarrowShort: {
      constexpr float k = .56f;
      const int Y = 9 + bob;
      const int extra = shapeLength(shape) - 63, wing = X + (extra > 0 ? (extra + 1) / 2 : extra / 2);
      const float e = extra / k;
      polygon(c, {{3, 13}, {0, 0}, {9, 0}, {24, 13}}, tail, k, X, Y);
      polygon(c, {{0, 12}, {14, 12}, {100 + e, 12}, {106 + e, 14}, {113 + e, 18}, {110 + e, 21}, {104 + e, 23}, {36, 23}, {14, 18}}, kBody, k, X, Y);
      polygon(c, {{50, 20}, {68, 20}, {46, 32}, {37, 32}}, kWing, k, wing, Y);
      polygon(c, {{56, 24}, {71, 24}, {71, 30}, {56, 30}}, kEngine, k, wing, Y);
      windows(12, 54 + extra, Y + 8);
      c.rect(X + 58 + extra, Y + 8, 2, 1, kCockpit);
      beaconX = wing + 30, beaconY = Y + 6;
      break;
    }
    case AircraftShape::Wide: {
      const int Y = 3 + bob;
      polygon(c, {{2, 10}, {0, 0}, {7, 0}, {18, 10}}, tail, 1, X, Y);
      polygon(c, {{0, 9}, {65, 9}, {70, 10.6}, {73, 12.6}, {75, 15}, {73.5, 17}, {68, 19}, {24, 19}, {9, 15}}, kBody, 1, X, Y);
      polygon(c, {{31, 16}, {46, 16}, {29, 26}, {22, 26}}, kDarkWing, 1, X, Y);
      engine(X + 40, Y + 19, 12, 6, kLightEngine);
      windows(13, 64, Y + 12);
      c.rect(X + 68, Y + 11, 3, 1, kCockpit);
      beaconX = X + 38, beaconY = Y + 8;
      break;
    }
    case AircraftShape::Turboprop: {
      const int Y = 7 + bob;
      polygon(c, {{4, 9}, {3, 1}, {9, 1}, {16, 9}}, tail, 1, X, Y);
      c.rect(X, Y, 11, 1, kWing);
      polygon(c, {{2, 8}, {47, 8}, {51, 10}, {55, 12}, {53, 14}, {49, 15}, {20, 15}, {8, 12}}, kBody, 1, X, Y);
      c.rect(X + 24, Y + 15, 9, 1, kWing);  // wheel housing
      c.rect(X + 21, Y + 7, 14, 1, kDarkWing);
      polygon(c, {{24, 8}, {38, 8}, {40, 9.5}, {38, 11}, {30, 11}}, kDarkWing, 1, X, Y);
      windows(12, 25, Y + 10);
      windows(43, 48, Y + 10);
      c.rect(X + 49, Y + 10, 2, 1, kCockpit);
      // The propeller is a blur that lets the body show through.
      const int turn = static_cast<int>(std::floor(t * 12)) & 1;
      for (int y = 3; y <= 15; y++) c.blend(X + 40, Y + y, 0xc08a2e, (y + turn) % 2 ? .75 : .45);
      beaconX = X + 28, beaconY = Y + 6;
      break;
    }
    case AircraftShape::RearJet: {
      const int Y = 8 + bob;
      polygon(c, {{7, 9}, {2, 1}, {9, 1}, {17, 9}}, tail, 1, X, Y);
      c.rect(X, Y, 12, 1, kWing);
      polygon(c, {{4, 8}, {50, 8}, {55, 10}, {60, 12}, {57, 13}, {53, 14}, {22, 14}, {10, 11}}, kBody, 1, X, Y);
      polygon(c, {{29, 12}, {42, 12}, {27, 19}, {22, 19}}, kWing, 1, X, Y);
      engine(X + 11, Y + 7, 11, 4, kEngine);
      windows(25, 50, Y + 10);
      c.rect(X + 53, Y + 10, 2, 1, kCockpit);
      beaconX = X + 34, beaconY = Y + 7;
      break;
    }
    case AircraftShape::Jumbo747: {
      const int Y = 3 + bob;
      polygon(c, {{2, 11}, {0, 0}, {7, 0}, {19, 11}}, tail, 1, X, Y);
      polygon(c, {{0, 10}, {42, 10}, {48, 7}, {65, 7}, {69, 8.6}, {72, 11}, {75, 13.6}, {76, 15}, {74.5, 17}, {69, 19}, {24, 19}, {9, 15}}, kBody, 1, X, Y);
      polygon(c, {{31, 16}, {48, 16}, {25, 26}, {18, 26}}, kDarkWing, 1, X, Y);
      engine(X + 46, Y + 19, 9, 4, kLightEngine);
      engine(X + 32, Y + 22, 9, 4, kLightEngine);
      windows(13, 70, Y + 13);
      windows(50, 63, Y + 9);
      c.rect(X + 65, Y + 9, 3, 1, kCockpit);
      beaconX = X + 36, beaconY = Y + 9;
      break;
    }
    case AircraftShape::A380: {
      const int Y = 1 + bob;
      polygon(c, {{2, 11}, {0, 0}, {8, 0}, {21, 11}}, tail, 1, X, Y);
      polygon(c, {{0, 11}, {14, 9}, {64, 9}, {69, 10.6}, {73, 13.6}, {75.4, 17}, {75.4, 19}, {74, 20.6}, {69, 22}, {25, 22}, {9, 17}}, kBody, 1, X, Y);
      polygon(c, {{30, 19}, {49, 19}, {25, 29}, {17, 29}}, kDarkWing, 1, X, Y);
      engine(X + 47, Y + 22, 9, 4, kLightEngine);
      engine(X + 33, Y + 25, 9, 4, kLightEngine);
      windows(17, 65, Y + 12);
      windows(14, 69, Y + 16);
      c.rect(X + 70, Y + 15, 3, 1, kCockpit);
      beaconX = X + 38, beaconY = Y + 8;
      break;
    }
  }
  if (std::fmod(t, 1.2) < .12) c.px(beaconX, beaconY, 0xff3030);
}
}  // namespace

const ScreenInfo& infoFor(Screen s) {
  static const ScreenInfo kScreens[] = {  // in the order of Screen
      {"flight", "Flight", "Route, progress and time left", true},
      {"map", "Map", "Which state or country they’re over", true},
      {"aircraft", "Aircraft", "What they’re flying in", true},
      {"deck", "Flight deck", "Altitude and speed, once in the air", true},
      {"cockpit", "Cockpit view", "What the pilots see, once in the air", true},
      {"day", "This plane’s day", "Everywhere it has flown today, with a FlightAware key", true},
      {"pickup", "Pickup", "When to leave for the airport", true},
      {"everyone", "Everyone", "Up to three people at once", true},
      {"overhead", "Overhead", "Planes near you when nobody’s flying", true},
      {"alert", "Alert", "", false},
      {"following", "Following", "", false}};
  static_assert(sizeof kScreens / sizeof *kScreens == kScreenCount);
  return kScreens[static_cast<int>(s)];
}

bool findScreen(const std::string& id, Screen& out) {
  for (int i = 0; i < kScreenCount; i++)
    if (id == infoFor(static_cast<Screen>(i)).id) return out = static_cast<Screen>(i), true;
  return false;
}

void drawScreen(Canvas& c, Screen s, const ScreenData& d, double t) {
  const FlightView* v = d.flight;
  switch (s) {
    case Screen::Flight: if (v) drawFlight(c, *v, t); break;
    case Screen::Map: if (v && v->map) drawMap(c, *v); break;
    case Screen::Aircraft: if (v) drawAircraft(c, *v, t); break;
    case Screen::Deck: if (v) drawDeck(c, *v); break;
    case Screen::Cockpit: if (d.instruments) drawCockpit(c, *d.instruments); break;
    case Screen::Day: if (v) drawDay(c, *v, t); break;
    case Screen::Pickup: if (v) drawPickup(c, *v, t); break;
    case Screen::Everyone: drawEveryone(c, d.people, d.peopleCount); break;
    case Screen::Overhead: if (d.planes) drawOverhead(c, *d.planes, d.plane, d.radiusMi, t, d.planesKnown); break;
    case Screen::Alert: if (v) drawAlert(c, *v, t); break;
    case Screen::Following: if (d.followed) drawFollowing(c, *d.followed, static_cast<size_t>(t / 3)); break;
  }
}

void drawFlight(Canvas& c, const FlightView& v, double t) {
  airlineMark(c, 0, 4, v);
  c.text(kSmall, v.flightNo, 28, 0, kWhite);
  if (v.person.empty()) c.text(kSmall, v.registration, 128, 0, kBlue, Align::Right);
  else c.text(kSmall, v.person, 128, 0, kAmber, Align::Right);
  c.text(kMedium, v.origin, 28, 8, kWhite);
  c.text(kMedium, v.dest, 128, 8, kWhite, Align::Right);
  progressLine(c, 52, 102, 14, v.progress);
  c.text(kSmall, v.headline, 28, 24, timeColor(v));
  if (!v.details.empty())
    c.text(kSmall, v.details[static_cast<size_t>(t / 2.5) % v.details.size()], 128, 24, kBlue, Align::Right);
  if (v.landed()) {
    const double r = std::fmod(t, 2) * 22;
    for (int i = 0; i < 44; i++) {
      const double a = i / 44.0 * kCircle, x = 102 + std::cos(a) * r, y = 14 + std::sin(a) * r;
      if (y >= 8 && y < 21 && x > 47 && x < 109) c.px(x, y, kGreen);
    }
  }
}

void drawEveryone(Canvas& c, const FlightView* people, int count) {
  for (int i = 0; i < count; i++) {
    const FlightView& v = people[i];
    const int y = i * 11 + 1 + (3 - count) * 5;
    const std::string& who = v.who();
    c.text(kSmall, v.person.empty() && who.size() > 5 ? who.substr(2) : who.substr(0, 5), 0, y, kAmber);  // without the airline
    c.text(kSmall, v.origin, 29, y, kWhite);
    progressLine(c, 47, 79, y + 3, v.progress);
    c.text(kSmall, v.dest, 84, y, kWhite);
    c.text(kSmall, v.shortStatus, 128, y, timeColor(v), Align::Right);
  }
}

void drawOverhead(Canvas& c, const std::vector<OverheadPlane>& planes, size_t shown, double radiusMi, double t, bool known) {
  constexpr double cx = 15, cy = 15.5, R = 15;
  constexpr int kDots = 96;
  static const auto ring = [] {  // the same every frame, so worked out once
    std::array<std::array<int, 2>, kDots> dots{};
    for (int k = 0; k < kDots; k++) {
      const double a = static_cast<double>(k) / kDots * kCircle;
      dots[k] = {roundHalfUp(cx + std::cos(a) * R), roundHalfUp(cy + std::sin(a) * R)};
    }
    return dots;
  }();
  for (const auto& dot : ring) c.px(dot[0], dot[1], kRadarRing);
  const double sweep = std::fmod(t * 1.3, kCircle);
  for (int j = 0; j < 18; j++) {
    const double a = sweep - j * .045, dx = std::cos(a), dy = std::sin(a);
    for (int q = 1; q < R; q++) c.blend(roundHalfUp(cx + dx * q), roundHalfUp(cy + dy * q), kGreen, .45 * (1 - j / 18.0));
  }
  if (planes.empty()) {
    c.text(kMedium, known ? "ALL QUIET" : "LOOKING UP", 36, 3, kWhite);
    c.text(kSmall, known ? "NO PLANES NEARBY" : "WAITING FOR DATA", 36, 19, kGrey);
    return;
  }

  const size_t n = shown % planes.size();
  const double scale = 14 / radiusMi;
  for (size_t i = 0; i < planes.size(); i++) {
    const double b = (planes[i].bearing - 90) * 3.14159265358979323846 / 180;
    const double x = cx + std::cos(b) * planes[i].distanceMi * scale, y = cy + std::sin(b) * planes[i].distanceMi * scale;
    c.px(x, y, i == n ? kAmber : kBlue);
    if (i == n) {
      c.px(x + 1, y, kAmber);
      c.px(x - 1, y, kAmber);
      c.px(x, y + 1, kAmber);
      c.px(x, y - 1, kAmber);
    }
  }
  const OverheadPlane& s = planes[n];
  c.text(kMedium, s.name, 36, -2, kWhite);
  c.text(kSmall, s.type, 128, 1, kBlue, Align::Right);
  if (s.origin.empty() || s.dest.empty()) {
    c.text(kSmall, "ROUTE UNKNOWN", 36, 13, kGrey);
  } else {
    c.text(kSmall, s.origin, 36, 13, kWhite);
    progressLine(c, 54, 72, 16, .5);
    c.text(kSmall, s.dest, 76, 13, kWhite);
  }
  if (!s.radio.empty() && std::fmod(t, 6) >= 3) {
    const std::string plain = "\"" + s.radio + "\"", full = s.heavy ? "\"" + s.radio + " HEAVY\"" : plain;
    constexpr int kRoom = Canvas::W - 36;
    const std::string& said = Canvas::textWidth(kSmall, full) <= kRoom ? full : plain;
    if (Canvas::textWidth(kSmall, said) <= kRoom) return c.text(kSmall, said, 36, 24, kAmber);
  }
  c.text(kSmall, withCommas(s.altFt) + " FT", 36, 24, kAmber);
  c.text(kSmall, std::to_string(roundHalfUp(s.distanceMi)) + "MI " + compassName(s.bearing), 128, 24, kGreen, Align::Right);
}

void drawMap(Canvas& c, const FlightView& v) {
  const RouteMap& map = *v.map;
  const size_t i = map.spanAt(v.progress);
  const double end = i + 1 < map.spans.size() ? map.spans[i + 1].from : 1;
  if (map.spans[i].land) fillRegion(c, map, map.at((map.spans[i].from + end) / 2), 0x10305c);
  for (int y = 0; y < Canvas::H; y++)
    for (int x = 0; x < Canvas::W; x++)
      if (map.border(x, y)) c.px(x, y, 0x33415c);
  for (int k = 0; k <= 115; k++) {
    const double q = k / 115.0;
    const MapPoint p = map.at(q);
    if (q <= v.progress) c.px(p.x, p.y, kAmber);
    else if (k % 3 == 0) c.px(p.x, p.y, 0xaeb6c8);
  }

  // The labels take the two corners that the route does not pass through.
  const std::string& name = map.spans[i].name;
  std::string left = v.landed() ? "LANDED" : hoursMinutes(v.minutesLeft);
  if (const size_t gap = left.find("H "); gap != std::string::npos) left.erase(gap + 1, 1);  // "3H55M"
  const MapPoint a = map.path.front(), b = map.path.back();
  const bool falls = (b.x - a.x) * (b.y - a.y) > 0;
  const int nameY = falls ? 24 : 0, leftY = falls ? 0 : 24;
  if (!name.empty()) c.rect(0, falls ? 23 : 0, Canvas::textWidth(kSmall, name) + 2, 9, kBlack);
  c.rect(127 - Canvas::textWidth(kSmall, left), falls ? 0 : 23, 30, 9, kBlack);
  c.text(kSmall, name, 0, nameY, kBlue);
  c.text(kSmall, left, 128, leftY, v.stale ? kGrey : kGreen, Align::Right);

  const MapPoint p = map.at(v.progress), was = map.at(std::max(0.0, v.progress - .05)), next = map.at(std::min(1.0, v.progress + .05));
  const double dx = next.x - was.x, dy = next.y - was.y;
  const Heading to = std::abs(dy) > std::abs(dx) ? (dy < 0 ? Heading::Up : Heading::Down) : dx < 0 ? Heading::Left : Heading::Right;
  smallPlane(c, roundHalfUp(p.x), std::max(2, roundHalfUp(p.y)), kWhite, to);
}

void drawAircraft(Canvas& c, const FlightView& v, double t) {
  static const int cloudY[] = {4, 29, 8, 31, 2, 26};
  for (int i = 0; i < 6; i++) {
    const double x = std::fmod(std::fmod(i * 31 - t * (7 + i % 3 * 5), 100) + 100, 100) - 14;
    c.rect(roundHalfUp(x), cloudY[i], 10 + i % 3 * 3, 1, 0x26334d);
  }
  constexpr int X = 3;
  const int right = std::max(70, X + shapeLength(v.shape) + 2);
  c.rect(right, 0, Canvas::W - right, Canvas::H, kBlack);
  drawShape(c, v.shape, X, roundHalfUp(std::sin(t * 1.1) * .6), t, v.tailColor);

  c.text(kSmall, v.type, 128, 0, kWhite, Align::Right);
  c.text(kSmall, v.registration, 128, 12, kAmber, Align::Right);
  c.text(kSmall, v.callsign, 128, 24, kBlue, Align::Right);
}

void drawDeck(Canvas& c, const FlightView& v) {
  const std::string alt = withCommas(roundHalfUp(v.altFt / 100) * 100);
  c.text(kMedium, alt, 0, -2, kWhite);
  c.text(kSmall, "FT", Canvas::textWidth(kMedium, alt) + 2, 2, kGrey);
  c.text(kMedium, withCommas(v.speedMph), 111, -2, kWhite, Align::Right);
  c.text(kSmall, "MPH", 128, 2, kGrey, Align::Right);
  for (int x = 0; x < 128; x++) {
    const double q = x / 127.0;
    const int h = roundHalfUp(estimatedAltitude(q) / kCruiseFt * 15);
    const bool flown = q <= v.progress;
    if (flown) c.rect(x, 31 - h, 1, h + 1, 0x17406e);
    if (flown || x % 3 == 0) c.px(x, 31 - h, flown ? kBlue : Rgb(0x5b657b));
  }
  // Keep the plane on the drawn profile, whatever altitude is reported.
  smallPlane(c, std::clamp(roundHalfUp(127 * v.progress), 3, 124),
             31 - std::max(2, roundHalfUp(estimatedAltitude(v.progress) / kCruiseFt * 15)));
}

void drawPickup(Canvas& c, const FlightView& v, double t) {
  const bool late = !v.landed() && v.leaveInMin <= 0;
  c.text(kSmall, v.who() + (v.landed() ? " HAS" : " LANDS IN"), 0, 0, kAmber);
  c.text(kLarge, v.landed() ? "LANDED" : compact(v.minutesLeft, " MIN"), 0, 5, v.stale ? kGrey : kWhite);
  const std::string note = !v.landed() ? (late ? "TIME TO LEAVE" : "LEAVE IN " + compact(v.leaveInMin, "M"))
                           : !v.meetNote.empty() ? v.meetNote
                           : !v.bags.empty() ? "MEET AT BAGS " + v.bags : "";
  if (!late || std::fmod(t, 1) < .6) c.text(kSmall, note, 0, 25, late ? kAmber : kGreen);
  c.text(kSmall, v.gate, 128, 0, kWhite, Align::Right);
  if (!v.bags.empty()) c.text(kSmall, "BAGS " + v.bags, 128, 12, kWhite, Align::Right);
  c.text(kSmall, v.arrivalTemp, 128, 25, kBlue, Align::Right);
}

void drawAlert(Canvas& c, const FlightView& v, double t) {
  const bool cancelled = v.phase == Phase::Cancelled;
  airlineMark(c, 0, 4, v);
  c.text(kSmall, v.flightNo, 28, 0, kWhite);
  c.text(kSmall, v.person, 128, 0, kAmber, Align::Right);
  c.text(kMedium, cancelled ? "CANCELLED" : "DIVERTED", 28, 8, kAmber);
  if (std::fmod(t, 6) >= 4) c.text(kSmall, "PRESS TO DISMISS", 28, 24, kWhite);
  else if (cancelled) c.text(kSmall, v.origin + " TO " + v.dest, 28, 24, kGrey);
  else c.text(kSmall, v.divertedTo.empty() ? "NEW AIRPORT UNKNOWN" : "NOW GOING TO " + v.divertedTo, 28, 24, kGrey);
}

void drawFollowing(Canvas& c, const FollowedPlane& f, size_t fact) {
  const FlightView& v = f.flight;
  airlineMark(c, 0, 4, v);
  c.text(kSmall, v.flightNo, 28, 0, kWhite);
  c.text(kSmall, v.type, 128, 0, kBlue, Align::Right);
  if (f.hasRoute) {
    c.text(kMedium, v.origin, 28, 8, kWhite);
    c.text(kMedium, v.dest, 128, 8, kWhite, Align::Right);
    progressLine(c, 52, 102, 14, v.progress);
  } else {
    c.text(kSmall, "ROUTE UNKNOWN", 28, 12, kGrey);
  }
  static constexpr Rgb colors[] = {kGreen, kAmber, kBlue, kGreen};
  const auto facts = f.facts();
  fact %= facts.size();
  c.text(kSmall, facts[fact], 28, 24, f.lost && facts.size() == 1 ? kGrey : colors[fact % 4]);
}

void drawHoldToFollow(Canvas& c, bool stop, double fraction) {
  const int x = stop ? 28 : 36;
  c.rect(x - 1, 22, 130 - x, 10, kBlack);
  c.text(kSmall, stop ? "HOLD TO STOP" : "HOLD TO FOLLOW", x, 22, kWhite);
  bar(c, x, 30, (128 - x) * std::min(1.f, static_cast<float>(fraction)), 2, stop ? kRed : kGreen);
}

void drawScreenName(Canvas& c, const std::string& name, size_t index, size_t count, bool automatic) {
  c.rect(0, 22, Canvas::W, 10, kBlack);
  c.text(kSmall, name, 0, 24, automatic ? kGreen : kWhite);
  const int n = static_cast<int>(count), left = Canvas::W - Canvas::textWidth(kSmall, name) - 4;
  if (n * 4 <= left) return dots(c, Canvas::W - n * 4, 27, n, static_cast<int>(index));
  const std::string place = std::to_string(index + 1) + "/" + std::to_string(n);
  if (Canvas::textWidth(kSmall, place) <= left) c.text(kSmall, place, Canvas::W, 24, kAmber, Align::Right);
}

void drawMessage(Canvas& c, const QrText& code, const std::string& above, const std::string& main, const std::string& below) {
  int x = 0;
  if (!code.empty()) {
    using qrcodegen::QrCode;
    using qrcodegen::QrSegment;
    const auto bytes = [](const std::string& s) { return QrSegment::makeBytes({s.begin(), s.end()}); };
    std::vector<QrSegment> parts = {bytes(code.before)};
    if (!code.digits.empty()) parts.push_back(QrSegment::makeNumeric(code.digits.c_str()));
    if (!code.after.empty()) parts.push_back(bytes(code.after));
    const QrCode qr = QrCode::encodeSegments(parts, QrCode::Ecc::LOW);
    // Lit background, dark code: the way round every phone can read.
    c.rect(0, 0, 32, 32, 0xffffff);
    const int edge = (32 - qr.getSize()) / 2;
    for (int j = 0; j < qr.getSize(); j++)
      for (int i = 0; i < qr.getSize(); i++)
        if (qr.getModule(i, j)) c.px(edge + i, edge + j, kBlack);
    x = 36;
  }
  c.text(kSmall, above, x, 1, kGrey);
  c.text(kMedium, main, x, 9, kAmber);
  c.text(kSmall, below, x, 24, kWhite);
}

void drawWipe(Canvas& c, double fraction) {
  const int x = roundHalfUp(fraction * Canvas::W);
  c.rect(x, 0, Canvas::W - x, Canvas::H, kBlack);
  c.rect(x, 0, 1, Canvas::H, kAmber);
}
