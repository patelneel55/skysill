// The hall of fame: aircraft everyone should know, each with a drawing and a
// few facts. To add one, add it to kLegends in fame.cpp.
#pragma once
#include "mode.h"

struct Legend {
  const char* name;
  const char* second;  // the rest of a long name, for the line below it
  const char* year;    // of its first flight
  const char* facts[3];  // 25 letters fit
  void (*draw)(Canvas&, int x, int y, float t);  // about 60 x 26, its nose to the right
};
extern const std::vector<Legend> kLegends;

// `arrived` is how many seconds it has had to fly in.
void drawLegend(Canvas&, const Legend&, int fact, float arrived, float t);

class FameMode : public Mode {
 public:
  void open(int, const ModeContext&) override { fact_ = 0, arrived_ = 0, t_.restart(); }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override { fact_ = (fact_ + 1) % 3; }
  void step(double dt, const ModeContext&) override { t_.step(dt), arrived_ += dt; }
  void draw(Canvas& c, const ModeContext&) const override { drawLegend(c, kLegends[which_], fact_, static_cast<float>(arrived_), t_); }

 private:
  int which_ = 0, fact_ = 0;
  double arrived_ = 0;
  Ticker t_;
};
