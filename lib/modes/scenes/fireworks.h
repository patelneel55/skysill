// Each click sends one up, and turning changes the color. Left alone, it puts
// on a slow show by itself.
#pragma once
#include "mode.h"

struct Shell {
  enum class Kind { Ring, Chrysanthemum, Willow } kind = Kind::Ring;
  float x = 64, y = 31, top = 9;  // bursts at `top`
  Rgb color;
  bool rising = true;
  float age = 0;   // seconds since it was launched, then since it burst
  float turn = 0;  // where its first spark points
};
constexpr int kShellColors = 7;  // the first is a mix
void drawFireworks(Canvas&, const std::vector<Shell>&, float t);
void drawShellColor(Canvas&, int color);

class FireworksMode : public Mode {
 public:
  const std::vector<Shell>& shells() const { return shells_; }

  void open(int, const ModeContext&) override;
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override;
  void step(double dt, const ModeContext&) override;
  void draw(Canvas&, const ModeContext&) const override;

 private:
  void launch(Random&);

  std::vector<Shell> shells_;
  int color_ = 0;
  Ticker t_;
  double next_ = 0, label_ = 0;
};
