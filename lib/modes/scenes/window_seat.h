// The view past the wing, with home's real sunrise, sunset and weather. Turn to
// look ahead or back through the day, and click to come back to now.
#pragma once
#include "mode.h"

// `minute` is of a day whose sun rises at 5:50A and sets at 7P.
void drawWindowSeat(Canvas&, float minute, Weather, float t);
float windowMinute(float minute, const SunTimes&);  // moves a real day onto that one

class WindowSeatMode : public Mode {
 public:
  static constexpr int kFurthest = 48;  // half hours

  void open(int, const ModeContext&) override { ahead_ = 0, shown_ = 0, label_ = 0, t_.restart(); }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override;
  void step(double dt, const ModeContext&) override;
  void draw(Canvas&, const ModeContext&) const override;
  bool needsClock() const override { return true; }
  bool wantsForecast() const override { return true; }

 private:
  int ahead_ = 0;     // half hours from now
  float shown_ = 0;   // catches up with it
  Ticker t_;
  double label_ = 0;
};
