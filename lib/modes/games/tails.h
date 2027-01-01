// Guess the tail: which airline is this? To add airlines, add to kAirlines.
#pragma once
#include <array>

#include "games/quiz.h"

struct Airline {
  const char* name;
  uint32_t body, wide, narrow;  // simplified colors, not logos
};
extern const Airline kAirlines[];
extern const int kAirlineCount;

using TailPicture = std::array<uint8_t, 32 * 32 * 3>;
// Slow, so draw each one once and keep it.
TailPicture paintTail(const Airline&);

struct TailsState : QuizState {
  int options[3] = {0, 1, 2};  // in kAirlines, like the question
  bool right() const { return options[chosen] == question; }
};
void drawTails(Canvas&, const TailsState&, const TailPicture&);

class TailsMode : public QuizMode {
 public:
  TailsMode() : QuizMode(1.7) {}
  const TailsState& state() const { return s_; }

  void draw(Canvas& c, const ModeContext&) const override { drawTails(c, s_, tail_); }

 private:
  void next(Random&) override;
  bool right() const override { return s_.right(); }
  QuizState& quiz() override { return s_; }

  TailsState s_;
  TailPicture tail_{};
};
