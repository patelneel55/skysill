// The cockpit view. What planes send has no pitch or bank in it, so those are
// worked out from how it climbs and turns, and everything moves smoothly from
// one report to the next.
#pragma once
#include "canvas.h"
#include "flight.h"

struct Instruments {
  float knots = 0, feet = 0;      // over the ground, and above the sea
  float pitch = 0, bank = 0;      // degrees, up and to the right
  float heading = 0;              // degrees from north
  float climb = 0;                // -1 to 1, for the arrows
};
void drawCockpit(Canvas&, const Instruments&);

class Pilot {
 public:
  void fly(const FlightView&, double dt);
  const Instruments& instruments() const { return now_; }

 private:
  Instruments now_;
  int flightId_ = 0;
  bool flying_ = false;
  float turning_ = 0, climbFpm_ = 0;  // degrees a second, feet a minute
};
