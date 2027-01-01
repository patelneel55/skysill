// The constellations that are up over home tonight, star by star. To add one,
// add it to kConstellations.
#pragma once
#include "mode.h"

struct Constellation {
  const char* name;  // 13 letters fit
  std::vector<Spot> stars;
  std::vector<std::pair<int, int>> lines;  // between which of them
};
extern const std::vector<Constellation> kConstellations;
Spot middleOf(const Constellation&);

// `drawn` is how many seconds the lines have had to appear, or -1 for no lines.
void drawConstellation(Canvas&, int which, const Viewing&, int minute, float drawn, float t);

class ConstellationsMode : public Mode {
 public:
  struct Found {
    int which;
    Viewing viewing;
  };
  const std::vector<Found>& found() const { return found_; }

  void open(int, const ModeContext&) override { foundAt_ = 0, drawn_ = 0, t_.restart(); }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override { lines_ = !lines_, drawn_ = 0; }
  void step(double dt, const ModeContext&) override;
  void draw(Canvas&, const ModeContext&) const override;
  bool needsClock() const override { return true; }

 private:
  size_t at() const;  // in found_

  std::vector<Found> found_;  // what is up first comes first
  Utc foundAt_ = 0;
  int which_ = -1;
  bool lines_ = true;
  double drawn_ = 0;
  Ticker t_;
};
