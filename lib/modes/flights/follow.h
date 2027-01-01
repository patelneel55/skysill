// Turn through the planes on the radar, and hold the knob to follow one.
#pragma once
#include "mode.h"

class FollowMode : public Mode {
 public:
  void choose(const std::string& plane) { plane_ = plane; }
  const OverheadPlane* chosen(const std::vector<OverheadPlane>&) const;  // null when there are none

  void open(int, const ModeContext&) override;
  void turn(int by, const ModeContext&) override;
  void hold(const ModeContext&) override;
  void step(double dt, const ModeContext&) override;
  void draw(Canvas&, const ModeContext&) const override;
  bool wantsPlanes() const override { return true; }

 private:
  void say(const std::string& above, const std::string& main, bool good);  // for a moment

  std::string plane_;
  size_t index_ = 0;  // where it was in the list, for when it leaves
  size_t fact_ = 0;
  Ticker t_;
  double saying_ = 0;
  std::string above_, main_;
  bool good_ = true;
};
