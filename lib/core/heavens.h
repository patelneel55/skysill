// Where the moon, the planets and the stars are, worked out from the time. The
// planets are right to half a degree and the moon to one, which is plenty for
// knowing where to look. Angles are in degrees.
#pragma once
#include <cstdint>

#include "flight.h"

struct Spot { double ra = 0, dec = 0; };  // a place among the stars
struct Look { double up = 0, toward = 0; };  // above the horizon, and the compass direction
struct HomeSpot {
  double lat = 0, lon = 0;
  bool known = false;
};

enum class Planet { Mercury, Venus, Mars, Jupiter, Saturn };
constexpr int kPlanetCount = 5;

Spot planetAt(Planet, double utc);
Spot sunAt(double utc);
Spot moonAt(double utc);
double moonPhase(double utc);  // 0 new, 90 first quarter, 180 full, 270 last quarter
int moonLitPercent(double phase);
double siderealAngle(double utc);  // how far the sky over Greenwich has turned
Look lookFrom(const HomeSpot&, const Spot&, double utc);

// The next time it is up in a dark sky, from now to a day ahead.
struct Viewing {
  bool any = false, now = false;
  Utc from = 0;
  Look first;  // where it is then
};
Viewing nextViewing(const HomeSpot&, const Spot&, Utc now, double lowest);

const char* compassName(double toward);      // "NE"
const char* heightName(double up);           // "HALFWAY UP"
