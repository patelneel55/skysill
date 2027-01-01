// The time at home and wherever people are flying. Click it, then turn, to find
// a good hour to call.
#pragma once
#include <algorithm>
#include <cstdlib>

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

  void open(int, const ModeContext&) override { s_.planning = false, s_.shift = 0, t_.restart(); }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override { s_.planning = !s_.planning, s_.shift = 0; }
  void step(double dt, const ModeContext&) override { t_.step(dt); }
  void draw(Canvas&, const ModeContext&) const override;
  bool needsClock() const override { return true; }
  std::string saved() const override { return s_.city ? std::to_string(s_.city) : ""; }
  void restore(const std::string& text) override { s_.city = static_cast<size_t>(std::max(0, std::atoi(text.c_str()))); }

 private:
  WorldClockState s_;
  Ticker t_;
};
