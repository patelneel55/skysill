// Tonight's moon as it really is. Turn to look ahead, a night at a time.
#pragma once
#include "mode.h"

struct MoonView {
  double phase = 0;       // as in heavens.h
  int fullIn = 0;         // nights
  std::string night;      // "TONIGHT" or a date
  bool upsideDown = false;  // as people south of the equator see it
};
void drawMoon(Canvas&, const MoonView&, float t);

class MoonMode : public Mode {
 public:
  static constexpr int kFurthest = 60;  // nights

  void open(int, const ModeContext&) override { ahead_ = 0, shown_ = 0, t_.restart(); }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override { ahead_ = 0; }
  void step(double dt, const ModeContext&) override;
  void draw(Canvas&, const ModeContext&) const override;
  bool needsClock() const override { return true; }
  int ahead() const { return ahead_; }

 private:
  int ahead_ = 0;
  double shown_ = 0;  // catches up with it
  int64_t counted_ = -1;  // the night that fullIn_ is for
  int fullIn_ = 0;
  Ticker t_;
};
