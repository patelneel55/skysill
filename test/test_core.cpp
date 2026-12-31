#include <algorithm>
#include <set>

#include "check.h"
#include "display.h"
#include "fixtures/people.h"
#include "route_maps.h"
#include "screens.h"

using namespace fixtures;

namespace {
constexpr Utc kMin = 60, kHour = 3600;
TrackedFlight neel() { return stories(.4)[0]; }
FlightView at(const TrackedFlight& f, Utc now) { return makeView(observe(f, now), now); }

std::string names(const std::vector<Slide>& list) {
  static const char* const n[] = {"Flight", "Map", "Aircraft", "Deck", "Pickup", "Everyone", "Overhead", "Alert"};
  std::string s;
  for (const auto& x : list) s += (s.empty() ? "" : " ") + std::string(n[static_cast<int>(x.screen)]) + (x.flightId ? std::to_string(x.flightId) : "");
  return s;
}

std::vector<FlightView> people(int n, double p = .4) {
  std::vector<FlightView> out;
  const auto all = stories(p);
  for (int i = 0; i < n; i++) {
    auto f = all[i % 3];
    f.id = i + 1;
    out.push_back(at(f, timeAt(p)));
  }
  return out;
}

void phases() {
  const auto f = neel();
  CHECK_EQ(at(f, kNeelDeparture - 130 * kMin).headline, "IN 2H 10M");
  CHECK(at(f, kNeelDeparture - 130 * kMin).phase == Phase::Scheduled);
  CHECK(at(f, kNeelDeparture - 40 * kMin).phase == Phase::Boarding);
  CHECK(at(f, timeAt(.05)).phase == Phase::Climb);
  CHECK(at(f, timeAt(.5)).phase == Phase::Cruise);
  CHECK(at(f, timeAt(.9)).phase == Phase::Descent);
  CHECK(at(f, kNeelArrival).phase == Phase::Landed);

  auto late = f;
  late.schedArr = late.estArr - 95 * kMin;
  const auto v = at(late, kNeelDeparture - 2 * kHour);
  CHECK(v.phase == Phase::Delayed);
  CHECK(v.late);
  CHECK(std::count(v.details.begin(), v.details.end(), "1H35 LATE") == 1);

  // Expected landing has passed with no report: hold at the airport, never "landed".
  auto quiet = observe(f, kNeelArrival - 1);
  const auto q = makeView(quiet, kNeelArrival + 20 * kMin);
  CHECK(q.airborne());
  CHECK_EQ(q.headline, "LANDING");
  CHECK(q.stale);
}

void activeWindow() {
  const Settings s;
  const auto f = neel();
  const auto active = [&](const TrackedFlight& x, Utc now) { return isActive(observe(x, now), now, s); };
  CHECK(!active(f, kNeelDeparture - kHour - 1));
  CHECK(active(f, kNeelDeparture - kHour));
  CHECK(active(f, kNeelArrival + 45 * kMin - 1));
  CHECK(!active(f, kNeelArrival + 45 * kMin));
  auto paused = f;
  paused.paused = true;
  CHECK(!active(paused, timeAt(.5)));
  CHECK(!isActive(TrackedFlight{}, timeAt(.5), s));
  const auto lost = observe(f, timeAt(.5));  // no updates ever again
  CHECK(!isActive(lost, kNeelArrival + 4 * kHour, s));
}

void playlists() {
  Settings s;
  CHECK_EQ(names(buildPlaylist({}, {}, s)), "Overhead");
  CHECK_EQ(names(buildPlaylist(people(1), {}, s)), "Flight1 Map1 Aircraft1 Deck1");
  CHECK_EQ(names(buildPlaylist(people(1, .7), {}, s)), "Flight1 Map1 Aircraft1 Deck1 Pickup1");
  CHECK_EQ(names(buildPlaylist(people(2), {}, s)), "Everyone Flight1 Map1 Flight2 Aircraft2");
  CHECK_EQ(names(buildPlaylist(people(3), {}, s, 1)), "Everyone Flight1 Aircraft1 Flight2 Deck2 Flight3 Deck3");
  CHECK_EQ(names(buildPlaylist(people(4), {}, s)), "Everyone Everyone Flight1 Map1 Flight2 Aircraft2 Flight3 Aircraft3 Flight4 Map4");
  CHECK_EQ(buildPlaylist(people(1, .95), {}, s)[0].seconds, s.slideSeconds * s.landingSoonFactor);
  CHECK_EQ(names(buildPlaylist(people(3), {people(1)[0]}, s)), "Alert1");

  // Two people: the pickup joins only for the one being picked up, and the flight
  // deck waits for takeoff.
  CHECK_EQ(names(buildPlaylist(people(2, .7), {}, s, 2)), "Everyone Flight1 Deck1 Pickup1 Flight2 Aircraft2");
  CHECK_EQ(names(buildPlaylist(people(1, 0), {}, s)), "Flight1 Map1 Aircraft1");

  auto noDrive = people(1, .7);
  noDrive[0].pickup = false;
  CHECK_EQ(names(buildPlaylist(noDrive, {}, s)), "Flight1 Map1 Aircraft1 Deck1");
  s.disabledScreens = ~0u;
  CHECK_EQ(names(buildPlaylist({}, {}, s)), "");
  CHECK_EQ(names(buildPlaylist(people(1), {}, s)), "Flight1");
}

void cancellation() {
  auto f = neel();
  f.cancelled = true;
  CHECK(needsAlert(f));
  CHECK(!isActive(f, timeAt(.5), Settings{}));
  CHECK(makeView(f, timeAt(.5)).phase == Phase::Cancelled);
  f.dismissed = true;
  CHECK(!needsAlert(f));

  auto d = observe(neel(), timeAt(.5));
  d.diverted = d.dismissed = true;
  d.divertedTo = "PHL";
  CHECK(isActive(d, timeAt(.5), Settings{}));  // still flying, so keep following it
  CHECK_EQ(makeView(d, timeAt(.5)).dest, "PHL");
}

void rotation() {
  Settings s;
  s.slideSeconds = 5;
  Rotator r;
  const auto three = buildPlaylist(people(2), {}, s);
  r.update(three, 0);
  CHECK_EQ(r.index(), size_t{0});
  for (int i = 0; i < 51; i++) r.update(three, .1);
  CHECK_EQ(r.index(), size_t{1});

  // Someone new joining must not interrupt the slide on screen.
  const double before = r.elapsed();
  r.update(buildPlaylist(people(3), {}, s), .1);
  CHECK(r.current()->flightId == 1 && r.elapsed() > before);
  r.next();
  r.update(three, .1);
  CHECK(r.current()->screen == Screen::Map);
  r.next();
  r.update(three, .1);
  CHECK_EQ(r.current()->flightId, 2);
  // Removing the flight on screen moves on right away.
  r.update(buildPlaylist(people(1), {}, s), .1);
  CHECK(r.current() && r.current()->flightId == 1);
  r.update({}, .1);
  CHECK(!r.current());
  r.update(three, .1);
  CHECK_EQ(r.index(), size_t{0});
}

// With 5 s slides and 2.5 s details. On one shared clock, two people would
// each repeat the same two of their three details forever.
void everyDetailComesUp() {
  Rotator r;
  Settings s;
  s.slideSeconds = 5;
  const auto list = buildPlaylist(people(2), {}, s);
  std::set<int> seen;
  for (int i = 0; i < 1800; i++) {
    r.update(list, 1 / 30.0);
    if (r.current()->flightId == 1) seen.insert(static_cast<int>(r.screenTime() / 2.5) % 3);
  }
  CHECK_EQ(seen.size(), size_t{3});
}

// Left alone, two people see every kind of screen.
void extrasTakeTurns() {
  Rotator r;
  const Settings s;
  std::set<Screen> seen;
  for (int i = 0; i < 18 * s.slideSeconds * 10; i++) {
    r.update(buildPlaylist(people(2), {}, s, r.cycle()), .1);
    seen.insert(r.current()->screen);
  }
  CHECK_EQ(seen.size(), size_t{5});
}

// One plane at a time, for as long as the setting says, whatever comes and goes.
void planesTakeTurns() {
  DisplayInput in;
  in.settings.planeSeconds = 10;
  for (const char* n : {"A", "B", "C"}) in.overhead.push_back({n, "", "", "", 1000, 1, 0});
  Display d;
  // The screen has no name to ask for, so compare with each plane drawn alone.
  const auto shown = [&](double seconds) {
    Canvas c;
    for (double t = 0; t < seconds - .05; t += .1) c.clear(), d.frame(in, 0, .1, c);
    std::string found = "?";
    for (size_t i = 0; i < in.overhead.size(); i++) {
      bool same = true;
      Canvas k;
      drawOverhead(k, in.overhead, i, 10, 0);
      for (int y = 0; y < 12; y++) for (int x = 36; x < 60; x++) for (int b = 0; b < 3; b++) same &= k.data()[(y * 128 + x) * 3 + b] == c.data()[(y * 128 + x) * 3 + b];
      if (same) found = in.overhead[i].name;
    }
    return found;
  };
  CHECK_EQ(shown(5), "A");
  in.overhead.insert(in.overhead.begin(), {"Z", "", "", "", 1000, 1, 0});
  CHECK_EQ(shown(4), "A");  // a newcomer does not interrupt
  CHECK_EQ(shown(4), "B");
  in.overhead.erase(in.overhead.begin() + 2);  // B leaves, so C is next
  CHECK_EQ(shown(1), "C");
  CHECK_EQ(shown(12), "Z");
}

void maps() {
  const auto m = makeRouteMap("PHX", "EWR");
  CHECK(m != nullptr);
  CHECK_EQ(m->spans.front().name, "ARIZONA");
  CHECK_EQ(m->spans[m->spanAt(.4)].name, "KANSAS");
  CHECK_EQ(m->spans.back().name, "NEW JERSEY");
  CHECK(m->path.front().x < m->path.back().x);
  const auto west = makeRouteMap("EWR", "SFO");
  CHECK(west && west->path.front().x > west->path.back().x);
  const auto sea = makeRouteMap("SYD", "LAX");  // crosses the date line and the equator
  CHECK(sea && !sea->spans[sea->spanAt(.5)].land);
  CHECK(!makeRouteMap("EWR", "EWR"));
  CHECK(!makeRouteMap("EWR", "???"));
  for (const char* const from : {"EWR", "LHR", "SYD", "SVO", "NAN", "ANC", "LYR", "USH", "GRU"})
    for (const char* const to : {"PER", "SIN", "SCL", "AKL", "HNL", "KEF", "JNB"}) {
      const auto r = makeRouteMap(from, to);
      CHECK(r && r->path.size() > 1 && !r->spans.empty());
      for (const auto& p : r->path) CHECK(p.x >= 3 && p.x <= 124 && p.y >= 2 && p.y <= 29);
      for (const auto& s : r->spans) CHECK(s.name.size() <= 12);
    }
}

// Every minute from long before to long after, with every crowd size.
void wholeDay() {
  for (int crowd = 0; crowd <= 3; crowd++) {
    auto all = stories(.4);
    all.resize(crowd);
    Display d;
    DisplayInput in;
    in.overhead = planes();
    Canvas c;
    for (Utc now = kNeelDeparture - 10 * kHour; now < kNeelArrival + 12 * kHour; now += kMin) {
      in.flights.clear();
      for (const auto& f : all) in.flights.push_back(observe(f, now));
      d.frame(in, now, 1, c);
      CHECK(std::any_of(c.data(), c.data() + Canvas::kBytes, [](uint8_t b) { return b; }));
    }
  }
  Display d;
  Canvas c;
  d.frame({}, kNeelArrival, .1, c);  // no flights and no planes
}
}  // namespace

int main() {
  phases();
  activeWindow();
  playlists();
  cancellation();
  rotation();
  everyDetailComesUp();
  extrasTakeTurns();
  planesTakeTurns();
  maps();
  wholeDay();
  CHECK_EQ(withCommas(37000), "37,000");
  CHECK_EQ(withCommas(-1250), "-1,250");
  CHECK_EQ(withCommas(999), "999");
  std::cout << "core: " << (failures ? "FAILED" : "all passed") << "\n";
  return failures != 0;
}
