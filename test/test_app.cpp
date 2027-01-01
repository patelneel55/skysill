// The web API, driven the way the phone page drives it.
#include "../desktop/sample_source.h"
#include "app.h"
#include "check.h"
#include "live_source.h"
#include "screens.h"
#include "web_data.h"

namespace {
const Utc kNow = fixtures::timeAt(.4);
bool has(const std::string& body, const std::string& what) { return body.find(what) != std::string::npos; }

struct Device {
  SampleSource source;
  App app{source};
  Utc now = kNow;
  Device() { app.setKey("sample"); }
  Response get(const std::string& path, std::map<std::string, std::string> p = {}) { return app.handle({"GET", path, std::move(p)}, now); }
  Response post(const std::string& path, std::map<std::string, std::string> p) { return app.handle({"POST", path, std::move(p)}, now); }
  std::string keyOf(const std::string& flight, const std::string& date) { return source.lookup(flight, date, now).matches.at(0).key; }
  Response track(const std::string& who, const std::string& flight, std::map<std::string, std::string> more = {}) {
    more.insert({{"person", who}, {"flight", flight}, {"date", "2026-12-26"}, {"key", keyOf(flight, "2026-12-26")}});
    return post("/api/flights", more);
  }
};

void addAndRemove() {
  Device d;
  CHECK(has(d.get("/api/lookup", {{"flight", "ua 2834"}, {"date", "2026-12-26"}}).body, "\"destCity\":\"Newark\""));
  CHECK_EQ(d.get("/api/lookup", {{"flight", "UA9999"}, {"date", "2026-12-26"}}).status, 404);
  for (const char* const bad : {"", "U", "12345", "UA28X4", "UA2834567", "UA<script>"})
    CHECK_EQ(d.get("/api/lookup", {{"flight", bad}, {"date", "2026-12-26"}}).status, 400);

  CHECK_EQ(d.track("leah", "UA2834").status, 200);
  CHECK_EQ(d.app.entries()[0].flight.person, "LEAH");
  CHECK(d.app.entries()[0].flight.map != nullptr);
  CHECK_EQ(d.track("Leah", "UA2834").status, 400);  // already there
  CHECK_EQ(d.track("", "SQ21").status, 400);
  CHECK_EQ(d.track("Bartholomew the 3rd", "SQ21").status, 400);
  CHECK_EQ(d.track("Zo\xc3\xab", "SQ21").status, 400);
  CHECK(has(d.track("A\"B\\", "SQ21").body, "\"person\":\"A\\\"B\\\\\""));

  CHECK_EQ(d.post("/api/flight", {{"id", "1"}, {"remove", "1"}}).status, 200);
  CHECK_EQ(d.app.entries().size(), size_t{1});
  d.post("/api/undo", {});
  CHECK_EQ(d.app.entries().size(), size_t{2});
  CHECK_EQ(d.post("/api/flight", {{"id", "99"}, {"paused", "1"}}).status, 404);
}

// Answers from memory, when the test says so.
struct FakeWeb : HttpClient {
  std::vector<std::pair<std::string, std::function<void(int, const std::string&)>>> asked;
  void get(const std::string& url, Done done, const std::string&) override { asked.push_back({url, std::move(done)}); }
  int count(const std::string& part) const {
    int n = 0;
    for (const auto& a : asked) n += has(a.first, part);
    return n;
  }
};
const char* const kRoute = R"({"code":"Ok","routes":[{"legs":[{"steps":[],"duration":99.0,"distance":5}],"weight_name":"routability","weight":1153.3,"duration":1153.3,"distance":17009.4}]})";

void pickup() {
  FakeWeb web;
  SampleSource source;
  App app(source, &web);
  app.setKey("sample");
  const auto post = [&](const std::string& path, std::map<std::string, std::string> p) { return app.handle({"POST", path, std::move(p)}, kNow); };
  const auto leave = [&] { return app.input().flights[0].driveMin; };
  post("/api/flights", {{"person", "Leah"}, {"flight", "UA2834"}, {"date", "2026-12-26"}, {"key", source.lookup("UA2834", "2026-12-26", kNow).matches[0].key}, {"pickup", "1"}});
  CHECK_EQ(leave(), -1);  // no location yet: no Pickup screen
  CHECK_EQ(web.count("osrm"), 0);
  post("/api/settings", {{"home", "Hoboken"}, {"lat", "40.744"}, {"lon", "-74.032"}});
  CHECK(leave() >= 25 && leave() <= 55);  // a guess, until the route arrives
  CHECK_EQ(web.count("driving/-74.032,40.744;-74.1"), 1);
  post("/api/settings", {{"slide", "6"}});
  CHECK_EQ(web.count("osrm"), 1);  // asked once, not every second
  for (auto& a : web.asked) if (has(a.first, "osrm")) a.second(200, kRoute);
  post("/api/settings", {{"extra", "15"}});
  CHECK_EQ(leave(), 20 + 15);
  CHECK_EQ(app.handle({"GET", "/api/logo", {{"code", "UA"}}}, kNow).status, 404);  // the plain tail until one arrives

  post("/api/settings", {{"home", "Princeton"}, {"lat", "40.357"}, {"lon", "-74.667"}});
  CHECK_EQ(web.count("osrm"), 2);
  for (auto& a : web.asked) if (has(a.first, "-74.032")) a.second(200, kRoute);
  CHECK(!app.drive("EWR").routed);  // an answer for the old address is ignored
  post("/api/flight", {{"id", "1"}, {"pickup", "0"}});
  CHECK_EQ(leave(), -1);
  CHECK_EQ(app.drive("SIN").minutes, -1);  // not a drive
  CHECK_EQ(driveMinutesFrom("{\"code\":\"NoRoute\"}"), -1);
  CHECK_EQ(driveMinutesFrom("<html>busy</html>"), -1);
}

void logosFromTheWeb() {
  CHECK(logoFromPng("not a picture") == nullptr);
  std::vector<uint8_t> clear(70 * 70 * 4);
  CHECK(logoFromPixels(clear.data(), 70, 70) == nullptr);
  auto navy = clear;  // a dark square on clear, off to one side
  for (int y = 10; y < 30; y++)
    for (int x = 40; x < 60; x++) { uint8_t* p = &navy[(y * 70 + x) * 4]; p[2] = 90, p[3] = 255; }
  const auto logo = logoFromPixels(navy.data(), 70, 70);
  CHECK(logo != nullptr);
  CHECK((*logo)[2] >= 165 && logo->back() >= 165);  // trimmed to fill the space, and bright enough to see
}

// No account: a flight is known only while it is in the air.
void withoutKey() {
  Device d;
  d.app.startSetup("12345678");
  d.now = fixtures::timeAt(0) - 7200;
  CHECK(has(d.get("/api/lookup", {{"flight", "UA2834"}, {"date", "2026-12-26"}}).body, "\"dep\":0"));
  d.track("Leah", "UA2834");
  CHECK(!isActive(d.app.input().flights[0], d.now, Settings{}));
  d.now = fixtures::timeAt(.5);
  Canvas c;
  d.app.frame(d.now, .1, c);
  const TrackedFlight f = d.app.input().flights[0];
  CHECK(isActive(f, d.now, Settings{}));
  CHECK(f.gate.empty());
  const FlightView v = makeView(f, d.now);
  CHECK(v.airborne() && !v.estimated);
  for (const auto& s : v.details) CHECK(s != "ON TIME");  // nobody told us that
  d.now = fixtures::kLeahArrival + 60;
  d.app.frame(d.now, .1, c);
  CHECK(makeView(d.app.input().flights[0], d.now).landed());
}

void stillLooking() {
  FakeWeb web;
  LiveSource source(web);
  App app(source, &web);
  const auto ask = [&](std::map<std::string, std::string> p) { return app.handle({"GET", "/api/lookup", std::move(p)}, kNow); };
  CHECK_EQ(ask({{"flight", "AA549"}, {"date", "2026-12-26"}, {"wait", "1"}}).body, "{\"pending\":true}");
  const auto old = ask({{"flight", "AA549"}, {"date", "2026-12-26"}});
  CHECK(old.status == 503 && has(old.body, "error"));
}

void previews() {
  Device d;
  for (int i = 0; i < kScreenCount; i++) {
    if (!infoFor(static_cast<Screen>(i)).optional) continue;
    const auto r = d.get("/api/preview", {{"screen", infoFor(static_cast<Screen>(i)).id}});
    CHECK_EQ(r.body.size(), Canvas::kBytes);
    CHECK(r.body.find_first_not_of('\0') != std::string::npos);
  }
}

void savedForLater() {
  Device d;
  CHECK(has(d.get("/api/lookup", {{"flight", "SQ21"}, {"date", "2027-01-05"}}).body, "\"tooEarly\":true"));
  d.post("/api/flights", {{"person", "Mum"}, {"flight", "SQ21"}, {"date", "2027-01-05"}, {"key", ""}});
  d.post("/api/flights", {{"person", "Dad"}, {"flight", "WN1204"}, {"date", "2027-01-05"}, {"key", ""}});
  CHECK(has(d.get("/api/state").body, "\"phase\":\"WAITING\""));
  Canvas c;
  d.app.frame(d.now, .1, c);  // nothing to track yet, and no crash
  d.now += 9 * 86400;
  d.app.frame(d.now, .1, c);
  CHECK_EQ(d.app.entries()[0].flight.dest, "SIN");
  CHECK(d.app.entries()[1].key.empty() && d.app.entries()[1].choose);  // two flights share the number
}

void settings() {
  Device d;
  d.track("Maya", "AS386");
  d.post("/api/settings", {{"slide", "8"}, {"plane", "15"}, {"radius", "25"}, {"screen", "map"}, {"on", "0"}});
  CHECK_EQ(d.app.input().settings.slideSeconds, 8);
  CHECK_EQ(d.app.input().settings.planeSeconds, 15);
  CHECK_EQ(d.app.input().settings.overheadRadiusMi, 25);
  CHECK(!d.app.input().settings.enabled(Screen::Map));
  CHECK_EQ(d.app.brightness(), .8);
  d.post("/api/settings", {{"night", "1"}, {"nightFrom", "13"}, {"nightTo", "14"}, {"nightBrightness", "10"}, {"utcOffset", "-300"}});
  CHECK_EQ(d.app.brightness(), .1);  // it is 1:17 pm

  CHECK_EQ(d.get("/api/nothing").status, 404);

  // The key goes in and never comes back out.
  CHECK(!has(d.post("/api/settings", {{"key", "SECRET123"}}).body, "SECRET123"));
}

// One of the things asked for is wrong, so none of it happens.
void allOrNothing() {
  Device d;
  CHECK_EQ(d.post("/api/settings", {{"brightness", "35"}, {"key", "not a key!"}}).status, 400);
  CHECK_EQ(d.app.brightness(), .8);
  CHECK_EQ(d.post("/api/settings", {{"slide", "9"}, {"home", "Nowhere"}, {"lat", "91"}, {"lon", "0"}}).status, 400);
  CHECK_EQ(d.post("/api/settings", {{"slide", "9"}, {"screen", "alert"}}).status, 400);  // not one that can be turned off
  CHECK_EQ(d.app.input().settings.slideSeconds, Settings{}.slideSeconds);
}

void startingOver() {
  Device d;
  for (const NumberSetting& n : kNumberSettings) d.post("/api/settings", {{n.name, std::to_string(n.low)}});
  d.post("/api/settings", {{"screen", "map"}, {"on", "0"}});
  for (const NumberSetting& n : kNumberSettings) CHECK_EQ(d.app.input().settings.*n.value, n.low);
  d.app.startSetup("12345678");
  for (const NumberSetting& n : kNumberSettings) CHECK_EQ(d.app.input().settings.*n.value, Settings{}.*n.value);
  CHECK(d.app.input().settings.enabled(Screen::Map));
}

// The hours are the ones on the clock at home, whatever the phone said in winter.
void dimsBySummerTime() {
  Device d;
  Canvas c;
  d.post("/api/settings", {{"home", "Hoboken"}, {"lat", "40.744"}, {"lon", "-74.032"}, {"utcOffset", "-300"}});
  d.post("/api/settings", {{"night", "1"}, {"nightFrom", "22"}, {"nightTo", "7"}, {"nightBrightness", "10"}});
  d.app.frame(1815445800, .1, c);  // 12 July 2027, 10:30 pm in Hoboken
  CHECK_EQ(d.app.brightness(), .1);
  d.app.frame(1815445800 - 3600, .1, c);
  CHECK_EQ(d.app.brightness(), .8);
}

void undoing() {
  Device d;
  for (int i = 0; i < 12; i++) CHECK_EQ(d.track("P" + std::to_string(i), "UA2834").status, 200);
  CHECK_EQ(d.track("Extra", "UA2834").status, 400);
  d.post("/api/flight", {{"id", "1"}, {"remove", "1"}});
  CHECK_EQ(d.track("Extra", "UA2834").status, 200);
  CHECK_EQ(d.post("/api/undo", {}).status, 409);  // its place has been taken
  CHECK_EQ(d.app.entries().size(), size_t{12});
  d.post("/api/flight", {{"id", "2"}, {"remove", "1"}});
  d.track("P1", "UA2834");
  CHECK_EQ(d.post("/api/undo", {}).status, 409);  // already added again
}

void otherWebsites() {
  Device d;
  const auto from = [&](const char* method, const char* host, const char* origin) {
    return d.app.handle({method, method == std::string("GET") ? "/api/state" : "/api/settings", {{"brightness", "50"}}, host, origin}, d.now).status;
  };
  CHECK_EQ(from("POST", "skysill.local", "http://skysill.local"), 200);
  CHECK_EQ(from("POST", "192.168.1.20", "http://192.168.1.20"), 200);
  CHECK_EQ(from("POST", "localhost:8032", "http://localhost:8032"), 200);
  CHECK_EQ(from("GET", "skysill.local", ""), 200);
  CHECK_EQ(from("POST", "skysill.local", "https://example.com"), 403);
  CHECK_EQ(from("POST", "skysill.local", "null"), 403);
  CHECK_EQ(from("POST", "example.com", "http://example.com"), 403);  // their name, made to lead here
  CHECK_EQ(from("GET", "example.com", ""), 403);
}

// Wi-Fi is often a few seconds behind the display itself.
void triesAgainSoon() {
  FakeWeb web;
  SampleSource source;
  App app(source, &web);
  app.setKey("sample");
  Canvas c;
  app.add("LEAH", source.lookup("UA2834", "2026-12-26", kNow).matches[0], "2026-12-26", false, kNow);
  CHECK_EQ(web.count("airline_logos"), 1);
  web.asked[0].second(0, "");
  app.frame(kNow + 20, .1, c);
  CHECK_EQ(web.count("airline_logos"), 1);
  app.frame(kNow + 31, .1, c);
  CHECK_EQ(web.count("airline_logos"), 2);
  web.asked[1].second(500, "");  // it is there, but has nothing for us
  app.frame(kNow + 300, .1, c);
  CHECK_EQ(web.count("airline_logos"), 2);
  app.startSetup("12345678");  // and a fresh start asks afresh
  app.add("LEAH", source.lookup("UA2834", "2026-12-26", kNow).matches[0], "2026-12-26", false, kNow + 300);
  CHECK_EQ(web.count("airline_logos"), 3);
}

void firstTime() {
  Device d;
  d.app.startSetup("48291730");
  CHECK(has(d.get("/api/state").body, "\"setup\":\"wifi\""));
  CHECK(!has(d.post("/api/wifi", {{"ssid", "Home"}, {"password", "hunter2"}}).body, "hunter2"));
  CHECK(has(d.get("/api/state").body, "\"setup\":\"connecting\""));
  CHECK_EQ(d.app.wifiPassword(), "hunter2");
  d.app.wifiResult(false);
  CHECK(has(d.get("/api/state").body, "\"wifiFailed\":true"));
  d.post("/api/wifi", {{"ssid", "Home"}, {"password", "hunter3"}});
  d.app.wifiResult(true);
  CHECK(d.app.wifiPassword().empty());
  CHECK(has(d.get("/api/state").body, "\"setup\":\"connected\""));
  Canvas c;
  d.app.frame(d.now, .1, c);
  CHECK(has(d.post("/api/settings", {{"home", "Hoboken"}, {"lat", "40.744"}, {"lon", "-74.032"}}).body, "\"setup\":\"done\""));
}

// Moving to another network, or a new password at home. Nothing is forgotten.
void anotherNetwork() {
  Device d;
  d.post("/api/settings", {{"home", "Hoboken"}, {"lat", "40.744"}, {"lon", "-74.032"}});
  d.track("Leah", "UA2834");
  d.post("/api/wifi", {{"ssid", "Cafe"}, {"password", "wrong"}});
  CHECK_EQ(d.app.wifiName(), "Cafe");
  d.app.wifiResult(false);  // so it goes back to the one it was on
  CHECK(d.app.setup() == Setup::Done);
  CHECK_EQ(d.app.wifiName(), "Home");
  CHECK(has(d.get("/api/state").body, "\"wifiFailed\":true,\"wifiTried\":\"Cafe\""));
  d.post("/api/wifi", {{"ssid", "Cafe"}, {"password", "right"}});
  d.app.wifiResult(true);
  CHECK(d.app.setup() == Setup::Done);
  CHECK_EQ(d.app.wifiName(), "Cafe");

  d.app.askForWifi("48291730");  // the page is out of reach
  CHECK(d.app.setup() == Setup::NeedsWifi);
  d.post("/api/wifi", {{"ssid", "Cafe"}, {"password", "typo"}});
  d.app.wifiResult(false);
  CHECK(d.app.setup() == Setup::NeedsWifi);
  d.post("/api/wifi", {{"ssid", "Cafe"}, {"password", "newer"}});
  d.app.wifiResult(true);
  CHECK(d.app.setup() == Setup::Done);
  CHECK_EQ(d.app.entries().size(), size_t{1});
}
}  // namespace

int main() {
  addAndRemove();
  pickup();
  savedForLater();
  settings();
  allOrNothing();
  startingOver();
  dimsBySummerTime();
  undoing();
  otherWebsites();
  triesAgainSoon();
  firstTime();
  anotherNetwork();
  logosFromTheWeb();
  withoutKey();
  stillLooking();
  previews();
  std::cout << "app: " << (failures ? "FAILED" : "all passed") << "\n";
  return failures != 0;
}
