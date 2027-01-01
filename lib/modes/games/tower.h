// Air traffic control. Planes circle until you clear them to land. Keep them
// apart on the way in, and bring each one down before it runs out of fuel.
#pragma once
#include "mode.h"

struct TowerPlane {
  enum class Leg { Circling, Joining, Final };
  const char* name = "";
  Leg leg = Leg::Circling;
  bool outer = false;    // which of the two rings
  float angle = 0;       // on the ring
  float x = 0, y = 0, heading = 0;
  float fuel = 1;
  float speed = 13;
  float range = 38;      // seconds of fuel when full
  bool down = false;
};

struct TowerRules {  // change these to change how hard it is
  size_t most = 6;             // planes at once
  float every = 5, least = 2.6f, faster = .025f;  // seconds between planes, and how that shrinks
  float fuel = 38, leastFuel = 16, thirstier = .12f;  // seconds a new plane can circle, and how that shrinks
  float tooClose = 4.5f;
};

struct TowerState {
  enum class Stage { Ready, Playing, Over } stage = Stage::Ready;
  std::vector<TowerPlane> planes;
  size_t chosen = 0;
  int landed = 0;
  std::string reason, who;  // why it ended
  const TowerPlane* choice() const;  // null unless it is still circling
};
void drawTower(Canvas&, const TowerState&, float t);

class Tower {  // the rules, without the drawing
 public:
  static constexpr float kJoinX = 80, kRunwayY = 16, kRunwayEnd = 125;

  explicit Tower(TowerRules rules = {}) : rules_(rules) {}

  void start(Random&);
  void choose(int by);  // the next one still circling
  void clear();         // the chosen one may land
  void step(float dt, Random&);

  const TowerState& state() const { return s_; }
  bool playing() const { return s_.stage == TowerState::Stage::Playing; }

  static void place(float angle, bool outer, float& x, float& y);  // on a ring

 private:
  void arrive(Random&, float angle, float fuel);
  void end(const char* reason, const std::string& who);

  TowerRules rules_;
  TowerState s_;
  int count_ = 0;
  float time_ = 0, next_ = 0, over_ = 0;
};

class TowerMode : public Mode {
 public:
  const Tower& game() const { return game_; }

  void open(int, const ModeContext&) override { game_ = Tower(), t_ = 0; }
  void turn(int by, const ModeContext&) override { game_.choose(by); }
  void click(const ModeContext&) override;
  void step(double dt, const ModeContext&) override;
  void draw(Canvas& c, const ModeContext&) const override { drawTower(c, game_.state(), static_cast<float>(t_)); }

 private:
  Tower game_;
  double t_ = 0;
};
