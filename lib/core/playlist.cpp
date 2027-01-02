#include "playlist.h"

#include <algorithm>

namespace {
std::vector<Screen> extras(const FlightView& v, const Settings& s) {
  std::vector<Screen> out;
  if (v.map && s.enabled(Screen::Map)) out.push_back(Screen::Map);
  if (s.enabled(Screen::Aircraft)) out.push_back(Screen::Aircraft);
  if (v.airborne() && s.enabled(Screen::Deck)) out.push_back(Screen::Deck);  // on the ground it is all zeros
  if (v.airborne() && s.enabled(Screen::Cockpit)) out.push_back(Screen::Cockpit);
  if (v.day && s.enabled(Screen::Day)) out.push_back(Screen::Day);
  return out;
}
}  // namespace

std::vector<Slide> buildPlaylist(const std::vector<FlightView>& active, const std::vector<FlightView>& alerts,
                                 const Settings& s, unsigned cycle, bool everything, const FlightView* following) {
  std::vector<Slide> out;
  const double usual = s.slideSeconds;
  for (const auto& v : alerts) out.push_back({Screen::Alert, v.id, 0, usual});
  if (!out.empty()) return out;

  const auto addFollowed = [&] {
    if (!following) return;
    out.push_back({Screen::Following, kFollowedId, 0, usual});
    if (following->speedMph > 0 && s.enabled(Screen::Cockpit)) out.push_back({Screen::Cockpit, kFollowedId, 0, usual});
  };
  if (active.empty()) {
    addFollowed();
    if (s.enabled(Screen::Overhead)) out.push_back({Screen::Overhead, 0, 0, usual});
    return out;
  }

  const auto add = [&](Screen screen, const FlightView& v) {
    const bool soon = v.airborne() && v.minutesLeft <= s.landingSoonMin;
    if (s.enabled(screen)) out.push_back({screen, v.id, 0, usual * (soon ? s.landingSoonFactor : 1)});
  };

  const auto addPickup = [&](const FlightView& v) {
    if (v.pickup && v.progress > .6) add(Screen::Pickup, v);
  };

  if (active.size() == 1) {
    const FlightView& v = active[0];
    add(Screen::Flight, v);
    for (const Screen extra : extras(v, s)) add(extra, v);
    addPickup(v);
  } else {
    if (s.enabled(Screen::Everyone))
      for (int page = 0; page * kPeoplePerPage < static_cast<int>(active.size()); page++)
        out.push_back({Screen::Everyone, 0, page, usual});
    for (const auto& v : active) {
      add(Screen::Flight, v);
      const auto more = extras(v, s);
      if (everything) for (const Screen extra : more) add(extra, v);
      else if (!more.empty()) add(more[cycle % more.size()], v);
      addPickup(v);
    }
  }
  // Someone is flying, so turning screens off must not hide them completely.
  if (out.empty())
    for (const auto& v : active) out.push_back({Screen::Flight, v.id, 0, usual});
  addFollowed();
  return out;
}

void Rotator::update(const std::vector<Slide>& list, double dt) {
  const bool had = !list_.empty();
  const auto key = had ? list_[index_].key() : Slide{}.key();
  list_ = list;
  for (auto it = shown_.begin(); it != shown_.end();) {
    const bool listed = std::any_of(list_.begin(), list_.end(), [&](const Slide& s) { return s.key() == it->first; });
    it = listed ? std::next(it) : shown_.erase(it);
  }
  if (list_.empty()) {
    index_ = 0;
    elapsed_ = 0;
    skip_ = held_ = false;
    steps_ = 0;
    return;
  }

  const auto found = std::find_if(list_.begin(), list_.end(), [&](const Slide& s) { return had && s.key() == key; });
  if (found == list_.end()) {  // the slide on screen is gone, so its place goes to the one after it
    index_ = had && index_ < list_.size() ? index_ : 0;
    elapsed_ = 0;
    if (!steps_) held_ = false;  // nobody chose this one
  } else {
    index_ = found - list_.begin();
    elapsed_ += dt;
    shown_[key] += dt;
    if (list_.size() > 1 && (skip_ || (!held_ && elapsed_ >= list_[index_].seconds))) {
      index_ = (index_ + 1) % list_.size();
      if (!index_) cycle_++;
      elapsed_ = 0;
    }
  }
  if (wanted_) {
    const auto it = std::find_if(list_.begin(), list_.end(), [this](const Slide& s) { return s.flightId == wanted_; });
    if (it != list_.end()) index_ = it - list_.begin(), elapsed_ = 0, wanted_ = 0;
  }
  if (steps_) {
    const int n = static_cast<int>(list_.size());
    index_ = ((static_cast<int>(index_) + steps_) % n + n) % n;
    elapsed_ = 0;
    steps_ = 0;
  }
  skip_ = false;
}

double Rotator::screenTime() const {
  if (list_.empty()) return 0;
  const auto it = shown_.find(list_[index_].key());
  return it == shown_.end() ? 0 : it->second;
}
