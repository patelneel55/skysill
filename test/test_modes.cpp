// The knob, the button, the menu and everything it opens. Also compares their
// drawings with frames from the design in docs/knob.
// Usage: test_modes <golden folder> <folder for mismatches>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>
#include <sstream>

#include "../desktop/sample_source.h"
#include "app.h"
#include "check.h"
#include "dates.h"
#include "geo.h"
#include "picture.h"
#include "art.h"
#include "clocks/alarm.h"
#include "clocks/countdown.h"
#include "clocks/timer.h"
#include "clocks/world_clock.h"
#include "flights/fame.h"
#include "flights/follow.h"
#include "games/landing.h"
#include "games/reaction.h"
#include "games/routes.h"
#include "games/tails.h"
#include "games/tower.h"
#include "play/music.h"
#include "play/pet.h"
#include "play/sketch.h"
#include "registry.h"
#include "route_maps.h"
#include "scenes/fireworks.h"
#include "scenes/scenes.h"
#include "scenes/window_seat.h"
#include "screens.h"
#include "sky/constellations.h"
#include "sky/moon.h"
#include "sky/planets.h"
#include "sky/station.h"
#include "timezone.h"
#include "web_data.h"

namespace {
std::string said(const std::vector<Input>& in) {
  static const char* const names[] = {"down", "turn", "heldturn", "click", "longhold", "press", "buttonhold", "knock", "shake"};
  std::string s;
  for (const auto& i : in) {
    s += (s.empty() ? "" : " ") + std::string(names[static_cast<int>(i.gesture)]);
    if (i.by) s += i.by > 0 ? "+" : "-";
  }
  return s;
}
std::string wait(Controls& c, double seconds) {
  std::vector<Input> all;
  for (double t = 0; t < seconds - 1e-9; t += .01) for (const auto& i : c.update(.01)) all.push_back(i);
  return said(all);
}

void gestures() {
  Controls c;
  c.turn(2), c.turn(-1);
  CHECK_EQ(said(c.update(.01)), "turn+ turn+ turn-");
  c.knob(true), c.knob(false);  // both between two frames
  CHECK_EQ(said(c.update(.01)), "down click");
  c.knob(true);
  CHECK_EQ(wait(c, .6), "down");
  CHECK(c.holding() > .2 && c.holding() < .6);
  c.knob(false);  // gave up on holding, so nothing happens
  CHECK_EQ(said(c.update(.01)), "");
  CHECK_EQ(c.holding(), 0.0);
  c.knob(true);
  CHECK_EQ(wait(c, 2), "down longhold");
  c.knob(false);
  CHECK_EQ(said(c.update(.01)), "");
  c.knob(true), c.turn(1), c.turn(1);
  CHECK_EQ(wait(c, 2), "down heldturn+ heldturn+");  // turning cancels the hold
  c.knob(false);
  CHECK_EQ(said(c.update(.01)), "");
  c.knob(true, .01);  // 20 ms before the next frame
  CHECK(std::abs(c.update(.03).at(0).ago - .02) < 1e-9);
  c.knob(false), c.knob(true);
  CHECK_EQ(c.update(.03).back().ago, 0.0);
  c.knob(false), c.update(.01);
  c.button(true), c.button(true), c.button(false);
  CHECK_EQ(said(c.update(.01)), "press");
  c.button(true);
  CHECK_EQ(wait(c, 1), "buttonhold");
  c.button(false);
  CHECK_EQ(said(c.update(.01)), "");
  c.knock();
  CHECK_EQ(said(c.update(.01)), "");  // that was the button, shaking the case
  wait(c, 1);
  c.knock(), c.shake();
  CHECK_EQ(said(c.update(.01)), "knock shake");
  c.knob(true), c.update(1), c.knock();
  CHECK_EQ(said(c.update(.01)), "");
}

void timeZones() {
  const auto hours = [](const char* zone, const char* when) { return utcOffset(zoneRule(zone), readTime(when)) / 3600.0; };
  CHECK_EQ(hours("America/New_York", "2026-12-31T12:00:00Z"), -5.0);
  CHECK_EQ(hours("America/New_York", "2026-03-08T06:59:59Z"), -5.0);
  CHECK_EQ(hours("America/New_York", "2026-03-08T07:00:00Z"), -4.0);
  CHECK_EQ(hours("America/New_York", "2026-11-01T05:59:59Z"), -4.0);
  CHECK_EQ(hours("America/New_York", "2026-11-01T06:00:00Z"), -5.0);
  CHECK_EQ(hours("America/Phoenix", "2026-07-01T00:00:00Z"), -7.0);
  CHECK_EQ(hours("Europe/London", "2026-07-01T00:00:00Z"), 1.0);
  CHECK_EQ(hours("Europe/Dublin", "2026-07-01T00:00:00Z"), 1.0);
  CHECK_EQ(hours("Europe/Dublin", "2026-12-31T00:00:00Z"), 0.0);
  CHECK_EQ(hours("Asia/Kolkata", "2026-12-31T00:00:00Z"), 5.5);
  CHECK_EQ(hours("Australia/Sydney", "2026-12-31T23:59:59Z"), 11.0);  // summer across New Year
  CHECK_EQ(hours("Australia/Sydney", "2027-01-01T00:00:00Z"), 11.0);
  CHECK_EQ(hours("Australia/Sydney", "2026-07-01T00:00:00Z"), 10.0);
  CHECK(zoneRule("Mars/Base") == nullptr);
  CHECK_EQ(utcOffset("", 0), 0);
  CHECK_EQ(zoneNear(40.744, -74.032), "America/New_York");
  CHECK_EQ(zoneNear(32.94, -97.13), "America/Chicago");
  CHECK_EQ(clockText(0), "12:00A");
  CHECK_EQ(clockText(12 * 60 + 5), "12:05P");
  CHECK_EQ(clockText(-1), "11:59P");
}

struct Nobody : ModeHost {
  Tracked tracked(const OverheadPlane&) const override { return Tracked::No; }
  bool follow(const OverheadPlane&) override { return true; }
  void stopFollowing(const OverheadPlane&) override {}
};
constexpr int64_t kSaturday = 86400 * 20813;  // 26 December 2026, as a local time

// Any one mode by itself, or all of them behind the menu.
struct Bench {
  Random random;
  Nobody nobody;
  std::vector<OverheadPlane> planes = fixtures::planes();
  std::vector<ClockCity> cities = {{"HOME", "", 600}, {"BOSTON", "MAYA", 600}, {"TOKYO", "", 0}};
  Forecast forecast;
  Orbit station;
  const Sound* sound = nullptr;
  double clock = kSaturday + 13 * 3600 + 900;
  MemoryStorage kept;
  Keeper keeper{&kept};
  Modes modes{keeper};

  ModeContext in() {
    const auto now = static_cast<int64_t>(clock);
    return {random, nobody, now, now, 0, planes, true, 10, cities, {}, forecast, {40.71, -74.01, true}, station.known() ? &station : nullptr, sound};
  }
  template <class T> T& as(const char* id) { return static_cast<T&>(*modes.find(id)); }
  bool is(const std::string& id) { return id == modes.id(); }
  void open(const char* id, int option = 0) { modes.open(id, in(), option); }
  void turn(int by) { for (int i = 0; i < std::abs(by); i++) modes.turn(by < 0 ? -1 : 1, in()); }
  void click() { modes.click(in()); }
  void push() { modes.down(0, in()); }
  void press() { modes.press(in()); }
  void hold() { modes.hold(in()); }
  void run(double seconds, double step = 1 / 30.0) { for (double t = 0; t < seconds - 1e-9; t += step) clock += step, modes.step(step, in()), keeper.due(step) ? modes.save() : void(); }
  Canvas look() { Canvas c; modes.draw(c, in()); return c; }
};
bool same(const Canvas& a, const Canvas& b) { return std::equal(a.data(), a.data() + Canvas::kBytes, b.data()); }

void menu() {
  Bench b;
  // Every item can be reached with the knob, opens what it says, and survives
  // being turned, clicked, held and left alone.
  std::set<std::string> names;
  for (size_t f = 0; f < menuFolders().size(); f++)
    for (size_t i = 0; i < menuFolders()[f].items.size(); i++) {
      b.modes.home();
      b.press();
      CHECK(b.modes.menuOpen());
      CHECK_EQ(b.modes.menu().folder, 0);
      b.turn(static_cast<int>(f));
      b.click();
      b.turn(-9), b.turn(static_cast<int>(i));
      b.click();
      CHECK(!b.modes.menuOpen());
      const std::string name = menuFolders()[f].items[i].name;
      CHECK_EQ(std::string(b.modes.name()), name);
      CHECK(names.insert(name).second);
      CHECK(Canvas::textWidth(kMedium, name) <= 84);
      const Canvas first = b.look();
      if (f || i) CHECK(!same(first, Canvas()));
      b.run(.5), b.turn(1), b.push(), b.click(), b.run(3), b.turn(-1), b.hold(), b.run(.5), b.look();
    }
  // The last one is in Scenes, so the menu opens there. The button goes back.
  b.open("scenes", kRunwayAtDusk);
  b.press();
  CHECK_EQ(b.modes.menu().folder, 3);
  b.turn(9);
  CHECK_EQ(b.modes.menu().folder, static_cast<int>(menuFolders().size()) - 1);  // stops at the end
  b.turn(-2);
  b.click();
  CHECK_EQ(b.modes.menu().item, 2);
  b.press();
  CHECK(b.modes.menuOpen() && !b.modes.menu().inside);
  b.press();
  CHECK(!b.modes.menuOpen() && b.is("scenes"));
  b.turn(1);
  CHECK_EQ(std::string(b.modes.name()), "AURORA");
  const Canvas plain = b.look();
  b.click();
  CHECK(!same(plain, b.look()));  // with the time
}

void timer() {
  Bench b;
  const TimerState& s = b.as<TimerMode>("timer").state();
  b.open("timer");
  b.turn(-9);
  CHECK_EQ(s.minutes, 5);
  b.turn(30);
  CHECK_EQ(s.minutes, 95);
  b.turn(-18);
  b.click();
  b.run(60);
  CHECK(std::abs(s.left - 240) < .1);
  b.turn(3);  // not while it runs
  CHECK_EQ(s.minutes, 5);
  b.click();
  b.run(60);  // paused
  CHECK(std::abs(s.left - 240) < .1);
  b.click();
  b.open("world");  // it runs on behind other modes
  b.run(239);
  CHECK(b.is("world"));
  b.run(2);
  CHECK(b.is("timer") && s.done >= 0);
  b.click();
  CHECK(b.is("timer") && !s.running && s.done < 0 && s.left == 300);
  // Left alone, it goes back to the flights after a minute.
  b.click();
  b.run(302);
  CHECK(b.is("timer"));
  b.run(60);
  CHECK(b.is("live"));
  // The button answers it too, and opens the menu.
  b.open("timer"), b.click(), b.run(301);
  b.press();
  CHECK(b.modes.menuOpen() && s.done < 0);
}

void landing() {
  // Someone who follows the dotted path lands well, and someone who does nothing misses.
  for (const float step : {1 / 30.f, 1 / 60.f, 1 / 10.f}) {
    Landing good, idle;
    good.stage = idle.stage = Landing::Stage::Flying;
    for (float t = 0; t < 20; t += step) {
      good.wantY = Landing::path(good.x + 3);
      good.step(step), idle.step(step);
    }
    CHECK(good.stage == Landing::Stage::Over && good.score > 80);
    CHECK(idle.stage == Landing::Stage::Over && !idle.score);
  }
  Bench dive;
  dive.open("landing");
  dive.click();
  dive.turn(-20);
  dive.run(3);
  CHECK(dive.as<LandingMode>("landing").game().stage == Landing::Stage::Over);
  dive.look();
  dive.click();  // and flies again
  CHECK(dive.as<LandingMode>("landing").game().stage == Landing::Stage::Flying);
}

// Every question has its answer once, and three different choices.
template <class M, class State>
std::set<int> quiz(Bench& b, const char* id, const State& s, int count) {
  std::set<int> asked;
  for (int i = 0; i < count; i++) {
    b.open(id);
    b.run(.1);
    asked.insert(s.question);
    CHECK_EQ((std::set<typename std::decay<decltype(s.options[0])>::type>(s.options, s.options + 3).size()), size_t{3});
    int right = 0;
    for (int k = 0; k < 3; k++) right += s.right(), b.turn(1);
    CHECK_EQ(right, 1);
  }
  const auto answer = [&](bool right) {
    while (s.right() != right) b.turn(1);
    b.click();
    b.turn(1);
    CHECK_EQ(s.right(), right);  // it is too late to change
    b.look();
    b.run(3);
    CHECK(s.answered < 0);
  };
  const int before = s.streak;
  answer(true), answer(true);
  CHECK_EQ(s.streak, before + 2);
  answer(false);
  CHECK_EQ(s.streak, 0);
  return asked;
}

void quizzes() {
  Bench b;
  CHECK_EQ(static_cast<int>(quiz<TailsMode>(b, "tails", b.as<TailsMode>("tails").state(), 200).size()), kAirlineCount);
  // None comes back before all have been asked.
  CHECK_EQ(static_cast<int>(quiz<RoutesMode>(b, "routes", b.as<RoutesMode>("routes").state(), kRouteCount).size()), kRouteCount);

  const auto ends = [](const std::string& pair, Airport& from, Airport& to) { return pair.size() == 7 && findAirport(pair.substr(0, 3), from) && findAirport(pair.substr(4), to); };
  for (int i = 0; i < kRouteCount; i++) {
    const RouteQuestion& r = kRoutes[i];
    RoutesState s;
    s.ask(i, i % 3);
    CHECK(s.map != nullptr);
    if (!s.map) continue;
    for (const auto& p : s.map->path) CHECK(p.y >= 3.5 && p.y <= 18.5 && p.x >= 7.5 && p.x <= 120.5);
    int width = 2;
    for (const auto& o : s.options) width += Canvas::textWidth(kSmall, o) + 9;
    CHECK(width - 9 <= Canvas::W);
    Airport a, z;
    CHECK(ends(r.answer(), a, z));
    for (const char* w : r.wrong) {  // a wrong answer is nowhere near the line on the map
      Airport c, d;
      if (!ends(w, c, d)) {
        failures++;
        std::cerr << "no such airports: " << w << "\n";
        continue;
      }
      const double off = std::min(milesBetween(a.lat, a.lon, c.lat, c.lon) + milesBetween(z.lat, z.lon, d.lat, d.lon), milesBetween(a.lat, a.lon, d.lat, d.lon) + milesBetween(z.lat, z.lon, c.lat, c.lon));
      if (off < .12 * milesBetween(a.lat, a.lon, z.lat, z.lon)) failures++, std::cerr << r.answer() << " looks too much like " << w << "\n";
    }
  }
}

void tower() {
  // Nobody at the knob: somebody runs out of fuel. Everyone at once: two meet.
  for (const float step : {1 / 30.f, 1 / 10.f}) {
    Random random;
    Tower idle, rushed, careful;
    idle.start(random), rushed.start(random), careful.start(random);
    for (float t = 0; t < 45; t += step) idle.step(step, random);
    CHECK_EQ(idle.state().reason, "OUT OF FUEL");
    for (float t = 0; t < 600 && rushed.playing(); t += step) rushed.clear(), rushed.step(step, random);
    CHECK_EQ(rushed.state().reason, "TOO CLOSE!");
    // One at a time, whoever has least fuel, works for a good while.
    for (float t = 0; t < 600 && careful.playing(); t += step) {
      const auto& planes = careful.state().planes;
      const bool free = std::none_of(planes.begin(), planes.end(), [](const TowerPlane& p) { return p.leg != TowerPlane::Leg::Circling && p.x < 98; });
      float least = 2;
      for (const auto& p : planes) if (p.leg == TowerPlane::Leg::Circling) least = std::min(least, p.fuel);
      if (free && least < 2) {
        for (int i = 0; i < 9 && careful.state().choice()->fuel > least; i++) careful.choose(1);
        careful.clear();
      }
      careful.step(step, random);
      CHECK(careful.state().planes.size() <= TowerRules().most);
    }
    CHECK(careful.state().landed >= 12 && !careful.playing());  // but it gets harder, so not for ever
  }
  Bench b;
  const Tower& game = b.as<TowerMode>("tower").game();
  b.open("tower"), b.click();
  for (int i = 0; i < 2000 && game.playing(); i++) b.click(), b.run(.1);
  CHECK(!game.playing());
  b.click();
  CHECK(!game.playing());  // that click was meant for a plane
  b.look();
  b.run(1), b.click();
  CHECK(game.playing() && game.state().landed == 0);
}

void reaction() {
  Bench b;
  const ReactionState& s = b.as<ReactionMode>("reaction").game().state();
  const auto green = [&] { for (int i = 0; i < 400 && s.stage != ReactionState::Stage::Go; i++) b.run(.02, .02); };
  b.open("reaction");
  b.turn(9), b.turn(-2);
  CHECK_EQ(s.count, 2);
  b.push(), b.click();  // the click that follows a push means nothing here
  CHECK(s.stage == ReactionState::Stage::Wait);
  b.push();
  CHECK_EQ(s.ms[0], ReactionState::kTooSoon);
  b.push();  // a slip
  CHECK(s.stage == ReactionState::Stage::Result);
  b.run(.5), b.push();
  CHECK_EQ(s.player, 1);
  green();
  b.run(.24, .02);
  b.modes.down(.011, b.in());  // pushed 11 ms before this frame
  CHECK_EQ(s.ms[1], 229);
  b.look();
  b.run(.5), b.push();
  CHECK(s.stage == ReactionState::Stage::Ranking);
  CHECK_EQ(s.ranking()[0], 1);
  // It turned green in this frame, and the push was just before.
  b.run(.5), b.push(), green();
  b.modes.down(.015, b.in());
  CHECK_EQ(s.ms[0], ReactionState::kTooSoon);
}

void countdown() {
  Bench b;
  auto& mode = b.as<CountdownMode>("countdown");
  const int64_t today = kSaturday / 86400;
  CHECK_EQ(dateText(today), "DEC 26");
  CHECK_EQ(std::string(weekdayText(today)), "SAT");
  CHECK_EQ(mode.list(today).size(), size_t{1});
  CHECK_EQ(mode.list(today)[0].day - today, int64_t{6});  // New Year
  CHECK_EQ(mode.list(today + 6)[0].day, today + 6);       // all day on 1 January
  CHECK_EQ(mode.list(today + 7)[0].day, today + 6 + 365);
  b.open("countdown");
  b.click();  // New Year cannot be removed
  CHECK_EQ(mode.list(today).size(), size_t{1});
  b.press();
  CHECK(b.modes.menuOpen());
  b.press();

  b.hold(), b.turn(-20);
  b.press();  // changed their mind
  CHECK(!b.modes.menuOpen() && mode.list(today).size() == 1);
  b.hold(), b.turn(-4), b.look(), b.click(), b.turn(2), b.look(), b.click();  // a visit in 3 days
  CHECK_EQ(mode.list(today).size(), size_t{2});
  CHECK_EQ(mode.list(today)[0].day, today + 3);
  CHECK_EQ(std::string(countdownLabel(mode.list(today)[0].kind)), "VISIT");
  b.hold(), b.turn(999), b.click(), b.turn(-1), b.click();
  CHECK_EQ(mode.list(today).back().day, today + 365);
  CHECK_EQ(std::string(countdownLabel(mode.list(today).back().kind)), "BIG DAY");
  b.run(3);

  // They are still there after a power cut.
  Keeper after{&b.kept};
  Modes again{after};
  CHECK_EQ(static_cast<CountdownMode*>(again.find("countdown"))->list(today).size(), size_t{3});

  // The one just added is up. Keep it, then remove it.
  b.click(), b.look(), b.click();
  CHECK_EQ(mode.list(today).size(), size_t{3});
  b.click(), b.turn(1), b.look(), b.click();
  CHECK_EQ(mode.list(today).size(), size_t{2});
  for (int i = 0; i < 2; i++) b.look(), b.turn(1);
  b.clock += 3 * 86400, b.run(1);  // today
  CHECK_EQ(mode.list(today + 3).size(), size_t{2});
  b.look();
  b.clock += 86400, b.run(1);  // gone
  CHECK_EQ(mode.list(today + 4).size(), size_t{1});
  for (int i = 0; i < 20; i++) b.hold(), b.click(), b.click();
  CHECK_EQ(static_cast<int>(mode.list(today + 4).size()), CountdownMode::kMost + 1);
  b.look();

  CountdownMode bad;
  for (const char* text : {"", "9 9", "99 20900 30\n", "1 20900 0\n", "what is this"}) bad.restore(text);
  CHECK_EQ(bad.list(today).size(), size_t{1});
}

void alarm() {
  Bench b;
  const auto& mode = b.as<AlarmMode>("alarm");
  const auto at = [&](int day, int hour, int minute) { b.clock = kSaturday + day * 86400.0 + hour * 3600 + minute * 60; b.run(1); };
  at(0, 20, 0);
  CHECK(!mode.alarm().on);  // off until someone wants it
  b.open("alarm"), b.turn(-6), b.click(), b.look(), b.run(8);
  CHECK(mode.alarm().on && mode.alarm().minute == 390);
  b.open("scenes", kNightSky);
  at(1, 5, 59);
  CHECK(b.is("scenes") && b.modes.current().light() == 0);
  at(1, 6, 0);
  CHECK(b.is("alarm") && mode.calling() && mode.light() < .01f);
  at(1, 6, 15);
  CHECK(std::abs(mode.light() - .5f) < .01f);
  b.look();
  b.turn(3);  // a sleepy hand
  CHECK_EQ(mode.alarm().minute, 390);
  b.press();  // snooze
  CHECK(!b.modes.menuOpen() && !mode.calling());
  b.look();
  b.press(), b.press();  // the menu works meanwhile, and closes again
  b.open("world");
  at(1, 6, 23);
  CHECK(b.is("world"));
  at(1, 6, 25);
  CHECK(b.is("alarm") && mode.calling());
  at(1, 6, 45);
  CHECK(mode.light() == 1);
  b.look();
  b.press();
  b.run(3);
  // A power cut while it snoozes: it wakes you all the same.
  Keeper after{&b.kept};
  Modes again{after};
  again.step(1, b.in());
  CHECK(again.calling());
  at(1, 6, 55);
  CHECK(mode.calling());
  b.click();
  CHECK(b.is("live"));
  b.run(3);
  at(1, 7, 5);
  CHECK(b.is("live"));
  // After a power cut it knows it has already been answered.
  Keeper later{&b.kept};
  Modes third{later};
  third.step(1, b.in());
  CHECK(!third.calling());
  // Set a little later right after waking: that is for tomorrow.
  b.open("alarm"), b.turn(10), b.run(10);
  CHECK(!mode.calling() && mode.alarm().minute == 440);
  at(1, 7, 19), at(1, 7, 21);
  CHECK(!mode.calling());
  at(2, 7, 0);
  CHECK(mode.calling());
  at(2, 8, 19);
  CHECK(mode.calling());
  at(2, 8, 21);  // an hour past the time, nobody is there
  CHECK(!mode.calling() && b.is("live"));
  at(3, 7, 0);
  CHECK(mode.calling());
  b.click();

  // Just past midnight, and a nap.
  Bench n;
  const auto& nap = n.as<AlarmMode>("alarm");
  n.clock = kSaturday + 23 * 3600.0 + 50 * 60;
  n.open("alarm");
  n.turn(-82);  // 12:10 at night
  CHECK_EQ(nap.alarm().minute, 10);
  n.click();
  n.run(3);
  CHECK(!nap.calling());  // not while it is being set
  n.run(4);
  CHECK(nap.calling() && std::abs(nap.light() - 1 / 3.f) < .02f);
  // A time that has just gone by is for tomorrow.
  Bench p;
  p.clock = kSaturday + 7 * 3600.0 + 120;
  p.open("alarm"), p.click(), p.run(20);
  CHECK(!p.as<AlarmMode>("alarm").calling());
  // Before the clock is known, nothing happens.
  Bench unset;
  unset.as<AlarmMode>("alarm").restore("20 1 -1");
  unset.clock = 60, unset.run(10);
  CHECK(unset.is("live"));
}

void sky() {
  // Against the US Naval Observatory's tables for New York.
  const auto near = [](int a, int b) { return std::abs(a - b) <= 3; };
  const SunTimes winter = sunTimes(40.71, -74.01, daysSince1970(2026, 12, 26), -5 * 3600), summer = sunTimes(40.71, -74.01, daysSince1970(2026, 6, 21), -4 * 3600);
  CHECK(near(winter.rise, 7 * 60 + 19) && near(winter.set(), 16 * 60 + 34));
  CHECK(near(summer.rise, 5 * 60 + 25) && near(summer.set(), 20 * 60 + 31));
  const SunTimes sydney = sunTimes(-33.87, 151.21, daysSince1970(2026, 12, 26), 11 * 3600);
  CHECK(near(sydney.rise, 5 * 60 + 44) && near(sydney.set(), 20 * 60 + 8));
  CHECK_EQ(sunTimes(70, 25, daysSince1970(2026, 12, 21), 3600).length, 0);
  CHECK_EQ(sunTimes(70, 25, daysSince1970(2026, 6, 21), 7200).length, 1440);
  CHECK(winter.up(12 * 60) && !winter.up(0) && !winter.up(18 * 60));

  CHECK(std::abs(windowMinute(static_cast<float>(winter.rise), winter) - 350) < .1f);
  CHECK(std::abs(windowMinute(static_cast<float>(winter.set()), winter) - 1140) < .1f);
  for (const SunTimes& s : {SunTimes{}, SunTimes{0, 1440}, SunTimes{720, 0}, winter})
    for (int m = 0; m < 1440; m += 10) CHECK(windowMinute(static_cast<float>(m), s) >= 0 && windowMinute(static_cast<float>(m), s) < 1440);

  Forecast f;
  CHECK(f.at(123) == Weather::Clear);
  CHECK(readForecast(R"({"latitude":40.7,"hourly_units":{"time":"unixtime"},"hourly":{"time":[3600,7200,10800,14400,18000,21600],"weather_code":[0,3,null,61,75,95]}})", f));
  CHECK(f.at(0) == Weather::Clear && f.at(7200) == Weather::Cloudy && f.at(10800) == Weather::Cloudy);
  CHECK(f.at(14400 + 1700) == Weather::Rain && f.at(14400 + 1900) == Weather::Snow && f.at(999999) == Weather::Storm);
  for (const char* bad : {"", "{}", "[]", R"({"error":true})", R"({"hourly":{"time":[1],"weather_code":[]}})"}) CHECK(!readForecast(bad, f));
  CHECK_EQ(f.hours.size(), size_t{6});  // a bad answer leaves the last one alone

  Bench b;
  b.open("window");
  const Canvas now = b.look();
  b.turn(-99), b.run(3);
  CHECK(!same(now, b.look()));
  b.turn(20), b.run(3), b.look(), b.click(), b.run(3), b.look();
  for (const Weather w : {Weather::Cloudy, Weather::Rain, Weather::Snow, Weather::Storm}) {
    Canvas c;
    drawWindowSeat(c, 700, w, 2);
    CHECK(!same(now, c));
  }
}

void fireworks() {
  Bench b;
  const auto& shells = b.as<FireworksMode>("fireworks").shells();
  b.open("fireworks");
  b.run(1);
  CHECK_EQ(shells.size(), size_t{1});  // by itself
  b.turn(1), b.click();
  CHECK(shells.back().color.r == 255 && shells.back().color.b == 0x4a);  // gold
  for (int i = 0; i < 100; i++) b.click();
  CHECK(shells.size() <= 12);
  b.run(3.9);
  CHECK(shells.empty());
}

/* ---- the sky ---- */

void theSky() {
  Bench b;
  b.open("moon");
  b.run(1);
  const Canvas tonight = b.look();
  b.turn(3), b.run(2);
  CHECK(!same(b.look(), tonight));
  b.turn(-99);
  CHECK_EQ(static_cast<MoonMode&>(b.modes.current()).ahead(), 0);  // not back in time
  b.turn(99);
  CHECK_EQ(static_cast<MoonMode&>(b.modes.current()).ahead(), MoonMode::kFurthest);
  b.click();
  CHECK_EQ(static_cast<MoonMode&>(b.modes.current()).ahead(), 0);

  b.open("constellations");
  b.run(.1);
  const auto& found = b.as<ConstellationsMode>("constellations").found();
  CHECK(found.size() > 3 && found.size() <= kConstellations.size());
  for (size_t i = 1; i < found.size(); i++) CHECK(found[i].viewing.from >= found[i - 1].viewing.from);
  for (const Constellation& k : kConstellations) {
    CHECK(Canvas::textWidth(kSmall, k.name) <= 68);
    for (const auto& [from, to] : k.lines) CHECK(from < static_cast<int>(k.stars.size()) && to < static_cast<int>(k.stars.size()));
  }
  std::set<std::vector<uint8_t>> seen;
  for (size_t i = 0; i < found.size(); i++) {
    b.run(3), b.turn(1);
    const Canvas c = b.look();
    seen.insert({c.data(), c.data() + Canvas::kBytes});
  }
  CHECK_EQ(seen.size(), found.size());
}

void spaceStation() {
  Bench b;
  StationMode& s = b.as<StationMode>("station");
  b.open("station"), b.run(.1);
  const Canvas unknown = b.look();
  b.station.epoch = b.clock - 3000, b.station.turnsPerDay = 15.49539, b.station.oval = .0005, b.station.tilt = 51.63;
  b.station.node = 123.4567, b.station.nearest = 222.3, b.station.along = 137.7;
  b.run(.1);
  CHECK(!same(b.look(), unknown));
  b.run(60, .05);
  CHECK(!s.passes().empty());
  const Pass next = s.passes().at(0);
  CHECK(next.from > b.clock);
  const Canvas waiting = b.look();
  b.click(), b.run(4);
  CHECK(!same(b.look(), waiting));  // played early
  b.run(8);

  b.clock = static_cast<double>(next.from) + 30;  // and now it is really there
  b.run(.1);
  const Canvas first = b.look();
  b.run(20);
  CHECK(!same(b.look(), first));
  b.clock = static_cast<double>(next.to) + 60;
  b.run(60, .05);
  CHECK(!s.passes().empty() && s.passes()[0].from > next.to);

  b.clock += 20 * 86400;  // offline for weeks
  b.run(.1);
  CHECK(s.passes().empty());
  CHECK(!same(b.look(), unknown));
}

/* ---- things to play with ---- */

void pet() {
  Bench b;
  PetMode& p = b.as<PetMode>("pet");
  const auto see = [&] { return p.view(static_cast<Utc>(b.clock)); };
  b.open("pet"), b.run(.1);
  const float fuel = see().level[0];
  b.click(), b.run(1);
  CHECK_EQ(see().doing, 0);
  b.turn(1), b.click();  // one thing at a time
  CHECK_EQ(see().doing, 0);
  b.run(2);
  CHECK(see().doing < 0 && see().level[0] > fuel + .4f);

  // A day later it wants something again, but it is fine.
  b.clock += 86400;
  CHECK(see().level[0] < .5f && see().level[0] > .2f);
  b.clock += 30 * 86400;
  for (const float v : see().level) CHECK(v >= .04f && v < .1f);  // it never gets worse than this

  // Nothing is written while nobody does anything.
  const std::string before = p.saved();
  b.run(5);
  CHECK_EQ(p.saved(), before);

  // Clicking all afternoon does not raise it any faster.
  const auto care = [&] {
    for (int i = 0; i < 3; i++) b.turn(i - see().choice), b.click(), b.run(3, .1);
  };
  for (int i = 0; i < 10; i++) care();
  CHECK_EQ(see().stage, 0);
  int days = 0;
  for (; see().stage < 3 && days < 60; days++) b.clock += 86400, care();
  CHECK(days >= 10 && days <= 20);

  Bench again;
  PetMode& q = again.as<PetMode>("pet");
  q.restore(p.saved());
  again.clock = b.clock;
  CHECK_EQ(q.view(static_cast<Utc>(b.clock)).stage, 3);
  CHECK(std::abs(q.view(static_cast<Utc>(b.clock)).level[1] - see().level[1]) < .01f);
  for (const char* bad : {"", "x", "1 2 3", "-5 99999 4 4 -1 999 9 9"}) {
    q.restore(bad);
    const PetView v = q.view(static_cast<Utc>(b.clock));
    for (const float l : v.level) CHECK(l >= 0 && l <= 1);
    CHECK(v.stage >= 0 && v.stage < kPetStageCount);
  }

  // Naps go on behind other screens, and a knock on the desk ends them.
  b.turn(3 - see().choice), b.click(), b.run(1);
  CHECK(see().napping);
  b.modes.knock(b.in());
  CHECK(!see().napping && see().hop > 0);
  b.click(), b.open("moon");
  b.run(200, .25);
  CHECK(!see().napping && see().level[3] > .95f);
}

void sketching() {
  Bench b;
  SketchMode& s = b.as<SketchMode>("sketch");
  b.open("sketch");
  CHECK(s.saved().empty());
  b.turn(5);
  for (int x = 30; x <= 40; x++) CHECK_EQ(s.sketch().at(x, 16), 1);
  b.click(), b.click(), b.turn(99);  // down, and it stops at the edge
  CHECK_EQ(s.pen().x, 40);
  CHECK_EQ(s.pen().y, 31);
  b.hold(), b.turn(3), b.click();  // green
  CHECK_EQ(s.pen().ink, 3);
  b.click(), b.turn(1);
  CHECK_EQ(s.sketch().at(42, 29), 4);
  b.hold(), b.turn(3), b.click();  // lifted
  CHECK(s.pen().lifted);
  const std::string drawn = s.sketch().text();
  b.turn(3);
  CHECK_EQ(s.sketch().text(), drawn);
  CHECK_EQ(drawn.size(), size_t{2048});

  CHECK(s.saved().empty());  // still at it
  b.run(5);
  CHECK(s.saved().size() > 2048 && s.saved().size() < 4000);
  Bench again;
  SketchMode& t = again.as<SketchMode>("sketch");
  t.restore(s.saved());
  CHECK_EQ(t.sketch().text(), drawn);
  CHECK(t.pen().x == s.pen().x && t.pen().y == s.pen().y && t.pen().lifted);
  for (const char* bad : {"", "-", "1 2", "500 2 0 0 0 -", "1 2 0 9 0 -", "1 2 0 0 0 zzz"}) t.restore(bad);
  CHECK_EQ(t.sketch().text(), drawn);
  Sketch broken;
  CHECK(!broken.read(std::string(2048, 'o')) && broken.empty());  // ink number seven

  b.hold();
  CHECK(!same(b.look(), again.look()));
  b.press();  // only closes the tools
  CHECK(!b.modes.menuOpen());
  b.modes.shake(b.in());
  b.run(.5), b.turn(1), b.run(.6);
  CHECK(s.sketch().empty());
  b.hold(), b.turn(1), b.click(), b.click();  // the pen goes down again, then erase with nothing there
  b.turn(2), b.hold(), b.turn(7), b.click(), b.run(1.1);
  CHECK(s.sketch().empty());
}

void music() {
  Bench b;
  b.open("music");
  CHECK(b.modes.wantsSound());
  b.press();
  CHECK(!b.modes.wantsSound());  // not behind the menu either
  b.press();
  b.run(.5);
  const Canvas song = b.look();
  b.run(.3);
  CHECK(!same(b.look(), song));
  Sound silence;
  b.sound = &silence;
  b.run(6);
  const Canvas quiet = b.look();
  Sound loud = silence;
  loud.level[5] = 1;
  b.sound = &loud;
  b.run(.1);
  CHECK(!same(b.look(), quiet));
  b.turn(2), b.click();
  CHECK_EQ(b.modes.current().saved(), "21");
  CHECK(std::abs(loud.at(5 / 31.f) - 1) < 1e-4 && loud.at(1) == 0 && std::abs(loud.at(5.5f / 31) - .5f) < 1e-4);
}

void fame() {
  for (const Legend& l : kLegends) {
    for (const char* fact : l.facts) CHECK(Canvas::textWidth(kSmall, fact) <= 128);
    CHECK(Canvas::textWidth(*l.second ? kSmall : kMedium, l.name) <= 61);
    Canvas c, far;
    drawLegend(c, l, 0, 3, 1), drawLegend(far, l, 0, 0, 1);
    CHECK(!same(c, far));
  }
}

/* ---- the cockpit ---- */

void flying() {
  Pilot p;
  FlightView v;
  v.id = 1, v.speedMph = 540, v.altFt = 35000, v.heading = 350;
  p.fly(v, .03);
  CHECK(std::abs(p.instruments().knots - 469) < 1 && std::abs(p.instruments().bank) < .1f);
  CHECK(p.instruments().pitch > 1 && p.instruments().pitch < 4);
  v.heading = 20;  // to the right, past north
  float most = 0;
  for (int i = 0; i < 60 * 30; i++) {
    p.fly(v, 1 / 30.0);
    most = std::max(most, p.instruments().bank);
    CHECK(p.instruments().bank > -3);
  }
  CHECK(most > 12 && most <= 25);
  CHECK(std::abs(std::remainder(p.instruments().heading - 20, 360)) < 1 && std::abs(p.instruments().bank) < 1);
  v.climbFpm = -2000, v.altFt = 33000;
  for (int i = 0; i < 300; i++) p.fly(v, 1 / 30.0);
  CHECK(p.instruments().pitch < 0 && p.instruments().climb < -.7f);
  v.id = 2, v.heading = 200, v.altFt = 4000, v.speedMph = 180, v.climbFpm = 1800;
  p.fly(v, 1 / 30.0);  // another flight is not a turn
  CHECK_EQ(p.instruments().heading, 200.f);
  CHECK(p.instruments().bank == 0 && p.instruments().pitch > 8);
}

/* ---- the whole device ---- */

struct Device {
  SampleSource source;
  MemoryStorage kept;
  App app{source, nullptr, &kept};
  Utc now;
  Canvas canvas;
  explicit Device(Utc at = fixtures::timeAt(.4)) : now(at) {
    app.setKey("sample");
    app.setHome({"Hoboken, New Jersey", 40.744, -74.032});
    run(.1);
  }
  void add(const char* who, const char* flight) { app.add(who, source.lookup(flight, "2026-12-26", now).matches.at(0), "2026-12-26", false, now); }
  void run(double seconds) { for (double t = 0; t < seconds - 1e-9; t += .05) app.frame(now, .05, canvas); }
  void turn(int by) { app.controls().turn(by), run(.05); }
  void click() { app.controls().knob(true), app.controls().knob(false), run(.05); }
  void press() { app.controls().button(true), app.controls().button(false), run(.05); }
  void hold() { app.controls().knob(true), run(1.3), app.controls().knob(false), run(.05); }
  Screen screen() { return app.display().rotator().current()->screen; }
  size_t screens() { return app.display().rotator().count(); }
};

void browsing() {
  Device d;
  d.add("LEAH", "UA2834"), d.add("MAYA", "AS386");
  d.run(.1);
  CHECK(d.screen() == Screen::Everyone);
  const size_t usual = d.screens();
  d.turn(1);
  CHECK(d.screen() == Screen::Flight);
  CHECK(d.screens() > usual);  // all of their screens, not one in turn
  d.turn(1);
  CHECK(d.screen() == Screen::Map);
  d.run(200);
  CHECK(d.screen() == Screen::Map);  // stays
  d.click();
  CHECK_EQ(d.screens(), usual);
  d.run(40);
  CHECK(!d.app.display().rotator().held() && d.screen() != Screen::Map);

  // When the chosen screen goes away, the display is on its own again.
  Device e;
  e.add("LEAH", "UA2834");
  e.run(.1);
  e.turn(2);
  CHECK(e.app.display().rotator().held());
  e.now += 86400;
  e.run(.1);
  CHECK(e.screen() == Screen::Overhead && !e.app.display().rotator().held());
}

void brightness() {
  Device d;
  const double before = d.app.brightness();
  d.app.controls().knob(true);
  d.app.controls().turn(-2);
  d.app.controls().knob(false);
  d.run(.1);
  CHECK(std::abs(before - d.app.brightness() - .2) < .051);
  d.app.controls().knob(true);
  d.app.controls().turn(-20);
  d.run(.1);
  CHECK(std::abs(d.app.brightness() - .1) < 1e-9);  // never fully off
  d.app.controls().turn(40);
  d.run(.1);
  CHECK(std::abs(d.app.brightness() - 1) < 1e-9);
  CHECK(std::string(d.app.modes().id()) == "live");
}

void alerts() {
  Device d;
  d.add("LEAH", "UA2834"), d.add("MAYA", "AS386");
  d.press();
  CHECK(d.app.modes().menuOpen());
  d.source.story(d.app.entries()[1].key)->cancelled = true;
  d.run(.1);
  CHECK(d.screen() == Screen::Alert);
  d.click(), d.turn(1);  // nothing but the button answers it
  CHECK(d.screen() == Screen::Alert);
  d.press();
  CHECK(d.app.modes().menuOpen());  // back to where they were
  d.press();
  d.run(1);
  CHECK(d.screen() != Screen::Alert);
}

// Whatever comes and goes, the plane on screen stays the one on screen.
void picking() {
  const auto sky = [](const char* names) {
    std::vector<OverheadPlane> all;
    for (const char* n = names; *n; n++) all.push_back({std::string(1, *n), "", "", "", 0, 0, 0});
    return all;
  };
  PlanePicker p;
  const auto at = [&](const char* names) { p.settle(sky(names)); return p.name(); };
  CHECK_EQ(at("ABC"), "A");
  p.turn(1, sky("ABC"));
  CHECK_EQ(at("ABC"), "B");
  CHECK_EQ(at("BC"), "B");
  CHECK_EQ(at("ACD"), "A");  // B has left, and the one in its place takes over
  CHECK_EQ(at("CDA"), "A");  // which is then the one to follow
  p.turn(-1, sky("CDA"));
  CHECK_EQ(at("CDA"), "D");
  p.turn(-2, sky("CDA"));
  CHECK_EQ(at("CDA"), "A");
  CHECK(!p.settle({}));
}

void following() {
  Device d;
  const auto flights = [&] { return d.app.input().flights.size(); };
  const auto shown = [&] {
    std::set<Screen> all;
    for (const Slide& s : d.app.display().rotator().list()) all.insert(s.screen);
    return all;
  };
  const std::set<Screen> everything = {Screen::Flight, Screen::Map, Screen::Aircraft, Screen::Deck, Screen::Cockpit, Screen::Day};
  CHECK(d.screen() == Screen::Overhead);
  CHECK_EQ(d.screens(), size_t{1});
  d.turn(1);  // only the radar is up, so the knob goes straight to its planes
  CHECK(std::string(d.app.modes().id()) == "follow");
  const std::string picked = static_cast<const FollowMode&>(d.app.modes().current()).chosen(d.app.input().overhead)->name;
  d.app.controls().knob(true), d.run(.8), d.app.controls().knob(false), d.run(.1);
  CHECK_EQ(flights(), size_t{0});  // let go too soon
  d.hold();

  // It is a flight like any other, and goes through the same screens by itself.
  d.run(.1);
  CHECK_EQ(flights(), size_t{1});
  CHECK_EQ(d.app.input().flights[0].flightNo, picked);
  CHECK(d.app.input().flights[0].map && !d.app.input().following);
  d.run(1.5);
  CHECK(std::string(d.app.modes().id()) == "live");
  CHECK(d.screen() == Screen::Flight);
  d.now++, d.run(.1);
  CHECK(shown() == everything);
  std::set<Screen> seen;
  for (int i = 0; i < 6 * 30; i++) d.run(1), seen.insert(d.screen());
  CHECK(seen == everything);
  CHECK(d.app.handle({"GET", "/api/state", {}}, d.now).body.find("\"person\":\"\",\"flight\":\"" + picked) != std::string::npos);

  // And still is after a power cut.
  d.app.save();
  {
    App again{d.source, nullptr, &d.kept};
    again.frame(d.now, .05, d.canvas);
    CHECK_EQ(again.entries().size(), size_t{1});
    CHECK_EQ(again.input().flights.at(0).flightNo, picked);
  }

  // Together with a friend, and with a second plane.
  d.add("LEAH", "UA2834");
  d.run(.1);
  CHECK(shown().count(Screen::Everyone));
  const auto radar = [&](int by) {  // from the menu
    while (!d.app.modes().menuOpen()) d.press();
    d.turn(-9), d.click(), d.turn(-9), d.turn(1), d.click(), d.run(.1);
    CHECK(std::string(d.app.modes().id()) == "follow");
    d.turn(by);
  };
  radar(0);
  if (static_cast<const FollowMode&>(d.app.modes().current()).chosen(d.app.input().overhead)->name == picked) d.turn(1);
  d.hold(), d.run(1.5);
  CHECK_EQ(flights(), size_t{3});
  CHECK(d.app.display().rotator().current()->flightId == d.app.entries().back().flight.id);  // the new one first

  // Hold the knob on one of its screens to stop, or again on the radar. A
  // friend's flight does not go that way.
  d.hold();
  CHECK_EQ(flights(), size_t{2});
  CHECK(std::string(d.app.modes().id()) == "live" && !d.app.display().rotator().held());
  while (d.app.display().rotator().current()->flightId != 2) d.turn(1);
  CHECK_EQ(d.app.entries().at(1).flight.person, "LEAH");
  d.hold();
  CHECK_EQ(flights(), size_t{2});
  radar(0);
  for (int i = 0; i < 9 && static_cast<const FollowMode&>(d.app.modes().current()).chosen(d.app.input().overhead)->name != picked; i++) d.turn(i ? 1 : -9);
  d.hold(), d.run(1.5);
  CHECK_EQ(flights(), size_t{1});
  CHECK(std::string(d.app.modes().id()) == "follow");  // to choose another

  // Left alone, it ends by itself some time after landing.
  Device e;
  e.turn(1), e.hold();
  e.now += 3600 + 600;
  e.run(.1);
  CHECK(makeView(e.app.input().flights.at(0), e.now).landed());
  e.now += 3600;
  e.run(.1);
  CHECK(e.app.entries().empty());
  CHECK(e.screen() == Screen::Overhead);

  // With no data at all, there is nothing to choose from.
  Device f;
  f.turn(1);
  f.source.offline = true;
  f.run(.1), f.hold();
  CHECK(f.app.entries().empty() && !f.app.input().following);

  // With a FlightAware key it gets its schedule, like one added on a phone.
  struct Scheduled : SampleSource {
    int asked = 0;
    std::string refreshed;
    LookupResult lookup(const std::string& number, const std::string& date, Utc now, bool) override {
      if (++asked < 3) return {LookupStatus::Pending, {}, ""};
      const PlaneSighting s = sight(number, now);
      FlightMatch yesterday = s.match, today = s.match;
      yesterday.key = "paid-1", yesterday.dep = s.tookOff - 86400, yesterday.date = "2026-12-25";
      today.key = "paid-2", today.dep = s.tookOff - 1800, today.date = date;
      return {LookupStatus::Found, {yesterday, today}, ""};
    }
  } paid;
  {
    App h{paid};
    h.setKey("sample"), h.setHome({"Hoboken, New Jersey", 40.744, -74.032});
    Canvas c;
    Utc now = fixtures::timeAt(.4);
    const auto run = [&](double seconds) { for (double t = 0; t < seconds; t += .05) h.frame(now, .05, c); };
    run(.1), h.controls().turn(1), run(.1), h.controls().knob(true), run(1.4), h.controls().knob(false), run(.05);
    CHECK(h.input().following && h.entries().empty());  // while it waits
    for (int i = 0; i < 4; i++) now++, run(.1);
    CHECK_EQ(h.entries().size(), size_t{1});
    CHECK_EQ(h.entries().at(0).key, "paid-2");
    run(1.5);
    CHECK_EQ(h.display().rotator().current()->flightId, h.entries()[0].flight.id);
  }

  // A plane that nobody knows the route of: only where it is, until it is lost.
  struct Small : SampleSource {
    PlaneSighting sight(const std::string& callsign, Utc now) override {
      PlaneSighting s = SampleSource::sight(callsign, now);
      s.match = {};
      return s;
    }
  } small;
  App g{small};
  g.setHome({"Hoboken, New Jersey", 40.744, -74.032});
  Canvas c;
  Utc now = fixtures::timeAt(.4);
  const auto run = [&](double seconds) { for (double t = 0; t < seconds; t += .05) g.frame(now, .05, c); };
  run(.1), g.controls().turn(1), run(.1), g.controls().knob(true), run(1.4), g.controls().knob(false), run(1.5);
  CHECK(g.input().following && g.entries().empty());
  const auto& list = g.display().rotator().list();
  CHECK_EQ(list.size(), size_t{3});
  CHECK(list[0].screen == Screen::Following && list[1].screen == Screen::Cockpit && list[2].screen == Screen::Overhead);
  const double near = g.input().followed.distanceMi;
  now += 600, run(.1);
  CHECK(g.input().followed.distanceMi > near + 30);
  g.controls().knob(true), run(1.4), g.controls().knob(false), run(.1);
  CHECK(!g.input().following);
}

// Scenes stay on for weeks, and have to move as smoothly then as at first.
void stillSmooth() {
  Ticker t;
  for (int day = 0; day < 100; day++) t.step(86400);
  std::set<float> moments;
  for (int i = 0; i < 60; i++) t.step(1 / 30.), moments.insert(t);
  CHECK_EQ(moments.size(), size_t{60});
}

void clocks() {
  Device d;
  d.add("LEAH", "UA2834");
  d.press(), d.turn(1), d.click(), d.turn(1), d.click();
  CHECK(std::string(d.app.modes().id()) == "world");
  Canvas home = d.canvas;
  d.turn(1);
  CHECK(!std::equal(home.data(), home.data() + Canvas::kBytes, d.canvas.data()));
}

void waking() {
  Device d(fixtures::timeAt(.4));
  d.add("LEAH", "UA2834");
  d.app.handle({"POST", "/api/settings", {{"night", "1"}, {"nightFrom", "0"}, {"nightTo", "23"}, {"nightBrightness", "10"}, {"utcOffset", "-300"}}}, d.now);
  // Clocks, then the alarm, switched on.
  d.press(), d.turn(1), d.click(), d.turn(3), d.click();
  CHECK_EQ(std::string(d.app.modes().id()), "alarm");
  d.click(), d.run(6);
  const Utc midnight = (d.now - 5 * 3600) / 86400 * 86400 + 5 * 3600;
  d.now = midnight + 86400 + 6 * 3600 + 15 * 60;
  d.run(.1);
  CHECK_EQ(d.app.brightness(), .1);  // the alarm is the one waiting, so nothing yet
  d.app.controls().button(true), d.run(.6), d.app.controls().button(false), d.run(.1);
  CHECK_EQ(std::string(d.app.modes().id()), "live");
  d.now = midnight + 86400 + 7 * 3600 - 15 * 60;
  d.run(.1);
  CHECK_EQ(std::string(d.app.modes().id()), "alarm");
  CHECK(std::abs(d.app.brightness() - .55) < .01);  // as bright as the dawn needs, even at night
  // An alert waits until the alarm has been answered.
  d.source.story(d.app.entries()[0].key)->cancelled = true;
  d.run(.1);
  CHECK(!d.app.modes().showsFlights());
  d.app.controls().button(true), d.run(.6), d.app.controls().button(false), d.run(.1);  // a long, sleepy push
  CHECK_EQ(std::string(d.app.modes().id()), "alarm");
  CHECK_EQ(d.app.brightness(), .1);
  d.run(3);
  CHECK(!d.kept.kept["alarm"].empty());
  d.app.startSetup("12345678");  // starting over forgets it
  CHECK(d.kept.kept["alarm"].empty());
}

/* ---- the drawings ---- */

int airlineNamed(const std::string& name) {
  for (int i = 0; i < kAirlineCount; i++) if (name == kAirlines[i].name) return i;
  return -1;
}

// The third and fourth rounds of the design.
PlaneDay sampleDay(int which) {
  const auto leg = [](const char* from, const char* to, int off, int on, int late, double miles) {
    PlaneLeg l;
    l.from = from, l.to = to, l.offMinute = off, l.onMinute = on, l.lateMin = late, l.miles = miles;
    return l;
  };
  if (which == 0) return {"N47434", {leg("DEN", "SFO", 372, 531, 0, 967), leg("SFO", "PHX", 603, 718, 8, 651), leg("PHX", "EWR", 783, 1018, -20, 2133)}};
  if (which == 1) return {"N301DV", {leg("MCO", "ATL", 365, 448, 0, 404), leg("ATL", "MSP", 512, 668, 14, 907), leg("MSP", "LGA", 745, 905, 6, 1020), leg("LGA", "ATL", 985, 1135, 0, 762)}};
  return {"N263AK", {leg("ANC", "SEA", 342, 546, 0, 1448), leg("SEA", "SAN", 588, 740, 18, 1050), leg("SAN", "SEA", 795, 965, 32, 1050), leg("SEA", "BOS", 1010, 1323, 25, 2496)}};
}

bool drawNewer(Canvas& c, const std::string& screen, float t, const std::array<float, 4>& n, const std::vector<float>& more) {
  const int first = static_cast<int>(n[0]), second = static_cast<int>(n[1]), third = static_cast<int>(n[2]);
  const auto viewing = [&] { return Viewing{second > 0, second == 2, 0, {n[3], more.at(0)}}; };
  if (screen == "moon") {
    const int64_t day = kSaturday / 86400 + first;
    drawMoon(c, {n[1], third, first ? std::string(weekdayText(day)) + " " + dateText(day) : "TONIGHT"}, t);
  } else if (screen == "planet") {
    drawPlanet(c, static_cast<Planet>(first), viewing(), third, t);
  } else if (screen == "stars") {
    drawConstellation(c, first, viewing(), third, more.at(1), t);
  } else if (screen == "pass") {
    static const Pass passes[] = {{134 * 60, 0, {0, 315}, {0, 135}, 71}, {231 * 60, 0, {0, 270}, {0, 180}, 34}, {1562 * 60, 0, {0, 225}, {0, 45}, 58}};
    if (n[1] < 0) drawStationPass(c, passes[first], first, 3, 0, t);
    else drawStationFlight(c, passes[first], n[1], t);
  } else if (screen == "pet" || screen == "petnap") {
    drawPetRoom(c, {{more.at(3), more.at(4), more.at(5), more.at(6)}, first, second, third, n[3], more.at(0), more.at(1), more.at(2) > 0}, t);
  } else if (screen == "sketch") {
    Sketch s;
    for (int i = 0; i < first; i++) s.put(i * 2 % 128, i * 7 % 32, i % 6 + 1);
    const auto extra = [&](size_t i) { return i < more.size() ? more[i] : 0; };
    drawSketch(c, s, {40, 12, third, static_cast<int>(extra(0)), n[3] > 0}, second, extra(1), extra(2), t);
  } else if (screen == "music") {
    const Sound s = madeUpSong(t);
    Peaks peaks;
    for (size_t i = 0; i < peaks.size(); i++) peaks[i] = std::min(1.f, s.level[i] + .1f);
    drawMusic(c, static_cast<MusicLook>(first), second, s, peaks, t);
  } else if (screen == "fame") {
    drawLegend(c, kLegends[first], second, n[2], t);
  } else if (screen == "cockpit") {
    drawCockpit(c, {n[0], n[1], n[2], -n[3], more.at(0), more.at(1)});
  } else if (screen == "day") {
    FlightView v;
    v.day = std::make_shared<PlaneDay>(sampleDay(first));
    auto day = sampleDay(first);
    for (size_t i = 0; i < day.legs.size(); i++) day.legs[i].landed = static_cast<float>(i + 1) <= n[2];
    const PlaneLeg& mine = day.legs[first == 2 ? 3 : 2];
    v.origin = mine.from, v.dest = mine.to, v.dayPlace = n[2];
    v.person = first == 0 ? "LEAH" : first == 2 ? "MAYA" : "", v.flightNo = "DL1187";
    v.day = std::make_shared<PlaneDay>(day);
    drawDay(c, v, t);
  } else {
    return false;
  }
  return true;
}

void golden(const std::string& dir, const std::string& out) {
  std::ifstream index(dir + "/cases.txt");
  std::string line;
  int cases = 0, exact = 0;
  static const std::set<std::string> blended = {"scene", "window", "fire", "firecolor", "moon", "planet", "stars", "pass", "sketch", "music", "pet", "cockpit"};
  while (std::getline(index, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream in(line);
    std::string file, screen;
    double t, a, b, d, e;
    CHECK(static_cast<bool>(in >> file >> screen >> t >> a >> b >> d >> e));
    Canvas c;
    c.clear();
    const int n = static_cast<int>(a), m = static_cast<int>(b), k = static_cast<int>(d);
    const float time = static_cast<float>(t);
    constexpr int64_t noon = kSaturday + 13 * 3600 + 900, today = noon / 86400;  // as in the design's pages
    if (screen == "menu") {
      drawMenu(c, {true, n, k, m > 0}, time);
    } else if (screen == "timer") {
      drawTimer(c, {n, b, k > 0, e});
    } else if (screen == "world") {
      drawWorldClock(c, {0, m > 0, k}, {"BOSTON", "MAYA", n}, time);
    } else if (screen == "land") {
      Landing s;
      if (n == 1) s.stage = Landing::Stage::Flying, s.x = static_cast<float>(b), s.y = static_cast<float>(d);
      if (n == 2) {
        s.stage = Landing::Stage::Over, s.score = m;
        s.result = m ? "BUTTER!" : "GO AROUND", s.detail = m ? "SCORE " + std::to_string(m) : "MISSED THE RUNWAY";
      }
      drawLanding(c, s, time);
    } else if (screen == "tails") {
      static const char* const answers[] = {"DELTA", "KLM", "SOUTHWEST", "LUFTHANSA", "FEDEX"};
      TailsState s;
      for (int& o : s.options) {
        std::string name;
        in >> name;
        o = airlineNamed(name);
        CHECK(o >= 0);
      }
      s.question = airlineNamed(answers[n]), s.chosen = m, s.answered = d, s.streak = 3;
      drawTails(c, s, paintTail(kAirlines[s.question]));
    } else if (screen == "scene") {
      drawScene(c, n, time);
    } else if (screen == "count") {
      drawCountdown(c, {n, today + m, k}, noon, static_cast<int>(e), 4, time);
    } else if (screen == "pickday") {
      drawPickDay(c, today + n, n);
    } else if (screen == "picklabel") {
      drawPickLabel(c, n, today + m);
    } else if (screen == "alarm") {
      drawAlarmSetting(c, n, m > 0);
    } else if (screen == "dawn") {
      drawDawn(c, static_cast<float>(a), m, time);
    } else if (screen == "snooze") {
      drawSnoozing(c, 9 * 60);
    } else if (screen == "tower") {
      using Leg = TowerPlane::Leg;
      TowerState s;
      s.stage = static_cast<TowerState::Stage>(n), s.landed = n == 2 ? 7 : 3, s.chosen = 1;
      s.reason = "TOO CLOSE!", s.who = "DL42 AND UA88";
      if (n == 1) s.planes = {{"DL42", Leg::Circling, false, 0, 18, 15.5f, 4.7f, .9f}, {"UA88", Leg::Circling, true, 0, 38, 29, 3.1f, .4f}, {"B617", Leg::Circling, true, 0, 60, 8, .6f, .1f}, {"AA9", Leg::Final, true, 0, 95, 16, 0, .5f}};
      drawTower(c, s, time);
    } else if (screen == "route") {
      // The design's questions are our first ones, in an order of its own.
      static const char* const order[][3] = {{"JFK-LHR", "BOS-MAD", "IAD-CDG"}, {"SFO-SCL", "LAX-SYD", "LAX-HNL"}, {"BOS-SEA", "ATL-SFO", "JFK-LAX"}, {"CDG-JNB", "LHR-CAI", "MAD-LOS"},
                                             {"SFO-SYD", "SFO-HND", "LAX-HNL"}, {"JFK-LIM", "MIA-SCL", "MIA-GRU"}, {"LHR-SIN", "FRA-DEL", "CDG-DXB"}, {"SFO-SEA", "SEA-ANC", "LAX-ANC"}};
      RoutesState s;
      s.ask(n, 0);
      for (int i = 0; i < 3; i++) s.options[i] = order[n][i];
      s.chosen = m, s.answered = d, s.flying = t, s.streak = 3;
      drawRoutes(c, s);
    } else if (screen == "react") {
      ReactionState s;
      s.stage = static_cast<ReactionState::Stage>(n), s.count = m, s.player = k, s.time = e;
      s.ms[0] = 251, s.ms[1] = k == 1 ? ReactionState::kTooSoon : 198, s.ms[2] = 312;
      drawReaction(c, s, time);
    } else if (screen == "window") {
      static const Weather kinds[] = {Weather::Clear, Weather::Cloudy, Weather::Storm};
      drawWindowSeat(c, static_cast<float>(a), kinds[m], time);
    } else if (screen == "fire") {
      Shell s;
      s.kind = static_cast<Shell::Kind>(n), s.x = 50, s.y = b < 0 ? 20 : 10, s.color = 0x3ee07f, s.rising = b < 0, s.age = static_cast<float>(b), s.turn = 1.3f;
      drawFireworks(c, {s}, time);
    } else if (screen == "firecolor") {
      drawFireworks(c, {}, time);
      drawShellColor(c, n);
    } else {
      std::vector<float> more;
      for (float v; in >> v;) more.push_back(v);
      CHECK(drawNewer(c, screen, time, {static_cast<float>(a), static_cast<float>(b), static_cast<float>(d), static_cast<float>(e)}, more));
    }

    const std::string picture = readPicture(dir + "/" + file);
    CHECK(!picture.empty());
    if (picture.empty()) continue;
    const uint8_t* want = pixelsOf(picture);
    const int allowed = screen == "petnap" ? 24 : screen == "dawn" ? 7 : blended.count(screen) ? 3 : 0;  // layers that each round
    int most = 0, wrong = 0, moved = 0;  // moved: dots that landed one over, where rounding was close
    double sum = 0;
    for (size_t i = 0; i < Canvas::kBytes; i++) {
      const int off = std::abs(want[i] - c.data()[i]);
      // The browser softens the curves on a tail in its own way.
      const bool tail = screen == "tails" && i / 3 % Canvas::W < 32;
      if (tail) sum += off;
      else most = std::max(most, off), wrong += off > 0, moved += i % 3 == 0 && std::max({off, std::abs(want[i + 1] - c.data()[i + 1]), std::abs(want[i + 2] - c.data()[i + 2])}) > allowed;
    }
    if (screen == "tails" && sum / (32 * 32 * 3) > 4) most = 999;
    // The design keeps its routes to a tenth of a dot.
    const int spare = screen == "route" ? 24 : 6;
    cases++;
    exact += most == 0;
    if (moved > spare || most == 999) {
      failures++;
      std::cerr << file << ": " << wrong << " values differ, by up to " << most << ", " << moved << " dots moved" << ", tail " << sum / 3072 << "\n";
      writeMismatch(out + "/" + file, c, picture, "design");
    }
  }
  CHECK(cases > 0);
  std::cout << "modes: " << cases << " frames, " << exact << " identical\n";
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  gestures();
  timeZones();
  menu();
  timer();
  landing();
  quizzes();
  tower();
  reaction();
  countdown();
  alarm();
  sky();
  fireworks();
  browsing();
  brightness();
  alerts();
  picking();
  following();
  clocks();
  stillSmooth();
  waking();
  theSky();
  spaceStation();
  pet();
  sketching();
  music();
  fame();
  flying();
  golden(argv[1], argv[2]);
  std::cout << "modes: " << (failures ? "FAILED" : "all passed") << "\n";
  return failures != 0;
}
