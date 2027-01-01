// Where the space station is, and when it can be seen from home. The orbit comes
// from CelesTrak and is good for about a week.
#pragma once
#include <vector>

#include "heavens.h"

struct Orbit {
  double epoch = 0;         // UTC seconds, 0 = unknown
  double turnsPerDay = 0, oval = 0, tilt = 0, node = 0, nearest = 0, along = 0;  // in degrees
  double drag = 0;
  bool known() const { return epoch > 0 && turnsPerDay > 0; }
  // Small corrections by the astronauts add up, so an old orbit is minutes off.
  bool fresh(Utc now) const { return known() && std::abs(static_cast<double>(now) - epoch) < 10 * 86400.0; }
};

// SGP4, the sum that these orbits are made for. See "Revisiting Spacetrack
// Report #3" by Vallado and others. Only for what goes around in under 225
// minutes, which the station does in 93.
class Satellite {
 public:
  explicit Satellite(const Orbit&);
  struct Position { double x, y, z; };     // km from the middle of the earth. z is north
  Position at(double utc) const;
  Look lookFrom(const HomeSpot&, double utc) const;
  bool sunlit(double utc) const;

 private:
  double epoch_, M_, w_, node_, e_, i_, n_, bstar_;
  double cosI_, sinI_, con41_, x1mth2_, x7thm1_, eta_, cc1_, cc4_, cc5_, d2_, d3_, d4_;
  double mdot_, wdot_, nodeDot_, omgcof_, xmcof_, nodecf_, t2_, t3_, t4_, t5_, xlcof_, aycof_, delmo_, sinM_;
};

// One time it goes over while home is dark and it is still in the sun.
struct Pass {
  Utc from = 0, to = 0;
  Look first, last;
  double top = 0;  // how high it gets
};

// Looks for the next few, a little at a time: the ESP32 takes seconds for it.
class PassFinder {
 public:
  static constexpr int kDays = 10;
  static constexpr size_t kMost = 3;
  void start(const Orbit&, const HomeSpot&, Utc now);
  void work(int positions);  // works out about that many
  bool done() const { return done_; }
  const std::vector<Pass>& passes() const { return passes_; }

 private:
  bool visible(Utc, Look&) const;
  int secondsAway(double up) const;
  Satellite craft_{Orbit{}};
  HomeSpot home_;
  float perSecond_ = 0, closeness_ = 0;  // degrees along its orbit, and the size of the earth against it
  Utc at_ = 0, until_ = 0;
  bool done_ = true;
  std::vector<Pass> passes_;
};
