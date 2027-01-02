// Holds drawings to pictures of our own, in test/pictures. The other picture
// tests compare with the designs; this one is for drawings that have none, and
// it is the easy way to cover a new one: add a line to cases(), look at what
// `make approve` draws, and commit it.
// Usage: test_pictures <pictures folder> <folder for mismatches> [approve]
#include <functional>
#include <map>

#include "app.h"
#include "check.h"
#include "fixtures/people.h"
#include "flights/follow.h"
#include "menu.h"
#include "picture.h"
#include "screens.h"
#include "sky/station.h"

namespace {
using Draw = std::function<void(Canvas&)>;

FlightView view(int who, const std::function<void(TrackedFlight&)>& change = {}, double p = .55) {
  TrackedFlight f = fixtures::observe(fixtures::stories(p)[who], fixtures::timeAt(p));
  if (change) change(f);
  return makeView(f, fixtures::timeAt(p));
}

FollowedPlane followed(bool route, bool lost) {
  FollowedPlane p;
  p.flight = view(1);
  p.hasRoute = route, p.lost = lost, p.distanceMi = 1234;
  return p;
}

OverheadPlane heard(const char* name, const char* type, const char* radio, bool heavy) {
  OverheadPlane p{name, type, "LHR", "JFK", 6200, 4.1, 70};
  p.radio = radio, p.heavy = heavy;
  return p;
}

// Eight short flights, and Maya's is the sixth.
FlightView busyDay(double place) {
  static const char* const stops[] = {"OGG", "HNL", "LIH", "HNL", "KOA", "HNL", "OGG", "ITO", "HNL"};
  PlaneDay day = {"N491HA", {}};
  for (int i = 0; i < 8; i++) {
    PlaneLeg l;
    l.from = stops[i], l.to = stops[i + 1], l.offMinute = 360 + i * 75, l.onMinute = l.offMinute + 40, l.miles = 120, l.lateMin = i == 4 ? 12 : 0;
    l.left = i < place, l.landed = i + 1 <= place;
    day.legs.push_back(l);
  }
  FlightView v = view(1);
  v.origin = "HNL", v.dest = "OGG", v.dayPlace = place;
  v.day = std::make_shared<PlaneDay>(day);
  return v;
}

void station(Canvas& c, const Orbit* orbit) {
  struct Nobody : ModeHost {
    Tracked tracked(const OverheadPlane&) const override { return Tracked::No; }
    bool follow(const OverheadPlane&) override { return true; }
    void stopFollowing(const OverheadPlane&) override {}
  } nobody;
  Random random;
  const Forecast forecast;
  const Utc now = fixtures::timeAt(.4);
  const ModeContext in = {random, nobody, now, now, 0, {}, true, 10, {}, {}, forecast, {40.71, -74.01, true}, orbit};
  StationMode s;
  s.open(0, in), s.step(.5, in), s.draw(c, in);
}

// Setup, as the device shows it.
void setup(Canvas& c, const std::function<void(App&)>& then) {
  struct Nothing : FlightSource {
    LookupResult lookup(const std::string&, const std::string&, Utc, bool) override { return {}; }
    void setKey(const std::string&) override {}
    void refresh(const std::string&, TrackedFlight&, Utc) override {}
    PlaneSighting sight(const std::string&, Utc) override { return {}; }
    Overhead overhead(double, double, double, bool, Utc) override { return {}; }
  } nothing;
  App app(nothing);
  app.startSetup("48291730");
  then(app);
  app.frame(fixtures::timeAt(.4), .1, c);
}

std::map<std::string, Draw> cases() {
  std::map<std::string, Draw> all = {
      {"alert_cancelled", [](Canvas& c) { drawAlert(c, view(1, [](TrackedFlight& f) { f.cancelled = true; })); }},
      {"alert_diverted", [](Canvas& c) { drawAlert(c, view(0, [](TrackedFlight& f) { f.diverted = true, f.divertedTo = "PHL"; })); }},
      {"alert_diverted_unknown", [](Canvas& c) { drawAlert(c, view(2, [](TrackedFlight& f) { f.diverted = true; })); }},
      {"alert_dismiss", [](Canvas& c) { drawAlert(c, view(1, [](TrackedFlight& f) { f.cancelled = true; }), 4.5); }},
      {"picked_flight", [](Canvas& c) { FlightView v = view(1); v.person = ""; drawFlight(c, v, 0); }},
      {"picked_everyone", [](Canvas& c) { FlightView all[] = {view(0), view(1), view(2)}; all[1].person = all[2].person = ""; drawEveryone(c, all, 3); }},
      {"follow_route", [](Canvas& c) { drawFollowing(c, followed(true, false), 3); }},
      {"follow_no_route", [](Canvas& c) { drawFollowing(c, followed(false, false), 0); }},
      {"follow_lost", [](Canvas& c) { drawFollowing(c, followed(false, true), 0); }},
      {"radar_quiet", [](Canvas& c) { drawOverhead(c, {}, 0, 10, 2); }},
      {"radar_waiting", [](Canvas& c) { drawOverhead(c, {}, 0, 10, 2, false); }},
      {"radar_no_route", [](Canvas& c) { drawOverhead(c, {{"N401FN", "C172", "", "", 2400, 3.3, 200}}, 0, 10, 2); }},
      {"radar_radio", [](Canvas& c) { drawOverhead(c, {heard("BA117", "777-200", "SPEEDBIRD 117", false)}, 0, 10, 4); }},
      {"radar_radio_heavy", [](Canvas& c) { drawOverhead(c, {heard("5Y8102", "747-8", "GIANT 8102", true)}, 0, 10, 4); }},
      {"radar_radio_no_room", [](Canvas& c) { drawOverhead(c, {heard("CA981", "777-300ER", "AIR CHINA 981", true)}, 0, 10, 4); }},
      {"cockpit_turning", [](Canvas& c) { drawCockpit(c, {310, 11460, 7, 20, 358, .8f}); }},
      {"cockpit_landing", [](Canvas& c) { drawCockpit(c, {138, 420, 1.5f, -4, 224, -.3f}); }},
      {"day_busy", [](Canvas& c) { drawDay(c, busyDay(4.3), 0); }},
      {"day_mine", [](Canvas& c) { drawDay(c, busyDay(5.5), 3); }},
      {"day_waiting", [](Canvas& c) { drawDay(c, busyDay(5), 0); }},
      {"station_no_orbit", [](Canvas& c) { station(c, nullptr); }},
      {"station_old_orbit", [](Canvas& c) { static const Orbit old = {1, 15.5}; station(c, &old); }},
      {"name_automatic", [](Canvas& c) { drawFlight(c, view(0), 0), drawScreenName(c, "AUTOMATIC", 1, 5, true); }},
      {"name_held", [](Canvas& c) { drawFlight(c, view(0), 0), drawScreenName(c, "FLIGHT LEAH", 2, 5, false); }},
      {"name_many", [](Canvas& c) { drawScreenName(c, "FLIGHT DECK LEAH", 11, 24, false); }},
      {"brightness", [](Canvas& c) { drawFlight(c, view(0), 0), drawBrightness(c, 40); }},
      {"wipe", [](Canvas& c) { drawFlight(c, view(0), 0), drawWipe(c, .4); }},
      {"landed_ring", [](Canvas& c) { drawFlight(c, view(0, {}, 1.01), .7); }},
      {"logo", [](Canvas& c) {
         auto logo = std::make_shared<Logo>();
         for (int i = 0; i < 24 * 24; i++) (*logo)[i * 3] = static_cast<uint8_t>(i % 24 * 10), (*logo)[i * 3 + 2] = static_cast<uint8_t>(i / 24 * 10);
         drawFlight(c, view(0, [&](TrackedFlight& f) { f.logo = logo; }), 0);
       }},
      {"setup_scan", [](Canvas& c) { setup(c, [](App&) {}); }},
      {"setup_joining", [](Canvas& c) { setup(c, [](App& a) { a.handle({"POST", "/api/wifi", {{"ssid", "Home"}}}, 0); }); }},
      {"setup_again", [](Canvas& c) { setup(c, [](App& a) { a.handle({"POST", "/api/wifi", {{"ssid", "Home"}}}, 0), a.wifiResult(false); }); }},
      {"setup_finish", [](Canvas& c) { setup(c, [](App& a) { a.handle({"POST", "/api/wifi", {{"ssid", "Home"}}}, 0), a.wifiResult(true); }); }},
  };
  static const char* const shapes[] = {"narrow", "narrow_long", "narrow_short", "wide", "turboprop", "rear_jet", "jumbo_747", "a380"};
  for (int i = 0; i < 8; i++)
    all[std::string("aircraft_") + shapes[i]] = [i](Canvas& c) {
      FlightView v = view(0);
      v.shape = static_cast<AircraftShape>(i);
      drawAircraft(c, v, 1.25);
    };
  return all;
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  const std::string dir = argv[1], out = argv[2];
  const bool approve = argc > 3;
  int count = 0;
  for (const auto& [name, draw] : cases()) {
    Canvas c;
    draw(c);
    count++;
    const std::string path = dir + "/" + name + ".ppm";
    if (approve) {
      writePicture(path, c);
      writePng(out + "/" + name + ".png", c.data(), 8);
      continue;
    }
    const std::string want = readPicture(path);
    int most = want.empty() ? 255 : 0;
    for (size_t i = 0; i < want.size(); i++) most = std::max(most, std::abs(pixelsOf(want)[i] - c.data()[i]));
    if (most <= 1) continue;  // another computer may round a blend differently
    failures++;
    std::cerr << name << (want.empty() ? " has no picture yet. Run `make approve`.\n" : " has changed. If that is meant, run `make approve`.\n");
    if (!want.empty()) writeMismatch(out + "/" + name, c, want, "before");
  }
  std::cout << "pictures: " << count << (approve ? " written\n" : " drawings, ") << (approve ? "" : std::to_string(failures) + " changed\n");
  return failures != 0;
}
