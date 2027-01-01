// What the display can do besides showing flights, and the menu that leads
// there. The design is in docs/knob/, and test/ compares these with it.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "canvas.h"
#include "flight.h"

enum class Mode { Live, Follow, Timer, World, Land, Tails, Scenes };

struct ClockCity {
  std::string name, who;  // `who` is flying from or to there, if anyone
  int minute = 0;         // of the local day
};

// What the modes need to know, new each frame.
struct ModeInput {
  const std::vector<OverheadPlane>& planes;
  bool planesKnown;
  double radiusMi;
  const FollowedPlane* followed;  // null when there is none
  const std::vector<ClockCity>& cities;
  int localMinute;                // at home
  double holding;                 // see Controls
};

struct TimerState {
  int minutes = 25;
  double left = 25 * 60;  // seconds
  bool running = false;
  double done = -1;       // seconds since it finished, or negative
};

struct WorldState {
  size_t city = 0;
  bool planning = false;
  int shift = 0;  // hours, while planning
};

struct LandState {
  enum class Stage { Ready, Flying, Over } stage = Stage::Ready;
  double x = 4, y = 4, wantY = 4, off = 0, sink = 0;
  int samples = 0, score = 0;  // 0 also means it went wrong
  const char* result = "";
  std::string detail;
  static double path(double x);
  void step(double dt);
};

struct TailsState {
  int question = 0;                     // in kTails
  int options[3] = {0, 1, 2}, chosen = 0;
  double answered = -1;                 // seconds since, or negative
  int streak = 0;
};

struct Airline {
  const char* name;
  uint32_t body, wide, narrow;  // simplified colors, not logos
};
extern const Airline kAirlines[];
extern const int kAirlineCount;

struct MenuState {
  bool open = false;
  int folder = 0, item = 0;
  bool inside = false;  // a folder is open
};

class Modes {
 public:
  Modes() { ask(); }

  Mode mode() const { return mode_; }
  bool menuOpen() const { return menu_.open; }
  const char* name() const;  // as in the menu
  void open(Mode, int option = 0);
  void openFollow(const std::string& plane, const std::vector<OverheadPlane>&);

  void turn(int by, const ModeInput&);
  void click(const ModeInput&);
  void press();     // opens the menu, goes back a level, then closes it
  void home() { open(Mode::Live); }
  void step(double dt, bool hidden = false);  // hidden: something else covers it, so games wait

  // The plane chosen on the radar, or null.
  const OverheadPlane* chosen(const std::vector<OverheadPlane>&) const;
  void say(const std::string& above, const std::string& main, bool good);  // for a moment

  // Not for Live without the menu: that is the Display's job.
  void draw(Canvas&, const ModeInput&) const;

  const TimerState& timer() const { return timer_; }
  const MenuState& menu() const { return menu_; }
  const TailsState& tails() const { return tails_; }

 private:
  void ask();  // the next tail
  int random(int below);

  Mode mode_ = Mode::Live;
  MenuState menu_;
  double t_ = 0, menuTime_ = 0;
  std::string plane_;
  size_t planeIndex_ = 0, fact_ = 0;
  std::string above_, main_;
  bool good_ = true;
  double saying_ = 0;
  TimerState timer_;
  WorldState world_;
  LandState land_;
  TailsState tails_;
  int scene_ = 0;
  bool sceneClock_ = false;
  uint32_t seed_ = 1;
};
