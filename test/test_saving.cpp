// Pulling the plug. Everything that must survive does, at any moment, and
// nothing that was saved can stop the display from starting.
#include "app.h"
#include "check.h"
#include "dates.h"
#include "fake_web.h"
#include "live_source.h"
#include "registry.h"
#include "sky/station.h"

namespace {
const Utc kNoon = readTime("2026-12-31T12:00:00Z");

// A whole device that can lose its power. Only `flash` outlives it.
struct Device {
  struct Running {
    LiveSource source;
    App app;
    Running(FakeWeb& web, Storage& flash) : source(web, &flash), app(source, &web, &flash) {}
  };
  FakeWeb web;
  MemoryStorage flash;
  Utc now;
  std::unique_ptr<Running> on;
  Canvas canvas;

  explicit Device(Utc at = kNoon) : now(at) {
    web.answers["vrs-standing-data"] = {200, route("SFO", "EWR")};
    restart();
  }
  void restart(int secondsOff = 0) {
    web.open.clear();  // and with it every question on its way
    on.reset();
    now += secondsOff;
    on = std::make_unique<Running>(web, flash);
  }
  App& app() { return on->app; }
  void run(int seconds) { for (int i = 0; i < seconds; i++) app().frame(now, 1, canvas), web.deliver(), now++; }
  Response post(const std::string& path, std::map<std::string, std::string> p) { return app().handle({"POST", path, std::move(p)}, now); }
  std::string state() {
    std::string s = app().handle({"GET", "/api/state", {}}, now).body;
    const size_t at = s.find("\"clock\":");
    return s.erase(at, s.find(',', at) - at);
  }
  // As the phone page does it. Empty if it worked.
  std::string track(const std::string& who, const std::string& flight, const std::string& date, const std::string& pickup = "0") {
    for (int i = 0; i < 10; i++) {
      const auto r = on->source.lookup(flight, date, now, true);
      if (r.status == LookupStatus::Pending) {
        web.deliver(), now++;
        continue;
      }
      const std::string key = r.matches.empty() ? "" : r.matches[0].key;
      const Response a = post("/api/flights", {{"person", who}, {"flight", flight}, {"date", date}, {"key", key}, {"pickup", pickup}});
      return a.status == 200 ? "" : a.body;
    }
    return "no answer";
  }
  const Entry& entry(size_t i = 0) { return app().entries().at(i); }
  void home() { post("/api/settings", {{"home", "Hoboken, New Jersey"}, {"lat", "40.74412"}, {"lon", "-74.03271"}}); }
  void turn(int by) { app().controls().turn(by), app().frame(now, .05, canvas); }
  void click() { app().controls().knob(true), app().controls().knob(false), app().frame(now, .05, canvas); }
  void press() { app().controls().button(true), app().controls().button(false), app().frame(now, .05, canvas); }
  void choose(size_t folder, size_t item) {
    while (!app().modes().menuOpen()) press();  // some modes have something to go back from first
    turn(-9), turn(static_cast<int>(folder)), click();
    turn(-9), turn(static_cast<int>(item)), click();
  }
};

void everything() {
  Device d;
  CHECK(d.app().needsSetup());
  d.home();
  CHECK(!d.app().needsSetup());
  d.post("/api/settings", {{"key", "abc-123"}});
  d.post("/api/settings", {{"key", ""}, {"slide", "12"}, {"night", "1"}, {"nightFrom", "21"}, {"utcOffset", "-300"}, {"radius", "25"}});
  d.post("/api/settings", {{"screen", "deck"}, {"on", "0"}});
  CHECK_EQ(d.track("Leah", "UA1149", "2026-12-31", "1"), "");
  CHECK_EQ(d.track("Zack \"Q\" \\", "UA1150", "2027-01-01"), "");
  CHECK_EQ(d.track("Maya", "UA1151", "2027-01-02"), "");
  d.post("/api/flight", {{"id", "2"}, {"paused", "1"}});
  d.run(5);
  const std::string before = d.state();
  const int writes = d.flash.writes;
  d.run(600);
  CHECK_EQ(d.flash.writes, writes);  // nothing changed, so nothing is written

  d.restart(30);
  d.run(5);
  CHECK_EQ(d.state(), before);
  CHECK_EQ(d.flash.writes, writes);
  CHECK(d.entry().flight.map != nullptr);
  CHECK(d.app().input().settings.slideSeconds == 12 && !d.app().input().settings.enabled(Screen::Deck));
  CHECK_EQ(d.track("Arjun", "UA1152", "2027-01-02"), "");
  CHECK_EQ(d.entry(3).flight.id, 4);  // not a number that is taken

  // Removing one does not rewrite the others, and undoing it puts it back in its place.
  d.run(5);
  const int removing = d.flash.writes;
  d.post("/api/flight", {{"id", "1"}, {"remove", "1"}});
  d.run(5);
  CHECK_EQ(d.flash.writes, removing + 1);
  d.post("/api/undo", {});
  CHECK_EQ(d.entry().flight.id, 1);
  d.run(5);
  d.restart();
  CHECK_EQ(d.app().entries().size(), size_t{4});
  CHECK_EQ(d.entry().flight.person, "LEAH");

  for (const auto& [name, text] : d.flash.kept) CHECK(name.size() <= 15 && text.size() < 1500);  // an ESP32 takes 15 and 4,000
}

void fullList() {
  Device d;
  for (int i = 0; i < 12; i++) CHECK_EQ(d.track("P" + std::to_string(i), "UA" + std::to_string(100 + i), "2027-01-02"), "");
  d.run(3);
  for (const char* id : {"3", "9", "12"}) d.post("/api/flight", {{"id", id}, {"remove", "1"}});
  CHECK_EQ(d.track("Late", "UA900", "2027-01-02"), "");  // added and removed in the same moment
  d.run(3);
  d.restart();
  CHECK_EQ(d.app().entries().size(), size_t{10});
  CHECK_EQ(d.entry(2).flight.person, "P3");
  CHECK_EQ(d.entry(9).flight.person, "LATE");
}

// The power can go between any two writes. Flights that nobody touched are never
// lost, and the rest is as it was before or after.
void halfSaved() {
  struct Dying : MemoryStorage {
    int left = 1000;
    void write(const std::string& name, const std::string& value) override {
      if (left-- > 0) MemoryStorage::write(name, value);
    }
  };
  for (int writes = 0; writes < 6; writes++) {
    FakeWeb web;
    web.answers["vrs-standing-data"] = {200, route("SFO", "EWR")};
    Dying flash;
    const auto names = [&](App& app) { std::string all; for (const auto& e : app.entries()) all += e.flight.person + " "; return all; };
    const auto add = [](App& app, const char* who, const char* flight) {
      FlightMatch m;
      m.flightNo = flight;
      app.add(who, m, "2027-01-02", false, kNoon);
    };
    LiveSource source(web);
    {
      App app(source, &web, &flash);
      add(app, "A", "UA1"), add(app, "B", "UA2"), add(app, "C", "UA3"), add(app, "D", "UA4");
      app.save();
      app.handle({"POST", "/api/flight", {{"id", "1"}, {"remove", "1"}}}, kNoon);
      app.handle({"POST", "/api/flight", {{"id", "3"}, {"remove", "1"}}}, kNoon);
      add(app, "E", "UA5");
      flash.left = writes;
      app.save();
    }
    App app(source, &web, &flash);
    const std::string found = names(app);
    CHECK(has(found, "B ") && has(found, "D "));
    if (!writes) CHECK_EQ(found, "A B C D ");
    if (writes == 5) CHECK_EQ(found, "B D E ");
  }
}

// Without an account, nobody else knows when it took off.
void inTheAir() {
  Device d(readTime("2026-12-31T16:00:00Z"));
  d.web.answers["v2/callsign/UAL1149"] = {200, plane("UAL1149", 41.83, -88.34, 37000, 470, 86, 0)};
  CHECK_EQ(d.track("Leah", "UA1149", "2026-12-31"), "");
  d.run(60);
  const Utc tookOff = d.entry().flight.actDep;
  CHECK(tookOff > 0);
  const int writes = d.flash.writes;
  d.run(3600);
  CHECK(d.flash.writes - writes <= 13);  // every five minutes, not every answer

  d.restart(120);
  d.run(1);
  CHECK_EQ(d.entry().flight.actDep, tookOff);
  CHECK(makeView(d.entry().flight, d.now).airborne());  // at once, before anything has answered
  d.run(60);
  CHECK(d.entry().flight.hasLive);
  CHECK_EQ(d.entry().flight.actDep, tookOff);

  // Down by the time the power is back, and nobody is receiving it.
  const Utc due = d.entry().flight.estArr;
  d.run(5);
  d.web.answers["v2/callsign/UAL1149"] = {200, R"({"ac":[]})"};
  d.restart(static_cast<int>(due + 40 * 60 - d.now));
  d.run(60);
  CHECK(d.entry().flight.actArr && std::abs(d.entry().flight.actArr - due) <= 300);

  // And it stays down, whoever flies with that number next.
  const Utc landed = d.entry().flight.actArr;
  d.web.answers["v2/callsign/UAL1149"] = {200, plane("UAL1149", 41.83, -88.34, 37000, 470, 86, 0)};
  d.restart(86400);
  d.run(60);
  CHECK_EQ(d.entry().flight.actArr, landed);
}

// Each question to FlightAware costs money, also when the power keeps failing.
void paidFlights() {
  Device d(readTime("2026-12-31T19:00:00Z"));
  d.post("/api/settings", {{"key", "abc123"}});
  d.web.answers["aeroapi"] = {200, "{\"flights\":[" + schedule(R"(,"actual_off":"2026-12-31T17:58:00Z")") + "]}"};
  CHECK_EQ(d.track("Leah", "UA2834", "2026-12-31"), "");
  d.run(30);
  CHECK_EQ(d.entry().flight.gate, "C112");
  const int paid = d.on->source.lookupsThisMonth();
  for (int i = 0; i < 20; i++) d.restart(5), d.run(5);
  CHECK_EQ(d.entry().flight.gate, "C112");
  CHECK_EQ(d.on->source.lookupsThisMonth(), paid);
  d.run(600);
  CHECK_EQ(d.on->source.lookupsThisMonth(), paid + 1);  // and then it goes on
}

// It starts faster than the router, so for a while it does not know the time.
void noClock() {
  Device d(readTime("2026-12-31T16:00:00Z"));
  d.home();
  d.post("/api/settings", {{"night", "1"}});
  d.web.answers["v2/callsign/UAL1149"] = {200, plane("UAL1149", 41.83, -88.34, 37000, 470, 86, 0)};
  CHECK_EQ(d.track("Leah", "UA1149", "2026-12-31"), "");
  d.run(60);
  const Utc later = d.now + 300, tookOff = d.entry().flight.actDep;
  const size_t asked = d.web.all.size();
  d.restart();
  d.now = 3;
  d.run(30);
  CHECK_EQ(d.app().entries().size(), size_t{1});
  CHECK_EQ(d.entry().flight.actDep, tookOff);
  CHECK(d.app().input().flights.empty());
  CHECK_EQ(d.web.all.size(), asked);
  CHECK_EQ(d.post("/api/flights", {{"person", "Maya"}, {"flight", "UA1"}, {"date", "2026-12-31"}}).status, 503);
  CHECK_EQ(d.app().brightness(), .15);  // it could be the middle of the night
  const Canvas message = d.canvas;
  CHECK(!std::equal(message.data(), message.data() + Canvas::kBytes, Canvas().data()));
  d.choose(2, 0);  // a game does not need the time
  CHECK(!d.app().modes().showsFlights());
  d.app().frame(d.now, .05, d.canvas);
  CHECK(!std::equal(message.data(), message.data() + Canvas::kBytes, d.canvas.data()));
  d.now = later;
  d.run(5);
  CHECK(makeView(d.entry().flight, d.now).airborne());
  CHECK_EQ(d.app().brightness(), .8);
}

// The sky needs the home, and the station an orbit from the web.
void theSkyAtHome() {
  Device d;
  d.home();
  d.choose(4, 3);
  CHECK_EQ(std::string(d.app().modes().name()), "SPACE STATION");
  d.run(5);
  CHECK_EQ(d.web.count("celestrak.org"), 1);
  d.run(7200);
  CHECK(d.web.count("celestrak.org") <= 13);  // not there, so it tries again every ten minutes
  d.web.answers["celestrak"] = {200, R"([{"EPOCH":"2026-12-31T12:00:00.5","MEAN_MOTION":15.49539,"ECCENTRICITY":0.0005123,"INCLINATION":51.6335,"RA_OF_ASC_NODE":123.4567,
      "ARG_OF_PERICENTER":222.333,"MEAN_ANOMALY":137.7777,"BSTAR":0.00031415}])"};
  d.run(700);
  const int asked = d.web.count("celestrak.org");
  d.run(7200);
  CHECK_EQ(d.web.count("celestrak.org"), asked);  // good for a day
  CHECK(!static_cast<const StationMode&>(d.app().modes().current()).passes().empty());
}

void listening() {
  Device d;
  d.home();
  const std::vector<int16_t> noise(512, 9000);
  CHECK(!d.app().wantsSound());
  d.choose(5, 2);
  CHECK(d.app().wantsSound());
  d.app().hear(noise.data(), noise.size());
  d.press();
  CHECK(!d.app().wantsSound());
  d.app().hear(noise.data(), noise.size());
}

void whatWasOn() {
  Device d;
  d.home();
  d.run(1);
  // Every item in the menu comes back, with the right one of its options.
  for (size_t f = 0; f < menuFolders().size(); f++)
    for (size_t i = 0; i < menuFolders()[f].items.size(); i++) {
      d.choose(f, i);
      const std::string name = menuFolders()[f].items[i].name;
      CHECK_EQ(std::string(d.app().modes().name()), name);
      d.run(3);
      d.restart();
      d.run(1);
      CHECK_EQ(std::string(d.app().modes().name()), name);
    }
  // The clock on top of a scene stays too.
  d.choose(3, 7);
  d.click();
  d.run(3);
  CHECK_EQ(d.flash.kept["scenes"], "clock");
  d.restart();
  d.run(3);
  CHECK_EQ(d.flash.kept["scenes"], "clock");

  for (const char* bad : {"scenes 99", "scenes -1", "scenes", "nothing 0", "  ", "{}"}) {
    d.flash.kept["mode"] = bad;
    d.restart();
    d.run(3);
    CHECK(d.app().modes().showsFlights());
  }
}

// Flash memory can go bad, and a version from next year can have been here.
void damage() {
  Device d;
  d.home();
  d.post("/api/settings", {{"slide", "12"}});
  CHECK_EQ(d.track("Leah", "UA1149", "2026-12-31"), "");
  CHECK_EQ(d.track("Maya", "UA1150", "2027-01-01"), "");
  d.run(5);
  const auto good = d.flash.kept;

  // Each record lost, cut short anywhere, or swapped for something else.
  for (const auto& [name, text] : good) {
    std::vector<std::string> bad = {"", "null", "[]", "[[[[", "{}", "7", "\"x\"", "{\"id\":\"x\",\"person\":5,\"people\":{},\"lat\":[]}", std::string(3000, '{'), std::string("\0\1\2", 3)};
    for (size_t n = 0; n < text.size(); n += 7) bad.push_back(text.substr(0, n));
    for (const auto& b : bad) {
      d.flash.kept = good;
      d.flash.kept[name] = b;
      d.restart();
      d.run(3);
      CHECK_EQ(d.app().entries().size(), !name.compare(0, 6, "flight") && !text.empty() ? size_t{1} : size_t{2});
      CHECK_EQ(d.app().needsSetup(), name == "home");
      CHECK_EQ(d.app().input().settings.slideSeconds, name == "settings" ? 30 : 12);
    }
  }

  // What makes no sense is left out, and what is new is ignored.
  d.flash.kept = good;
  d.flash.kept["settings"] = R"({"slide":9999,"radius":-4,"brightness":"high","later":{"a":[1]},"nightTo":6,"screen-map":false})";
  d.flash.kept["flight0"] = R"({"id":7,"person":"LEAH","flight":"UA1149","date":"2026-12-31","later":1,"shape":77})";
  d.flash.kept["flight5"] = d.flash.kept["flight1"];  // the same one twice
  d.flash.kept["flight6"] = R"({"id":9,"person":"SOMEONE WITH A VERY LONG NAME","flight":"UA1","date":"2026-12-31"})";
  d.restart();
  d.run(3);
  const Settings& s = d.app().input().settings;
  CHECK(s.slideSeconds == 60 && s.overheadRadiusMi == 2 && s.brightness == 80 && s.nightTo == 6 && !s.enabled(Screen::Map) && s.enabled(Screen::Deck));
  CHECK_EQ(d.app().entries().size(), size_t{2});
  CHECK_EQ(d.entry(0).flight.person, "MAYA");  // by number
  CHECK_EQ(d.entry(1).flight.origin, "SFO");   // it had no route yet, so that was looked up
  CHECK(d.flash.kept["flight5"].empty() && d.flash.kept["flight6"].empty());
}

void startingOver() {
  Device d;
  d.home();
  d.post("/api/settings", {{"key", "abc123"}});
  d.web.answers["aeroapi"] = {200, "{\"flights\":[" + schedule("") + "]}"};
  CHECK_EQ(d.track("Leah", "UA2834", "2026-12-31"), "");
  d.choose(1, 0);
  d.run(5);
  const int paid = d.on->source.lookupsThisMonth();
  CHECK(paid > 0);
  d.app().startSetup("12345678");
  for (const auto& [name, text] : d.flash.kept) CHECK(text.empty() || name == "lookups");  // FlightAware still counts those
  d.run(5);
  d.post("/api/wifi", {{"ssid", "Maple 2.4"}, {"password", "hunter22"}});
  d.run(3);
  for (const auto& kept : d.flash.kept) CHECK(!has(kept.second, "hunter22"));
  d.restart();  // halfway
  CHECK(d.app().needsSetup());
  CHECK(d.app().entries().empty() && !has(d.state(), "LEAH"));
  CHECK_EQ(d.on->source.lookupsThisMonth(), paid);
  d.app().startSetup("12345678");
  d.post("/api/wifi", {{"ssid", "Maple 2.4"}});
  d.app().wifiResult(true);
  d.home();
  CHECK(d.app().setup() == Setup::Done);
  d.app().save();  // a planned restart does not wait
  d.restart();
  CHECK(!d.app().needsSetup());
  CHECK_EQ(d.app().wifiName(), "Maple 2.4");
}
}  // namespace

int main() {
  everything();
  fullList();
  halfSaved();
  inTheAir();
  paidFlights();
  noClock();
  theSkyAtHome();
  listening();
  whatWasOn();
  damage();
  startingOver();
  std::cout << "saving: " << (failures ? "FAILED" : "all passed") << "\n";
  return failures != 0;
}
