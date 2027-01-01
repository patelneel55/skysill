// Land the plane. The knob is your height; follow the dots down to the runway.
#pragma once
#include "mode.h"

struct Landing {  // the rules, without the drawing
  enum class Stage { Ready, Flying, Over } stage = Stage::Ready;
  float x = 4, y = 4, wantY = 4, off = 0, sink = 0;
  int samples = 0, score = 0;  // 0 also means it went wrong
  const char* result = "";
  std::string detail;

  static float path(float x);  // the height to be at
  void steer(int by);
  void step(float dt);
};
void drawLanding(Canvas&, const Landing&, float t);

class LandingMode : public Mode {
 public:
  const Landing& game() const { return game_; }

  void open(int, const ModeContext&) override { game_ = {}, t_ = 0; }
  void turn(int by, const ModeContext&) override { game_.steer(by); }
  void click(const ModeContext&) override;
  void step(double dt, const ModeContext&) override;
  void draw(Canvas& c, const ModeContext&) const override { drawLanding(c, game_, static_cast<float>(t_)); }

 private:
  Landing game_;
  double t_ = 0;
};
