// Counts down to the next time the space station can be seen from home, then
// follows it across the sky. Turn for the passes after that, click to play one.
#pragma once
#include "mode.h"

void drawStationPass(Canvas&, const Pass&, int which, int count, Utc now, float t);
void drawStationFlight(Canvas&, const Pass&, float along, float t);  // `along` is 0 to 1

class StationMode : public Mode {
 public:
  void open(int, const ModeContext&) override { which_ = 0, playing_ = -1, t_.restart(); }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override { if (!passes_.empty()) playing_ = 0; }
  void step(double dt, const ModeContext&) override;
  void draw(Canvas&, const ModeContext&) const override;
  bool needsClock() const override { return true; }
  bool wantsStation() const override { return true; }
  const std::vector<Pass>& passes() const { return passes_; }

 private:
  void look(const ModeContext&);

  PassFinder finder_;
  double epoch_ = 0;  // which orbit it is looking with
  HomeSpot home_;
  Utc searched_ = 0;
  std::vector<Pass> passes_;  // what it found last
  bool found_ = false;        // it has looked through all the days
  int which_ = 0;
  double playing_ = -1;  // how far along, -1 when it is not
  Ticker t_;
};
