#include "games/quiz.h"

#include "art.h"

void QuizMode::turn(int by, const ModeContext&) {
  QuizState& q = quiz();
  if (q.answered < 0) q.chosen = art::wrapInt(q.chosen + by, 3);
}

void QuizMode::click(const ModeContext&) {
  QuizState& q = quiz();
  if (q.answered >= 0) return;
  q.answered = 0;
  q.streak = right() ? q.streak + 1 : 0;
}

void QuizMode::step(double dt, const ModeContext& in) {
  QuizState& q = quiz();
  if (q.answered >= 0 && (q.answered += dt) > answerSeconds_) next(in.random);
}
