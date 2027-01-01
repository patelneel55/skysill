// Everything the phone page can change about how the display behaves.
#pragma once
#include <cstdint>

enum class Screen : uint8_t { Flight, Map, Aircraft, Deck, Cockpit, Day, Pickup, Everyone, Overhead, Alert, Following };
constexpr int kScreenCount = static_cast<int>(Screen::Following) + 1;

struct Settings {
  int slideSeconds = 30;
  int planeSeconds = 10;         // for each plane overhead
  int overheadRadiusMi = 10;
  int brightness = 80, nightBrightness = 15;  // percent
  int night = 0;                 // 1 dims from nightFrom to nightTo, hours on the clock at home
  int nightFrom = 22, nightTo = 7;
  int utcOffsetMin = 0;          // the phone's, for when there is no home yet
  int extraMin = 10;             // traffic, parking, walking in
  uint32_t disabledScreens = 0;  // bit per Screen

  // Not on the phone page.
  double landingSoonFactor = 2;  // extra screen time in the last minutes of a flight
  int landingSoonMin = 30;
  int activeBeforeMin = 60;      // before departure
  int activeAfterMin = 45;       // after landing

  bool enabled(Screen s) const { return !(disabledScreens >> static_cast<int>(s) & 1); }
  void enable(Screen s, bool on) {
    const uint32_t bit = 1u << static_cast<int>(s);
    disabledScreens = on ? disabledScreens & ~bit : disabledScreens | bit;
  }
};

// The numbers among them, by the names the phone page uses. To add a setting,
// give it a field above, a line here and a control in data/index.html.
struct NumberSetting {
  const char* name;
  int Settings::*value;
  int low, high;
};
constexpr NumberSetting kNumberSettings[] = {
    {"slide", &Settings::slideSeconds, 2, 60},
    {"plane", &Settings::planeSeconds, 3, 60},
    {"radius", &Settings::overheadRadiusMi, 2, 50},
    {"brightness", &Settings::brightness, 5, 100},
    {"nightBrightness", &Settings::nightBrightness, 0, 100},
    {"night", &Settings::night, 0, 1},
    {"nightFrom", &Settings::nightFrom, 0, 23},
    {"nightTo", &Settings::nightTo, 0, 23},
    {"utcOffset", &Settings::utcOffsetMin, -840, 840},
    {"extra", &Settings::extraMin, 0, 60},
};
