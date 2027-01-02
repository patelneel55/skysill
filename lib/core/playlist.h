// Decides which screens to show, in what order and for how long.
#pragma once
#include <map>
#include <tuple>
#include <vector>

#include "flight.h"

struct Slide {
  Screen screen = Screen::Overhead;
  int flightId = 0;  // 0 for screens that are not about one flight
  int page = 0;      // Everyone only
  double seconds = 5;

  std::tuple<Screen, int, int> key() const { return {screen, flightId, page}; }
};

constexpr int kFollowedId = -1;  // the plane picked from the radar, while its route is unknown
constexpr int kPeoplePerPage = 3;

// `active` and `alerts` are in the order the user sees them. An empty result
// means there is nothing to show, so the display stays dark.
//
// With several people, each gets their Flight screen and one extra, which changes
// every time around. `cycle` counts the times around. With `everything`, they get
// all of their screens, for someone going through them with the knob.
// `following` adds a plane picked from the radar that is not in `active`.
std::vector<Slide> buildPlaylist(const std::vector<FlightView>& active, const std::vector<FlightView>& alerts,
                                 const Settings&, unsigned cycle = 0, bool everything = false, const FlightView* following = nullptr);

// Steps through a playlist that may change at any moment.
class Rotator {
 public:
  void update(const std::vector<Slide>& list, double dt);
  void next() { skip_ = true; }
  // Someone is choosing with the knob: move, then stay there until release(),
  // or until that screen is no longer there.
  void step(int by) { steps_ += by, held_ = true, wanted_ = 0; }
  // Goes to the first screen of that flight, as soon as there is one, and on from there.
  void show(int flightId) { release(), wanted_ = flightId; }
  void renamed(int from, int to) { if (wanted_ == from || (current() && current()->flightId == from)) show(to); }
  void release() { steps_ = 0, held_ = false, elapsed_ = .4; }  // its full time again, without the wipe
  bool held() const { return held_; }

  const Slide* current() const { return list_.empty() ? nullptr : &list_[index_]; }
  const std::vector<Slide>& list() const { return list_; }
  size_t count() const { return list_.size(); }
  size_t index() const { return index_; }
  double elapsed() const { return elapsed_; }
  unsigned cycle() const { return cycle_; }

  // Total time this slide has been on screen, across visits. Rotating details
  // use it so they carry on where they left off. With one shared clock, some
  // details would never come up when the slides and the details line up.
  double screenTime() const;

 private:
  std::vector<Slide> list_;
  std::map<std::tuple<Screen, int, int>, double> shown_;
  size_t index_ = 0;
  unsigned cycle_ = 0;
  double elapsed_ = 0;
  bool skip_ = false, held_ = false;
  int steps_ = 0;
  int wanted_ = 0;  // a flight, 0 for none
};
