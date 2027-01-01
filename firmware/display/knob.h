// Hears from the small board that reads the knob and the button.
#pragma once
#include <mutex>
#include <vector>

#include "controls.h"
#include "knob_link.h"

class Knob {
 public:
  void begin();
  // Passes on what happened since the last time.
  void report(Controls&);
  double bothHeld() const;  // seconds that the knob and the button have been in together

 private:
  void listen();

  struct Event {
    KnobState state;
    int steps;
    int64_t at;  // microseconds
  };
  std::mutex mutex_;
  KnobReceiver receiver_;
  std::vector<Event> events_;
  int64_t heard_ = 0, reported_ = 0, bothSince_ = 0;
};
