// Days until something, with a small plane that gets closer each day. Dates are
// set with the knob. New Year is always there; the others go once they are past.
#pragma once
#include "mode.h"

struct Countdown {
  int kind = 0;     // in the table of labels; 0 is New Year
  int64_t day = 0;  // local days since 1970
  int span = 30;    // the plane leaves this many days before
};
constexpr int kCountdownKinds = 6;
const char* countdownLabel(int kind);

// `local` is as in ModeContext. `index` and `count` are for the dots.
void drawCountdown(Canvas&, const Countdown&, int64_t local, int index, int count, float t);
void drawPickDay(Canvas&, int64_t day, int daysFromNow);
void drawPickLabel(Canvas&, int kind, int64_t day);

class CountdownMode : public Mode {
 public:
  static constexpr int kMost = 12, kFurthest = 365;

  std::vector<Countdown> list(int64_t today) const;  // New Year and the others, soonest first

  void open(int, const ModeContext&) override;
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override;
  void hold(const ModeContext&) override;
  bool back(const ModeContext&) override;
  void step(double dt, const ModeContext&) override { t_.step(dt); }
  void background(double dt, const ModeContext&) override;
  void draw(Canvas&, const ModeContext&) const override;
  bool needsClock() const override { return true; }
  std::string saved() const override;
  void restore(const std::string&) override;

 private:
  enum class Stage { Looking, PickDay, PickLabel, Removing };
  Countdown shown(int64_t today) const;

  std::vector<Countdown> own_;
  int index_ = 0;
  Stage stage_ = Stage::Looking;
  int64_t day_ = 0;    // being added
  int kind_ = 1;
  bool remove_ = false;
  Ticker t_;
};
