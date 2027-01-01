// Guess the route: a flight crosses the map, and you pick its two airports. To
// add questions, add to kRoutes. The maps are drawn like those for real flights.
#pragma once
#include "mode.h"
#include "route_map.h"

struct RouteQuestion {
  const char *from, *to;     // the answer
  const char* wrong[2];      // like "JFK-LAX". Keep them clearly different on the map
  std::string answer() const { return std::string(from) + "-" + to; }
};
extern const RouteQuestion kRoutes[];
extern const int kRouteCount;

struct RoutesState {
  int question = 0;             // in kRoutes
  std::string options[3];
  int chosen = 0, streak = 0;
  double answered = -1;         // seconds since, or negative
  double flying = 0;            // seconds since it was asked
  std::shared_ptr<const RouteMap> map;
  void ask(int question, int place);  // `place` of the right answer, 0 to 2
  bool right() const { return options[chosen] == kRoutes[question].answer(); }
};
void drawRoutes(Canvas&, const RoutesState&);

class RoutesMode : public Mode {
 public:
  const RoutesState& state() const { return s_; }

  void open(int, const ModeContext& in) override { next(in.random); }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override;
  void step(double dt, const ModeContext&) override;
  void draw(Canvas& c, const ModeContext&) const override { drawRoutes(c, s_); }

 private:
  void next(Random&);

  RoutesState s_;
  std::vector<uint8_t> deck_;  // still to ask, so that none comes back before the rest have been
};
