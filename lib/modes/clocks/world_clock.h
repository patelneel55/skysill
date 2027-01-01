// The time at home and wherever people are flying. Click it, then turn, to find
// a good hour to call.
#pragma once
#include "mode.h"

struct WorldClockState {
  size_t city = 0;
  bool planning = false;
  int shift = 0;  // hours, while planning
};
void drawWorldClock(Canvas&, const WorldClockState&, const ClockCity&, float t);

class WorldClockMode : public Mode {
 public:
  const WorldClockState& state() const { return s_; }

  void open(int, const ModeContext&) override { s_ = {}, t_.restart(); }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override { s_.planning = !s_.planning, s_.shift = 0; }
  void step(double dt, const ModeContext&) override { t_.step(dt); }
  void draw(Canvas&, const ModeContext&) const override;

 private:
  WorldClockState s_;
  Ticker t_;
};
