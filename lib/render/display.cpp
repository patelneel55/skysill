#include "display.h"

#include <algorithm>

#include "screens.h"
#include "text.h"

void Display::update(const DisplayInput& in, Utc now) {
  active_.clear();
  alerts_.clear();
  for (const auto& f : in.flights) {
    if (needsAlert(f)) alerts_.push_back(makeView(f, now));
    else if (isActive(f, now, in.settings)) active_.push_back(makeView(f, now));
  }
}

// Each plane overhead gets its time, one after another.
size_t Display::planeShown(const std::vector<OverheadPlane>& planes, double seconds, double dt) {
  if (planes.empty()) return 0;
  planeTime_ = picker_.settle(planes) ? planeTime_ + dt : 0;
  if (planeTime_ >= seconds) picker_.turn(1, planes), planeTime_ = 0;
  return picker_.find(planes);
}

namespace {
constexpr double kLabelSeconds = 1.1;
}  // namespace

void Display::turn(int by) {
  rotator_.step(by);
  label_ = kLabelSeconds;
}

void Display::resume() {
  if (rotator_.held()) label_ = kLabelSeconds;
  rotator_.release();
}

void Display::frame(const DisplayInput& in, double dt, Canvas& c) {
  rotator_.update(buildPlaylist(active_, alerts_, in.settings, rotator_.cycle(), rotator_.held(), in.following ? &in.followed.flight : nullptr), dt);

  c.clear();
  const Slide* slide = rotator_.current();
  if (!slide) return;
  const double t = rotator_.screenTime();
  const auto& pool = slide->screen == Screen::Alert ? alerts_ : active_;
  const auto it = std::find_if(pool.begin(), pool.end(), [&](const FlightView& v) { return v.id == slide->flightId; });
  const FlightView* v = slide->flightId == kFollowedId ? &in.followed.flight : it == pool.end() ? nullptr : &*it;

  ScreenData d;
  d.flight = v;
  d.planes = &in.overhead, d.planesKnown = in.overheadKnown, d.radiusMi = in.settings.overheadRadiusMi;
  d.followed = &in.followed;
  if (slide->screen == Screen::Overhead) d.plane = planeShown(in.overhead, in.settings.planeSeconds, dt);
  if (slide->screen == Screen::Everyone) {
    const int first = slide->page * kPeoplePerPage;
    d.people = &active_[first], d.peopleCount = std::min<int>(kPeoplePerPage, active_.size() - first);
  }
  if (slide->screen == Screen::Cockpit && v) pilot_.fly(*v, dt), d.instruments = &pilot_.instruments();
  drawScreen(c, slide->screen, d, t);

  label_ -= dt;
  if (label_ > 0 && slide->screen != Screen::Alert) {
    std::string name = rotator_.held() ? upper(plain(infoFor(slide->screen).name)) : "AUTOMATIC";
    if (rotator_.held() && v && active_.size() > 1) name += " " + (v->person.empty() ? v->flightNo : v->person);
    drawScreenName(c, name, rotator_.index(), rotator_.count(), !rotator_.held());
  }
  if (!rotator_.held() && rotator_.count() > 1 && rotator_.elapsed() < kWipeSeconds) drawWipe(c, rotator_.elapsed() / kWipeSeconds);
}
