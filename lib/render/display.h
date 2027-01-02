// The whole display: current data in, one finished frame out. The desktop
// simulator and the ESP32 both run this, so what you see is what will ship.
#pragma once
#include <vector>

#include "canvas.h"
#include "cockpit.h"
#include "flight.h"
#include "plane_picker.h"
#include "playlist.h"

struct DisplayInput {
  std::vector<TrackedFlight> flights;
  std::vector<OverheadPlane> overhead;
  bool overheadKnown = true;  // false while there is no recent answer
  Settings settings;
  bool following = false;     // `followed` is a plane picked from the radar that has no known route
  FollowedPlane followed;
};

class Display {
 public:
  // Call this when the flights have changed, and once a second.
  void update(const DisplayInput&, Utc now);
  void frame(const DisplayInput&, double dt, Canvas&);  // `dt` is real seconds since the last one
  void next() { rotator_.next(); }
  void turn(int by);  // choose a screen and stay on it
  void resume();      // go back to changing by itself
  void show(int flightId) { rotator_.show(flightId); }  // start with that one
  void renamed(int from, int to) { rotator_.renamed(from, to); }
  const std::string& planeShown() const { return picker_.name(); }  // name of the one on Overhead
  const Rotator& rotator() const { return rotator_; }

 private:
  size_t planeShown(const std::vector<OverheadPlane>&, double seconds, double dt);

  Rotator rotator_;
  std::vector<FlightView> active_, alerts_;
  Pilot pilot_;         // in the cockpit view
  PlanePicker picker_;  // the one overhead being described
  double label_ = 0;  // seconds left to show which screen this is
  double planeTime_ = 0;
};
