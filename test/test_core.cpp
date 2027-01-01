#include <algorithm>
#include <cmath>
#include <functional>
#include <set>

#include "check.h"
#include "display.h"
#include "fixtures/people.h"
#include "form.h"
#include "knob_link.h"
#include "motion.h"
#include "power.h"
#include "route_maps.h"
#include "screens.h"
#include "text.h"

using namespace fixtures;

namespace {
constexpr Utc kMin = 60, kHour = 3600;
TrackedFlight leah() { return stories(.4)[0]; }
FlightView at(const TrackedFlight& f, Utc now) { return makeView(observe(f, now), now); }

std::string names(const std::vector<Slide>& list) {
  std::string s;
  for (const auto& x : list) s += (s.empty() ? "" : " ") + std::string(infoFor(x.screen).id) + (x.flightId ? std::to_string(x.flightId) : "");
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
  const auto f = leah();
  CHECK_EQ(at(f, kLeahDeparture - 130 * kMin).headline, "IN 2H 10M");
  CHECK(at(f, kLeahDeparture - 130 * kMin).phase == Phase::Scheduled);
  CHECK(at(f, kLeahDeparture - 40 * kMin).phase == Phase::Boarding);
  CHECK(at(f, timeAt(.05)).phase == Phase::Climb);
  CHECK(at(f, timeAt(.5)).phase == Phase::Cruise);
  CHECK(at(f, timeAt(.9)).phase == Phase::Descent);
  CHECK(at(f, kLeahArrival).phase == Phase::Landed);

  auto late = f;
  late.schedArr = late.estArr - 95 * kMin;
  const auto v = at(late, kLeahDeparture - 2 * kHour);
  CHECK(v.phase == Phase::Delayed);
  CHECK(v.late);
  CHECK(std::count(v.details.begin(), v.details.end(), "1H35 LATE") == 1);

  // Expected landing has passed with no report: hold at the airport, never "landed".
  auto quiet = observe(f, kLeahArrival - 1);
  const auto q = makeView(quiet, kLeahArrival + 20 * kMin);
  CHECK(q.airborne());
  CHECK_EQ(q.headline, "LANDING");
  CHECK(q.stale);
}

void activeWindow() {
  const Settings s;
  const auto f = leah();
  const auto active = [&](const TrackedFlight& x, Utc now) { return isActive(observe(x, now), now, s); };
  CHECK(!active(f, kLeahDeparture - kHour - 1));
  CHECK(active(f, kLeahDeparture - kHour));
  CHECK(active(f, kLeahArrival + 45 * kMin - 1));
  CHECK(!active(f, kLeahArrival + 45 * kMin));
  auto paused = f;
  paused.paused = true;
  CHECK(!active(paused, timeAt(.5)));
  CHECK(!isActive(TrackedFlight{}, timeAt(.5), s));
  const auto lost = observe(f, timeAt(.5));  // no updates ever again
  CHECK(!isActive(lost, kLeahArrival + 4 * kHour, s));
}

void playlists() {
  Settings s;
  CHECK_EQ(names(buildPlaylist({}, {}, s)), "overhead");
  CHECK_EQ(names(buildPlaylist(people(1), {}, s)), "flight1 map1 aircraft1 deck1 cockpit1");
  CHECK_EQ(names(buildPlaylist(people(1, .7), {}, s)), "flight1 map1 aircraft1 deck1 cockpit1 pickup1");
  CHECK_EQ(names(buildPlaylist(people(2), {}, s)), "everyone flight1 map1 flight2 aircraft2");
  CHECK_EQ(names(buildPlaylist(people(3), {}, s, 1)), "everyone flight1 aircraft1 flight2 deck2 flight3 deck3");
  CHECK_EQ(names(buildPlaylist(people(4), {}, s)), "everyone everyone flight1 map1 flight2 aircraft2 flight3 aircraft3 flight4 map4");
  CHECK_EQ(buildPlaylist(people(1, .95), {}, s)[0].seconds, s.slideSeconds * s.landingSoonFactor);
  CHECK_EQ(names(buildPlaylist(people(3), {people(1)[0]}, s)), "alert1");

  // Two people: the pickup joins only for the one being picked up, and the flight
  // deck waits for takeoff.
  CHECK_EQ(names(buildPlaylist(people(2, .7), {}, s, 2)), "everyone flight1 deck1 pickup1 flight2 cockpit2");
  CHECK_EQ(names(buildPlaylist(people(1, 0), {}, s)), "flight1 map1 aircraft1");

  auto noDrive = people(1, .7);
  noDrive[0].pickup = false;
  CHECK_EQ(names(buildPlaylist(noDrive, {}, s)), "flight1 map1 aircraft1 deck1 cockpit1");
  s.disabledScreens = ~0u;
  CHECK_EQ(names(buildPlaylist({}, {}, s)), "");
  CHECK_EQ(names(buildPlaylist(people(1), {}, s)), "flight1");
}

void cancellation() {
  auto f = leah();
  f.cancelled = true;
  CHECK(needsAlert(f));
  CHECK(!isActive(f, timeAt(.5), Settings{}));
  CHECK(makeView(f, timeAt(.5)).phase == Phase::Cancelled);
  f.dismissed = true;
  CHECK(!needsAlert(f));

  auto d = observe(leah(), timeAt(.5));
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
  CHECK_EQ(seen.size(), size_t{6});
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
    for (double t = 0; t < seconds - .05; t += .1) c.clear(), d.update(in, 0), d.frame(in, .1, c);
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
    for (Utc now = kLeahDeparture - 10 * kHour; now < kLeahArrival + 12 * kHour; now += kMin) {
      in.flights.clear();
      for (const auto& f : all) in.flights.push_back(observe(f, now));
      d.update(in, now), d.frame(in, 1, c);
      CHECK(std::any_of(c.data(), c.data() + Canvas::kBytes, [](uint8_t b) { return b; }));
    }
  }
  Display d;
  Canvas c;
  d.update({}, kLeahArrival), d.frame({}, .1, c);  // no flights and no planes
}

// The wire from the small board by the knob.
void knobLink() {
  const auto send = [](KnobReceiver& r, const KnobState& s) {
    const bool early = r.feed(s.packed());
    return r.feed(static_cast<uint8_t>(~s.packed())) && !early;
  };
  KnobReceiver r;
  CHECK(send(r, {9, false, false}) && r.steps == 0);  // it was turned before we listened
  CHECK(send(r, {10, true, false}) && r.steps == 1 && r.state.knob && !r.state.button);
  CHECK(send(r, {7, false, true}) && r.steps == -3 && !r.state.knob && r.state.button);
  send(r, {15, false, false});
  CHECK(send(r, {2, false, false}) && r.steps == 3);  // round the corner, with two messages lost
  for (int junk = 0; junk < 256; junk++) {  // after anything at all, the message after next counts
    r.feed(static_cast<uint8_t>(junk));
    send(r, {5, false, false});
    CHECK(send(r, {5, false, false}) && r.state.turned == 5);
  }
  KnobReceiver quiet;  // a wire that is loose, either way
  for (int i = 0; i < 1000; i++) CHECK(!quiet.feed(0) && !quiet.feed(0));
  for (int i = 0; i < 1000; i++) CHECK(!quiet.feed(255));
  r.state.button = true;
  r.lost();
  CHECK(!r.state.button);
  CHECK(send(r, {12, false, false}) && r.steps == 0);

  // The contacts, each bouncing a few times on the way.
  const auto turn = [](KnobSteps& s, int clicks, bool half) {
    static const bool a[] = {false, true, true, false}, b[] = {false, false, true, true};
    int total = 0, at = 0;
    for (int i = 0; i < std::abs(clicks) * (half ? 2 : 4); i++) {
      const int next = (at + (clicks > 0 ? 1 : 3)) & 3;
      for (int bounce = 0; bounce < 5; bounce++) total += s.read(a[next], b[next]), total += s.read(a[at], b[at]);
      total += s.read(a[next], b[next]);
      at = next;
    }
    return total;
  };
  KnobSteps whole, half(true);
  CHECK_EQ(turn(whole, 7, false), 7);
  CHECK_EQ(turn(whole, -7, false), -7);
  CHECK_EQ(turn(half, 8, true), 8);
  CHECK_EQ(turn(half, -8, true), -8);
  KnobSteps nudged;  // and let go
  CHECK_EQ(nudged.read(true, false) + nudged.read(false, false), 0);

  PushSwitch p;
  CHECK(!p.read(false, 100) && p.read(true, 101));
  CHECK(p.read(false, 102) && p.read(true, 104));  // still bouncing
  CHECK(!p.read(false, 300));
}

void powerLimit() {
  PowerLimit p;
  Canvas white, text;
  white.rect(0, 0, 128, 32, 0xffffff);
  text.text(kLarge, "12:00P", 0, 6, 0xffffff);
  CHECK(std::abs(PowerLimit::ampsFor(white) - PowerLimit::kAllWhiteAmps) < .001);
  CHECK_EQ(p.step(text, 1, .03), 1.0);  // what it normally shows is nowhere near
  const double safe = p.step(white, 1, .03);
  CHECK(safe * PowerLimit::ampsFor(white) <= PowerLimit::kLedAmps + .001 && safe > .4);
  CHECK_EQ(p.step(white, .1, .03), .1);
  const double next = p.step(text, 1, .03);
  CHECK(next > safe && next < safe + .02);  // back slowly
  for (int i = 0; i < 60; i++) p.step(text, 1, .03);
  CHECK_EQ(p.step(text, 1, .03), 1.0);
  CHECK_EQ(p.step(Canvas(), 1, .03), 1.0);
}

void forms() {
  std::map<std::string, std::string> f;
  readForm("a=1&b=x+y%21&c=&=&d&e=%4&f=a=b&", f);
  CHECK(f["a"] == "1" && f["b"] == "x y!" && f.count("c") && f["c"].empty() && !f.count("d") && f["e"] == "%4" && f["f"] == "a=b");
  readForm("", f);
}
}  // namespace

// Made-up movements, five hundred measurements a second, lying at an angle.
void feeling() {
  struct Case {
    Motion motion;
    unsigned seed = 7;
    int knocks = 0, shakes = 0;
    void feel(double seconds, const std::function<double(double)>& push) {
      for (double t = 0; t < seconds; t += .004) {
        const float p = static_cast<float>(push(t)), hum = (static_cast<float>((seed = seed * 1103515245 + 12345) >> 16 & 255) / 255 - .5f) * .01f;
        const Motion::Felt f = motion.feel(.17f + p * .3f + hum, p * .2f, .985f + p, .004f);
        knocks += f == Motion::Felt::Knock, shakes += f == Motion::Felt::Shake;
      }
    }
  } c;
  const auto still = [](double) { return 0.0; };
  const auto knock = [](double t) { return .6 * std::exp(-t / .015) * std::sin(t * 2 * M_PI * 90); };
  c.feel(5, still);
  CHECK_EQ(c.knocks + c.shakes, 0);
  c.feel(1, knock), c.feel(1, knock);
  CHECK_EQ(c.knocks, 2);
  c.feel(.12, knock), c.feel(1, knock);  // knock-knock
  CHECK_EQ(c.knocks, 3);
  CHECK_EQ(c.shakes, 0);
  c.feel(1.5, [](double t) { return 1.2 * std::sin(t * 2 * M_PI * 4); });
  c.feel(1, still);
  CHECK_EQ(c.shakes, 1);
  CHECK_EQ(c.knocks, 3);
  c.feel(2, [](double t) { return .25 * std::sin(t * 2 * M_PI * .8); });  // somebody carries it
  c.feel(2, still);
  c.feel(.5, [](double t) { return 1.2 * std::sin(t * 2 * M_PI * 1.0) * (t < .25); });  // put down hard
  c.feel(2, still);
  CHECK_EQ(c.shakes, 1);
  CHECK_EQ(c.knocks, 3);
  c.feel(1, [](double t) { return 1.5 * std::sin(t * 2 * M_PI * 5); });
  CHECK_EQ(c.shakes, 2);
  CHECK_EQ(plain("This plane\u2019s day"), "This plane's day");
}

int main() {
  feeling();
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
  knobLink();
  powerLimit();
  forms();
  CHECK_EQ(withCommas(37000), "37,000");
  CHECK_EQ(withCommas(-1250), "-1,250");
  CHECK_EQ(withCommas(999), "999");
  std::cout << "core: " << (failures ? "FAILED" : "all passed") << "\n";
  return failures != 0;
}
