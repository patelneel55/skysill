// The knob, the button, the menu and everything it opens. Also compares their
// drawings with frames from the design in docs/knob.
// Usage: test_modes <golden folder> <folder for mismatches>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>

#include "../desktop/png.h"
#include "../desktop/sample_source.h"
#include "app.h"
#include "check.h"
#include "dates.h"
#include "mode_screens.h"
#include "route_maps.h"
#include "timezone.h"

namespace {
std::string said(const std::vector<Input>& in) {
  static const char* const names[] = {"turn", "heldturn", "click", "longhold", "press", "buttonhold"};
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
  CHECK_EQ(said(c.update(.01)), "click");
  c.knob(true);
  CHECK_EQ(wait(c, .6), "");
  CHECK(c.holding() > .2 && c.holding() < .6);
  c.knob(false);  // gave up on holding, so nothing happens
  CHECK_EQ(said(c.update(.01)), "");
  CHECK_EQ(c.holding(), 0.0);
  c.knob(true);
  CHECK_EQ(wait(c, 2), "longhold");
  c.knob(false);
  CHECK_EQ(said(c.update(.01)), "");
  c.knob(true), c.turn(1), c.turn(1);
  CHECK_EQ(wait(c, 2), "heldturn+ heldturn+");  // turning cancels the hold
  c.knob(false);
  CHECK_EQ(said(c.update(.01)), "");
  c.button(true), c.button(true), c.button(false);
  CHECK_EQ(said(c.update(.01)), "press");
  c.button(true);
  CHECK_EQ(wait(c, 1), "buttonhold");
  c.button(false);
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

struct Bench {
  Modes modes;
  std::vector<OverheadPlane> planes = fixtures::planes();
  std::vector<ClockCity> cities = {{"HOME", "", 600}, {"BOSTON", "MAYA", 600}, {"TOKYO", "", 0}};
  ModeInput in() const { return {planes, true, 10, nullptr, cities, 600, 0}; }
  void turn(int by) { for (int i = 0; i < std::abs(by); i++) modes.turn(by < 0 ? -1 : 1, in()); }
  void click() { modes.click(in()); }
  void run(double seconds) { for (double t = 0; t < seconds; t += 1 / 30.0) modes.step(1 / 30.0); }
};

void menu() {
  Bench b;
  // Every item can be reached with the knob, and opens what it says.
  for (size_t f = 0; f < menuFolders().size(); f++)
    for (size_t i = 0; i < menuFolders()[f].items.size(); i++) {
      b.modes.home();
      b.modes.press();
      CHECK(b.modes.menuOpen());
      CHECK_EQ(b.modes.menu().folder, 0);
      b.turn(static_cast<int>(f));
      b.click();
      b.turn(-9), b.turn(static_cast<int>(i));
      b.click();
      CHECK(!b.modes.menuOpen());
      CHECK_EQ(std::string(b.modes.name()), std::string(menuFolders()[f].items[i].name));
    }
  // The last one is Runway at dusk, so the menu opens there. The button goes back.
  b.modes.press();
  CHECK_EQ(b.modes.menu().folder, 3);
  b.turn(5);
  CHECK_EQ(b.modes.menu().folder, 3);  // stops at the end
  b.click();
  CHECK_EQ(b.modes.menu().item, 2);
  b.modes.press();
  CHECK(b.modes.menuOpen() && !b.modes.menu().inside);
  b.modes.press();
  CHECK(!b.modes.menuOpen() && b.modes.mode() == Mode::Scenes);
}

void timer() {
  Bench b;
  b.modes.open(Mode::Timer);
  b.turn(-9);
  CHECK_EQ(b.modes.timer().minutes, 5);
  b.turn(30);
  CHECK_EQ(b.modes.timer().minutes, 95);
  b.turn(-18);
  b.click();
  b.run(60);
  CHECK(std::abs(b.modes.timer().left - 240) < .1);
  b.turn(3);  // not while it runs
  CHECK_EQ(b.modes.timer().minutes, 5);
  b.click();
  b.run(60);  // paused
  CHECK(std::abs(b.modes.timer().left - 240) < .1);
  b.click();
  b.modes.open(Mode::World);  // it runs on behind other modes
  b.run(239);
  CHECK(b.modes.mode() == Mode::World);
  b.run(2);
  CHECK(b.modes.mode() == Mode::Timer && b.modes.timer().done >= 0);
  b.click();
  CHECK(!b.modes.timer().running && b.modes.timer().done < 0 && b.modes.timer().left == 300);
  // Left alone, it goes back to the flights after a minute.
  b.click();
  b.run(302);
  CHECK(b.modes.mode() == Mode::Timer);
  b.run(60);
  CHECK(b.modes.mode() == Mode::Live);
}

void games() {
  // Someone who follows the dotted path lands well, and someone who does nothing misses.
  for (const double step : {1 / 30.0, 1 / 60.0, 1 / 10.0}) {
    LandState good, idle;
    good.stage = idle.stage = LandState::Stage::Flying;
    for (double t = 0; t < 20; t += step) {
      good.wantY = LandState::path(good.x + 3);
      good.step(step), idle.step(step);
    }
    CHECK(good.stage == LandState::Stage::Over && good.score > 80);
    CHECK(idle.stage == LandState::Stage::Over && !idle.score);
  }
  Bench dive;
  dive.modes.open(Mode::Land);
  dive.click();
  dive.turn(-20);
  dive.run(3);
  Canvas c;
  dive.modes.draw(c, dive.in());  // crashed short of the runway: draws without trouble
  dive.click();  // and flies again

  // Every question has its answer once, and three different choices.
  std::set<int> asked;
  Bench quiz;
  for (int i = 0; i < 200; i++) {
    quiz.modes.open(Mode::Tails);
    quiz.run(.1);
    const TailsState& s = quiz.modes.tails();
    asked.insert(s.question);
    CHECK_EQ(std::count(s.options, s.options + 3, s.question), 1);
    CHECK_EQ((std::set<int>(s.options, s.options + 3).size()), size_t{3});
  }
  CHECK_EQ(static_cast<int>(asked.size()), kAirlineCount);
  const auto answer = [&](bool right) {
    while ((quiz.modes.tails().options[quiz.modes.tails().chosen] == quiz.modes.tails().question) != right) quiz.turn(1);
    quiz.click();
    quiz.run(2);
  };
  const int before = quiz.modes.tails().streak;
  answer(true), answer(true);
  CHECK_EQ(quiz.modes.tails().streak, before + 2);
  answer(false);
  CHECK_EQ(quiz.modes.tails().streak, 0);
}

/* ---- the whole device ---- */

struct Device {
  SampleSource source;
  App app{source};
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
  CHECK(d.app.modes().mode() == Mode::Live);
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

void following() {
  Device d;
  CHECK(d.screen() == Screen::Overhead);
  CHECK_EQ(d.screens(), size_t{1});
  d.turn(1);  // only the radar is up, so the knob goes straight to its planes
  CHECK(d.app.modes().mode() == Mode::Follow);
  const std::string picked = d.app.modes().chosen(d.app.input().overhead)->name;
  d.app.controls().knob(true), d.run(.8), d.app.controls().knob(false), d.run(.1);
  CHECK(!d.app.input().following);  // let go too soon
  d.hold();
  CHECK(d.app.input().following);
  CHECK_EQ(d.app.input().followed.flight.flightNo, picked);
  CHECK(d.app.input().followed.hasRoute);
  const double near = d.app.input().followed.distanceMi;
  d.now += 600;
  d.run(.1);
  CHECK(d.app.input().followed.distanceMi > near + 30);
  // It joins the screens, also when someone is flying.
  d.app.controls().button(true), d.run(.6), d.app.controls().button(false), d.run(.1);
  CHECK(d.app.modes().mode() == Mode::Live);
  CHECK_EQ(d.screens(), size_t{2});
  CHECK(d.screen() == Screen::Following || d.screen() == Screen::Overhead);
  d.add("LEAH", "UA2834");
  d.run(.1);
  const auto& list = d.app.display().rotator().list();
  CHECK(std::any_of(list.begin(), list.end(), [](const Slide& s) { return s.screen == Screen::Following; }));
  // Hold again to stop.
  while (d.screen() != Screen::Following) d.turn(1);
  d.click();
  CHECK(d.app.modes().mode() == Mode::Follow);
  d.hold();
  CHECK(!d.app.input().following);

  // Left alone, it ends by itself some time after landing.
  Device e;
  e.turn(1);
  e.hold();
  e.now += 3600 + 600;
  e.run(.1);
  CHECK(e.app.input().following && e.app.input().followed.flight.landed());
  e.now += 3600;
  e.run(.1);
  CHECK(!e.app.input().following);

  // With no data at all, it is given up after a while, and never crashes.
  Device f;
  f.turn(1);
  f.source.offline = true;
  f.run(.1);
  f.hold();
  CHECK(!f.app.input().following);  // no planes to choose from
}

void clocks() {
  Device d;
  d.add("LEAH", "UA2834");
  d.press(), d.turn(1), d.click(), d.turn(1), d.click();
  CHECK(d.app.modes().mode() == Mode::World);
  Canvas home = d.canvas;
  d.turn(1);
  CHECK(!std::equal(home.data(), home.data() + Canvas::kBytes, d.canvas.data()));
}

/* ---- the drawings ---- */

int airlineNamed(const std::string& name) {
  for (int i = 0; i < kAirlineCount; i++) if (name == kAirlines[i].name) return i;
  return -1;
}

void golden(const std::string& dir, const std::string& out) {
  std::ifstream index(dir + "/cases.txt");
  std::string line;
  int cases = 0, exact = 0, worst = 0;
  while (std::getline(index, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream in(line);
    std::string file, screen;
    double t, a, b, d, e;
    CHECK(static_cast<bool>(in >> file >> screen >> t >> a >> b >> d >> e));
    Canvas c;
    c.clear();
    if (screen == "menu") {
      MenuState m;
      m.open = true, m.folder = static_cast<int>(a), m.inside = b > 0, m.item = static_cast<int>(d);
      drawMenu(c, m, t);
    } else if (screen == "timer") {
      TimerState s;
      s.minutes = static_cast<int>(a), s.left = b, s.running = d > 0, s.done = e;
      drawTimer(c, s);
    } else if (screen == "world") {
      WorldState s;
      s.planning = b > 0, s.shift = static_cast<int>(d);
      drawWorld(c, s, {"BOSTON", "MAYA", static_cast<int>(a)}, t);
    } else if (screen == "land") {
      LandState s;
      if (a == 1) s.stage = LandState::Stage::Flying, s.x = b, s.y = d;
      if (a == 2) {
        s.stage = LandState::Stage::Over, s.score = static_cast<int>(b);
        s.result = b > 0 ? "BUTTER!" : "GO AROUND", s.detail = b > 0 ? "SCORE " + std::to_string(s.score) : "MISSED THE RUNWAY";
      }
      drawLand(c, s, t);
    } else if (screen == "tails") {
      static const char* const answers[] = {"DELTA", "KLM", "SOUTHWEST", "LUFTHANSA", "FEDEX"};
      TailsState s;
      for (int& o : s.options) {
        std::string name;
        in >> name;
        o = airlineNamed(name);
        CHECK(o >= 0);
      }
      s.question = airlineNamed(answers[static_cast<int>(a)]), s.chosen = static_cast<int>(b), s.answered = d, s.streak = 3;
      drawTails(c, s);
    } else if (screen == "scene") {
      drawScene(c, static_cast<int>(a), t);
    } else {
      CHECK(!"unknown screen");
    }

    std::ifstream ppm(dir + "/" + file, std::ios::binary);
    const std::string raw((std::istreambuf_iterator<char>(ppm)), {});
    CHECK(raw.size() > Canvas::kBytes);
    if (raw.size() <= Canvas::kBytes) continue;
    const auto* want = reinterpret_cast<const uint8_t*>(raw.data() + raw.size() - Canvas::kBytes);
    int most = 0, wrong = 0;
    double sum = 0;
    for (size_t i = 0; i < Canvas::kBytes; i++) {
      const int off = std::abs(want[i] - c.data()[i]);
      // The browser softens the curves on a tail in its own way.
      const bool tail = screen == "tails" && i / 3 % Canvas::W < 32;
      if (tail) sum += off;
      else most = std::max(most, off), wrong += off > 0;
    }
    if (screen == "tails" && sum / (32 * 32 * 3) > 4) most = 255;
    const int allowed = screen == "scene" ? 3 : 0;
    cases++;
    exact += most == 0;
    worst = std::max(worst, most);
    if (most > allowed) {
      failures++;
      std::cerr << file << ": " << wrong << " values differ, by up to " << most << ", tail " << sum / 3072 << "\n";
      writePng(out + "/" + file + ".ours.png", c.data(), 8);
      writePng(out + "/" + file + ".design.png", want, 8);
    }
  }
  CHECK(cases > 0);
  std::cout << "modes: " << cases << " frames, " << exact << " identical, largest difference " << worst << " of 255\n";
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  gestures();
  timeZones();
  menu();
  timer();
  games();
  browsing();
  brightness();
  alerts();
  following();
  clocks();
  golden(argv[1], argv[2]);
  std::cout << "modes: " << (failures ? "FAILED" : "all passed") << "\n";
  return failures != 0;
}
