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
      {"follow_route", [](Canvas& c) { drawFollowing(c, followed(true, false), 3); }},
      {"follow_no_route", [](Canvas& c) { drawFollowing(c, followed(false, false), 0); }},
      {"follow_lost", [](Canvas& c) { drawFollowing(c, followed(false, true), 0); }},
      {"radar_quiet", [](Canvas& c) { drawOverhead(c, {}, 0, 10, 2); }},
      {"radar_waiting", [](Canvas& c) { drawOverhead(c, {}, 0, 10, 2, false); }},
      {"radar_no_route", [](Canvas& c) { drawOverhead(c, {{"N401FN", "C172", "", "", 2400, 3.3, 200}}, 0, 10, 2); }},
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
