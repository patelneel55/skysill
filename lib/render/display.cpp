#include "display.h"

#include <algorithm>

#include "screens.h"
#include "text.h"

void Display::refresh(const DisplayInput& in, Utc now) {
  active_.clear();
  alerts_.clear();
  for (const auto& f : in.flights) {
    if (needsAlert(f)) alerts_.push_back(makeView(f, now));
    else if (isActive(f, now, in.settings)) active_.push_back(makeView(f, now));
  }
}

// Planes come and go all the time, so this follows the plane, not its place in
// the list. When it leaves, the next one takes over.
size_t Display::planeShown(const std::vector<OverheadPlane>& planes, double seconds, double dt) {
  if (planes.empty()) return 0;
  planeTime_ += dt;
  if (planeIndex_ >= planes.size() || planes[planeIndex_].name != plane_) {
    const auto it = std::find_if(planes.begin(), planes.end(), [&](const OverheadPlane& p) { return p.name == plane_; });
    if (it == planes.end()) planeIndex_ %= planes.size(), planeTime_ = 0;
    else planeIndex_ = it - planes.begin();
  }
  if (planeTime_ >= seconds) planeIndex_ = (planeIndex_ + 1) % planes.size(), planeTime_ = 0;
  plane_ = planes[planeIndex_].name;
  return planeIndex_;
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

void Display::frame(const DisplayInput& in, Utc now, double dt, Canvas& c) {
  refresh(in, now);
  rotator_.update(buildPlaylist(active_, alerts_, in.settings, rotator_.cycle(), rotator_.held(), in.following), dt);

  c.clear();
  const Slide* slide = rotator_.current();
  if (!slide) return;
  const double t = rotator_.screenTime();
  const auto& pool = slide->screen == Screen::Alert ? alerts_ : active_;
  const auto it = std::find_if(pool.begin(), pool.end(), [&](const FlightView& v) { return v.id == slide->flightId; });
  const FlightView* v = it == pool.end() ? nullptr : &*it;

  ScreenData d;
  d.flight = v;
  d.planes = &in.overhead, d.planesKnown = in.overheadKnown, d.radiusMi = in.settings.overheadRadiusMi;
  d.followed = &in.followed;
  if (slide->screen == Screen::Overhead) d.plane = planeShown(in.overhead, in.settings.planeSeconds, dt);
  if (slide->screen == Screen::Everyone) {
    const int first = slide->page * kPeoplePerPage;
    d.people = &active_[first], d.peopleCount = std::min<int>(kPeoplePerPage, active_.size() - first);
  }
  drawScreen(c, slide->screen, d, t);

  label_ -= dt;
  if (label_ > 0 && slide->screen != Screen::Alert) {
    std::string name = rotator_.held() ? upper(infoFor(slide->screen).name) : "AUTOMATIC";
    if (rotator_.held() && v && active_.size() > 1) name += " " + v->person;
    drawScreenName(c, name, rotator_.index(), rotator_.count(), !rotator_.held());
  }
  if (!rotator_.held() && rotator_.count() > 1 && rotator_.elapsed() < kWipeSeconds) drawWipe(c, rotator_.elapsed() / kWipeSeconds);
}
