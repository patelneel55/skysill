// Which planets can be seen tonight, when, and which way to look.
#pragma once
#include "mode.h"

// `minute` is when it is first up, on the clock at home.
void drawPlanet(Canvas&, Planet, const Viewing&, int minute, float t);

class PlanetsMode : public Mode {
 public:
  void open(int, const ModeContext&) override { found_ = 0, t_.restart(); }
  void turn(int by, const ModeContext&) override;
  void step(double dt, const ModeContext&) override;
  void draw(Canvas& c, const ModeContext& in) const override { drawPlanet(c, static_cast<Planet>(planet_), viewing_, in.minuteAt(viewing_.from), t_); }
  bool needsClock() const override { return true; }

 private:
  int planet_ = static_cast<int>(Planet::Venus);
  Viewing viewing_;
  Utc found_ = 0;  // when that was worked out, 0 = not for this planet
  Ticker t_;
};
