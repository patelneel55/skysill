// A desk timer, flown as a flight. It keeps running behind other modes and
// takes the display over when it is done.
#pragma once
#include "mode.h"

struct TimerState {
  int minutes = 25;
  double left = 25 * 60;  // seconds
  bool running = false;
  double done = -1;       // seconds since it finished, or negative
};
void drawTimer(Canvas&, const TimerState&);

class TimerMode : public Mode {
 public:
  const TimerState& state() const { return s_; }

  void open(int, const ModeContext&) override { leaving_ = false; }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override;
  bool back(const ModeContext&) override;
  void background(double dt, const ModeContext&) override;
  void draw(Canvas& c, const ModeContext&) const override { drawTimer(c, s_); }
  std::string saved() const override { return std::to_string(s_.minutes); }
  void restore(const std::string&) override;
  bool calling() const override { return s_.done >= 0; }
  bool leaving() const override { return leaving_; }

 private:
  void reset();

  TimerState s_;
  bool leaving_ = false;
};
