// Guess the tail: which airline is this? To add airlines, add to kAirlines.
#pragma once
#include <array>

#include "mode.h"

struct Airline {
  const char* name;
  uint32_t body, wide, narrow;  // simplified colors, not logos
};
extern const Airline kAirlines[];
extern const int kAirlineCount;

using TailPicture = std::array<uint8_t, 32 * 32 * 3>;
// Slow, so draw each one once and keep it.
TailPicture paintTail(const Airline&);

struct TailsState {
  int question = 0;                     // in kAirlines
  int options[3] = {0, 1, 2}, chosen = 0;
  double answered = -1;                 // seconds since, or negative
  int streak = 0;
  bool right() const { return options[chosen] == question; }
};
void drawTails(Canvas&, const TailsState&, const TailPicture&);

class TailsMode : public Mode {
 public:
  const TailsState& state() const { return s_; }

  void open(int, const ModeContext& in) override { ask(in.random); }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override;
  void step(double dt, const ModeContext&) override;
  void draw(Canvas& c, const ModeContext&) const override { drawTails(c, s_, tail_); }

 private:
  void ask(Random&);

  TailsState s_;
  TailPicture tail_{};
};
