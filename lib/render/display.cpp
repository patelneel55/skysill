#include "display.h"

#include <algorithm>

#include "screens.h"

void Display::refresh(const DisplayInput& in, Utc now) {
  active_.clear();
  alerts_.clear();
  for (const auto& f : in.flights) {
    if (needsAlert(f)) alerts_.push_back(makeView(f, now));
    else if (isActive(f, now, in.settings)) active_.push_back(makeView(f, now));
  }
}

void Display::frame(const DisplayInput& in, Utc now, double dt, Canvas& c) {
  refresh(in, now);
  rotator_.update(buildPlaylist(active_, alerts_, in.settings, rotator_.cycle()), dt);

  c.clear();
  const Slide* slide = rotator_.current();
  if (!slide) return;
  const double t = rotator_.screenTime();
  const auto& pool = slide->screen == Screen::Alert ? alerts_ : active_;
  const auto it = std::find_if(pool.begin(), pool.end(), [&](const FlightView& v) { return v.id == slide->flightId; });
  const FlightView* v = it == pool.end() ? nullptr : &*it;

  switch (slide->screen) {
    case Screen::Overhead: drawOverhead(c, in.overhead, in.settings.overheadRadiusMi, t, in.overheadKnown); break;
    case Screen::Everyone: {
      const int first = slide->page * kPeoplePerPage;
      drawEveryone(c, &active_[first], std::min<int>(kPeoplePerPage, active_.size() - first));
      break;
    }
    case Screen::Flight: if (v) drawFlight(c, *v, t); break;
    case Screen::Map: if (v && v->map) drawMap(c, *v); break;
    case Screen::Aircraft: if (v) drawAircraft(c, *v, t); break;
    case Screen::Deck: if (v) drawDeck(c, *v); break;
    case Screen::Pickup: if (v) drawPickup(c, *v, t); break;
    case Screen::Alert: if (v) drawAlert(c, *v); break;
  }
  if (rotator_.count() > 1 && rotator_.elapsed() < kWipeSeconds) drawWipe(c, rotator_.elapsed() / kWipeSeconds);
}
