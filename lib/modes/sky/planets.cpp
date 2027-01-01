#include "sky/planets.h"

#include <algorithm>

#include "art.h"

using namespace art;

namespace {
constexpr double kLowest = 6;  // degrees above the horizon
constexpr const char* kNames[] = {"MERCURY", "VENUS", "MARS", "JUPITER", "SATURN"};
constexpr int kSizes[] = {9, 11, 10, 14, 9};

// The color of a planet at u, v, each -1 to 1 from its middle.
Color ground(Planet p, float u, float v) {
  switch (p) {
    case Planet::Mercury: return scatter(roundHalfUp(u * 9) + roundHalfUp(v * 9) * 31) > .7f ? Color(120, 108, 100) : Color(176, 160, 146);
    case Planet::Venus: return mix(Color(255, 226, 160), Color(224, 172, 92), .5f + .5f * std::sin(v * 7 + u * 2));
    case Planet::Mars: return v < -.82f ? Color(240, 240, 250) : mix(Color(226, 104, 58), Color(150, 58, 40), std::sin(u * 3 + v * 5) > .45f ? .8f : 0);
    case Planet::Jupiter:
      if ((u - .4f) * (u - .4f) * 1.6f + (v - .35f) * (v - .35f) * 5 < .07f) return {206, 86, 54};
      return mix(Color(236, 212, 178), Color(172, 116, 78), std::sin(v * 11) > .15f ? .75f : 0);
    case Planet::Saturn: return mix(Color(240, 214, 150), Color(196, 160, 100), std::sin(v * 9) > .3f ? .6f : 0);
  }
  return {};
}

void ring(Canvas& c, int cx, int cy, bool front) {
  for (int a = 0; a < 240; a++) {
    const float q = a / 240.f * kTurn, s = std::sin(q), x = std::cos(q);
    if ((s > 0) != front) continue;
    for (const float k : {13.f, 14.f, 15.5f}) c.px(cx + x * k, cy + s * k * .26f + x * k * .16f, k > 15 ? 0x8f7c58 : 0xd9c08a);
  }
}

void globe(Canvas& c, Planet p, int cx, int cy) {
  const int size = kSizes[static_cast<int>(p)];
  const float r = static_cast<float>(size);
  if (p == Planet::Saturn) ring(c, cx, cy, false);
  for (int y = -size; y <= size; y++)
    for (int x = -size; x <= size; x++) {
      if (x * x + y * y > r * r + r * .6f) continue;
      const float light = std::clamp(1.08f + (-x - y) * .5f / r - .25f, .22f, 1.f);
      const Color g = ground(p, x / r, y / r);
      c.px(cx + x, cy + y, Color(g.r * light, g.g * light, g.b * light));
    }
  if (p == Planet::Saturn) ring(c, cx, cy, true);
}
}  // namespace

void PlanetsMode::turn(int by, const ModeContext& in) {
  planet_ = wrapInt(planet_ + by, kPlanetCount);
  found_ = 0;
  step(0, in);
}

void PlanetsMode::step(double dt, const ModeContext& in) {
  t_.step(dt);
  if (found_ && std::abs(in.now - found_) < 60) return;
  found_ = in.now;
  viewing_ = nextViewing(in.home, planetAt(static_cast<Planet>(planet_), static_cast<double>(in.now)), in.now, kLowest);
}

void drawPlanet(Canvas& c, Planet planet, const Viewing& v, int minute, float t) {
  stars(c, t, .3f, 31, 18);
  globe(c, planet, 17, 16);
  c.rect(36, 0, 92, 32, kBlack);
  const int at = static_cast<int>(planet);
  c.text(kMedium, kNames[at], 38, -2, kWhite);
  dots(c, 109, 4, kPlanetCount, at);
  if (!v.any) {
    c.text(kSmall, "TOO NEAR THE SUN", 38, 13, kGrey);
    c.text(kSmall, "HIDDEN FOR NOW", 38, 24, kGrey);
    return;
  }
  c.text(kSmall, v.now ? "UP RIGHT NOW" : "UP AT " + clockText(minute), 38, 13, v.now ? kGreen : kAmber);
  c.text(kSmall, std::string("LOOK ") + compassName(v.first.toward) + ", " + heightName(v.first.up), 38, 24, kBlue);
}
