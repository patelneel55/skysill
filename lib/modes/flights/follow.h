// Turn through the planes on the radar, and hold the knob to follow one. From then
// on it is one of the flights, so this goes back to those.
#pragma once
#include "mode.h"
#include "plane_picker.h"

class FollowMode : public Mode {
 public:
  void choose(const std::string& plane) { picker_.choose(plane); }
  const OverheadPlane* chosen(const std::vector<OverheadPlane>&) const;  // null when there are none

  void open(int, const ModeContext&) override;
  void turn(int by, const ModeContext& in) override { picker_.turn(by, in.planes); }
  void hold(const ModeContext&) override;
  void step(double dt, const ModeContext&) override;
  void draw(Canvas&, const ModeContext&) const override;
  bool wantsPlanes() const override { return true; }
  bool leaving() const override { return going_ && saying_ <= 0; }

 private:
  void say(const std::string& above, const std::string& main, bool good);  // for a moment

  PlanePicker picker_;
  Ticker t_;
  double saying_ = 0;
  std::string above_, main_;
  bool good_ = true, going_ = false;
};
