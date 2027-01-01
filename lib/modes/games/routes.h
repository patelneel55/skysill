// Guess the route: a flight crosses the map, and you pick its two airports. To
// add questions, add to kRoutes. The maps are drawn like those for real flights.
#pragma once
#include "games/quiz.h"
#include "route_map.h"

struct RouteQuestion {
  const char *from, *to;     // the answer
  const char* wrong[2];      // like "JFK-LAX". Keep them clearly different on the map
  std::string answer() const { return std::string(from) + "-" + to; }
};
extern const RouteQuestion kRoutes[];
extern const int kRouteCount;

struct RoutesState : QuizState {  // the question is in kRoutes
  std::string options[3];
  double flying = 0;  // seconds since it was asked
  std::shared_ptr<const RouteMap> map;
  void ask(int question, int place);  // `place` of the right answer, 0 to 2
  bool right() const { return options[chosen] == kRoutes[question].answer(); }
};
void drawRoutes(Canvas&, const RoutesState&);

class RoutesMode : public QuizMode {
 public:
  RoutesMode() : QuizMode(2.4) {}
  const RoutesState& state() const { return s_; }

  void step(double dt, const ModeContext&) override;
  void draw(Canvas& c, const ModeContext&) const override { drawRoutes(c, s_); }

 private:
  void next(Random&) override;
  bool right() const override { return s_.right(); }
  QuizState& quiz() override { return s_; }

  RoutesState s_;
  std::vector<uint8_t> deck_;  // still to ask, so that none comes back before the rest have been
};
