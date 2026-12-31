// The whole display: current data in, one finished frame out. The desktop
// simulator and the ESP32 both run this, so what you see is what will ship.
#pragma once
#include <vector>

#include "canvas.h"
#include "flight.h"
#include "playlist.h"

struct DisplayInput {
  std::vector<TrackedFlight> flights;
  std::vector<OverheadPlane> overhead;
  bool overheadKnown = true;  // false while there is no recent answer
  Settings settings;
};

class Display {
 public:
  // `now` picks what is true, `dt` is real seconds since the last frame.
  void frame(const DisplayInput&, Utc now, double dt, Canvas&);
  void next() { rotator_.next(); }
  const Rotator& rotator() const { return rotator_; }

 private:
  void refresh(const DisplayInput&, Utc now);
  size_t planeShown(const std::vector<OverheadPlane>&, double seconds, double dt);

  Rotator rotator_;
  std::vector<FlightView> active_, alerts_;
  std::string plane_;  // the one overhead being described
  size_t planeIndex_ = 0;
  double planeTime_ = 0;
};
