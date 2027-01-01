// What the guessing games share: three answers, one pick, and then the next
// question. To make another, give it a state that starts with QuizState, and say
// what it asks and how it looks.
#pragma once
#include "mode.h"

struct QuizState {
  int question = 0;
  int chosen = 0, streak = 0;
  double answered = -1;  // seconds since, or negative
  void ask(int q) { question = q, chosen = 0, answered = -1; }
};

class QuizMode : public Mode {
 public:
  void open(int, const ModeContext& in) override { next(in.random); }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override;
  void step(double dt, const ModeContext&) override;

 protected:
  explicit QuizMode(double answerSeconds) : answerSeconds_(answerSeconds) {}
  virtual void next(Random&) = 0;  // asks another
  virtual bool right() const = 0;  // for the answer chosen now
  virtual QuizState& quiz() = 0;

 private:
  const double answerSeconds_;  // how long the right answer stays up
};
