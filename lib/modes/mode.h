// What every mode is. Each has its own file in one of the folders here, and a
// line in registry.cpp that puts it in the menu. To add one:
//
//   1. Write a class that fills in the parts of Mode it needs.
//   2. Add its line to registry.cpp.
//
// A mode is made once and kept, so it can hold on to scores and the like. It
// only knows what is in ModeContext, so test/ can run one by itself. Use float,
// not double, for anything done per pixel: the ESP32-S3 is slow with double.
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "canvas.h"
#include "flight.h"
#include "heavens.h"
#include "orbit.h"
#include "sky.h"
#include "sound.h"

class Random {
 public:
  int below(int n) { return static_cast<int>(next() % static_cast<uint32_t>(n)); }
  float unit() { return static_cast<float>(next() & 0xffff) / 65536.f; }  // 0 up to, not including, 1
  void stir(uint32_t by) { seed_ += by; }

 private:
  uint32_t next() { return (seed_ = seed_ * 1664525u + 1013904223u) >> 8; }
  uint32_t seed_ = 1;
};

// Seconds for animations. Starts again every four hours: these are pictures to
// leave on, and after days a float has no room left for the time between frames.
class Ticker {
 public:
  void restart() { t_ = 0; }
  void step(double dt) { t_ = std::fmod(t_ + dt, 4 * 3600); }
  double seconds() const { return t_; }
  operator float() const { return static_cast<float>(t_); }

 private:
  double t_ = 0;
};

struct ClockCity {
  std::string name, who;  // `who` is flying from or to there, if anyone
  int minute = 0;         // of the local day
};

// What a mode may ask of the device.
class ModeHost {
 public:
  virtual ~ModeHost() = default;
  enum class Tracked { No, Picked, Listed };  // from the radar, or added on a phone for somebody
  virtual Tracked tracked(const OverheadPlane&) const = 0;
  // Puts it with the flights, like one added on a phone. False when there is no room.
  virtual bool follow(const OverheadPlane&) = 0;
  virtual void stopFollowing(const OverheadPlane&) = 0;
};

// What is true now. New each frame.
struct ModeContext {
  Random& random;
  ModeHost& host;
  Utc now = 0;
  int64_t local = 0;      // the clock at home, as seconds since 1970 there
  double holding = 0;     // how far a long hold of the knob has got, 0 to 1
  const std::vector<OverheadPlane>& planes;
  bool planesKnown = true;
  int radiusMi = 10;
  const std::vector<ClockCity>& cities;     // home first
  SunTimes sun = {};
  const Forecast& forecast;
  HomeSpot home = {};
  const Orbit* station = nullptr;  // null until it is known
  const Sound* sound = nullptr;    // null while nothing is listening

  int minute() const { return static_cast<int>(local % 86400 / 60); }
  int64_t day() const { return local / 86400; }
  int minuteAt(Utc t) const { return static_cast<int>(((t + local - now) / 60) % 1440); }  // on the clock at home
};

class Mode {
 public:
  virtual ~Mode() = default;

  // It was chosen in the menu. `option` is from its line in the registry.
  virtual void open(int /*option*/, const ModeContext&) {}
  virtual int option() const { return 0; }  // the one that is on now

  // The knob and the button. `down` is the moment the knob goes in, `ago`
  // seconds before now. A click or a hold follows once it is clear which it is.
  virtual void turn(int /*by*/, const ModeContext&) {}
  virtual void down(double /*ago*/, const ModeContext&) {}
  virtual void click(const ModeContext&) {}
  virtual void hold(const ModeContext&) {}
  virtual void knock(const ModeContext&) {}  // on the desk or the case
  virtual void shake(const ModeContext&) {}
  virtual bool back(const ModeContext&) { return false; }  // false opens the menu instead

  virtual void step(double /*dt*/, const ModeContext&) {}        // while it is on screen
  virtual void background(double /*dt*/, const ModeContext&) {}  // always, before step
  virtual void draw(Canvas&, const ModeContext&) const = 0;      // onto a cleared canvas

  // True takes the display over from anything else until it is false again.
  virtual bool calling() const { return false; }
  virtual bool leaving() const { return false; }  // finished, so go back to the flights
  virtual float light() const { return 0; }       // 1 lifts the brightness all the way up

  virtual bool needsClock() const { return false; }     // means nothing until the time is known
  virtual bool wantsPlanes() const { return false; }    // fetch these while it is open
  virtual bool wantsForecast() const { return false; }
  virtual bool wantsStation() const { return false; }
  virtual bool wantsSound() const { return false; }    // the microphone is only on for this

  // Kept while the power is off. Written soon after it changes.
  virtual std::string saved() const { return ""; }
  virtual void restore(const std::string&) {}
};
