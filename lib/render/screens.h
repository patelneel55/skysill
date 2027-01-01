// The screens. Each draws onto a cleared canvas. `t` is seconds and only drives
// animation. Layouts come from simulator.html, and test/ holds them to it.
#pragma once
#include <vector>

#include "canvas.h"
#include "flight.h"

void drawFlight(Canvas&, const FlightView&, double t);
void drawMap(Canvas&, const FlightView&);  // needs v.map
void drawAircraft(Canvas&, const FlightView&, double t);
void drawDeck(Canvas&, const FlightView&);
void drawPickup(Canvas&, const FlightView&, double t);
void drawEveryone(Canvas&, const FlightView* people, int count);  // up to 3
// `shown` is the plane to describe. `known` is false while there is no recent answer.
void drawOverhead(Canvas&, const std::vector<OverheadPlane>&, size_t shown, double radiusMi, double t, bool known = true);
void drawAlert(Canvas&, const FlightView&, double t = 0);  // cancelled or diverted
void drawFollowing(Canvas&, const FollowedPlane&, size_t fact);  // `fact` counts through facts()
// The strip along the bottom while someone turns the knob.
void drawScreenName(Canvas&, const std::string& name, size_t index, size_t count, bool automatic);
void drawSmallPlane(Canvas&, int x, int y);  // 7 x 5, centered

// Setup messages, with a QR code on the left when there is one to scan.
struct QrText {
  std::string before, digits, after;  // digits are kept apart because they pack tighter
  bool empty() const { return before.empty(); }
};
void drawMessage(Canvas&, const QrText&, const std::string& above, const std::string& main, const std::string& below);

constexpr double kWipeSeconds = 0.35;
void drawWipe(Canvas&, double fraction);  // covers what the wipe has not revealed yet
