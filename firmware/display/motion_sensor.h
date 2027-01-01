// The board's motion sensor, a QMI8658. Without one, nothing is ever felt.
#pragma once
#include <atomic>

#include "controls.h"

class MotionSensor {
 public:
  bool begin();
  // Passes on what happened since the last time.
  void report(Controls&);

 private:
  void watch();

  uint8_t address_ = 0;
  std::atomic<bool> knocked_{false}, shaken_{false};
};
