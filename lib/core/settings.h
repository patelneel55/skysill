// Everything the web UI can change about what is shown.
#pragma once
#include <cstdint>

enum class Screen : uint8_t { Flight, Map, Aircraft, Deck, Pickup, Everyone, Overhead, Alert, Following };

struct Settings {
  double slideSeconds = 30;
  double landingSoonFactor = 2;  // extra screen time in the last minutes of a flight
  int landingSoonMin = 30;
  int activeBeforeMin = 60;      // before departure
  int activeAfterMin = 45;       // after landing
  double overheadRadiusMi = 10;
  double planeSeconds = 10;      // for each plane overhead
  uint32_t disabledScreens = 0;  // bit per Screen

  bool enabled(Screen s) const { return !(disabledScreens >> static_cast<int>(s) & 1); }
};
