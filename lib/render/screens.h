// The flight screens. Each draws onto a cleared canvas. `t` is seconds and only
// drives animation. Layouts come from simulator.html, and test/ holds them to it.
//
// To add one: a value in Screen (settings.h), a line in kScreens and in
// drawScreen (screens.cpp), its drawing, and when to show it (playlist.cpp). The
// phone page and the simulator find out about it by themselves.
#pragma once
#include <vector>

#include "canvas.h"
#include "cockpit.h"
#include "flight.h"

struct ScreenInfo {
  const char* id;     // for the phone page, and for saving. Never change one
  const char* name;
  const char* about;  // for the phone page
  bool optional;      // can be turned off there
};
const ScreenInfo& infoFor(Screen);
bool findScreen(const std::string& id, Screen& out);

// What the screens draw from. Each needs only some of it, and draws nothing
// without that.
struct ScreenData {
  const FlightView* flight = nullptr;
  const FlightView* people = nullptr;  // for Everyone
  int peopleCount = 0;
  const std::vector<OverheadPlane>* planes = nullptr;
  size_t plane = 0;         // the one to describe
  double radiusMi = 10;
  bool planesKnown = true;
  const FollowedPlane* followed = nullptr;
  const Instruments* instruments = nullptr;  // for Cockpit
};
void drawScreen(Canvas&, Screen, const ScreenData&, double t);

void drawFlight(Canvas&, const FlightView&, double t);
void drawMap(Canvas&, const FlightView&);  // needs v.map
void drawAircraft(Canvas&, const FlightView&, double t);
void drawDeck(Canvas&, const FlightView&);
void drawDay(Canvas&, const FlightView&, double t);  // needs v.day
void drawPickup(Canvas&, const FlightView&, double t);
void drawEveryone(Canvas&, const FlightView* people, int count);  // up to 3
// `shown` is the plane to describe. `known` is false while there is no recent answer.
void drawOverhead(Canvas&, const std::vector<OverheadPlane>&, size_t shown, double radiusMi, double t, bool known = true);
void drawAlert(Canvas&, const FlightView&, double t = 0);  // cancelled or diverted
void drawHoldToFollow(Canvas&, bool stop, double fraction);  // while the knob is held in
void drawFollowing(Canvas&, const FollowedPlane&, size_t fact);  // `fact` counts through facts()
// The strip along the bottom while someone turns the knob.
void drawScreenName(Canvas&, const std::string& name, size_t index, size_t count, bool automatic);

// Setup messages, with a QR code on the left when there is one to scan.
struct QrText {
  std::string before, digits, after;  // digits are kept apart because they pack tighter
  bool empty() const { return before.empty(); }
};
void drawMessage(Canvas&, const QrText&, const std::string& above, const std::string& main, const std::string& below);

constexpr double kWipeSeconds = 0.35;
void drawWipe(Canvas&, double fraction);  // covers what the wipe has not revealed yet
