// Reaction test. Wait for green, then push the knob. Up to four take turns.
#pragma once
#include "mode.h"

struct ReactionState {
  static constexpr int kMostPlayers = 4, kTooSoon = 9999;
  enum class Stage { Setup, Wait, Go, Result, Ranking } stage = Stage::Setup;
  int count = 1, player = 0;
  int ms[kMostPlayers] = {};   // for each player, or kTooSoon
  double time = 0;             // seconds in this stage
  std::vector<int> ranking() const;  // players, quickest first
};
void drawReaction(Canvas&, const ReactionState&, float t);

class Reaction {  // the rules, without the drawing
 public:
  using Stage = ReactionState::Stage;

  void players(int by);
  void push(double ago, Random&);  // the moment the knob goes in, `ago` seconds before now
  void step(double dt);
  const ReactionState& state() const { return s_; }

 private:
  void arm(Random&);

  ReactionState s_;
  double wait_ = 0;
};

class ReactionMode : public Mode {
 public:
  const Reaction& game() const { return game_; }

  void open(int, const ModeContext&) override { game_ = {}, t_ = 0; }
  void turn(int by, const ModeContext&) override { game_.players(by); }
  // Not click: that only comes once the knob is let go, which is too late.
  void down(double ago, const ModeContext& in) override { game_.push(ago, in.random); }
  void step(double dt, const ModeContext&) override { t_ += dt, game_.step(dt); }
  void draw(Canvas& c, const ModeContext&) const override { drawReaction(c, game_.state(), static_cast<float>(t_)); }

 private:
  Reaction game_;
  double t_ = 0;
};
