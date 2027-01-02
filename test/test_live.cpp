// The live source, fed saved answers from the real services. FlightAware's are
// written from its published API description, not recorded.
#include <fstream>
#include <iterator>

#include "check.h"
#include "codes.h"
#include "dates.h"
#include "fake_web.h"
#include "live_source.h"
#include "storage.h"

namespace {
std::string file(const std::string& name) {
  std::ifstream f("test/fixtures/live/" + name, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

const Utc kNow = readTime("2026-12-31T07:30:00Z");  // 2:30 am in New York

struct Bench {
  FakeWeb web;
  MemoryStorage kept;
  LiveSource source{web, &kept};
  Utc now = kNow;
  LookupResult lookup(const std::string& number, const std::string& date) {
    for (int i = 0; i < 10; i++) {
      const auto r = source.lookup(number, date, now, true);
      if (r.status != LookupStatus::Pending) return r;
      web.deliver();
      now++;
    }
    return {LookupStatus::Pending, {}, ""};
  }
  TrackedFlight start(const LookupResult& r, size_t i = 0) {
    TrackedFlight f;
    f.callsign = r.matches.at(i).callsign, f.origin = r.matches[i].origin, f.dest = r.matches[i].dest;
    return f;
  }
  void run(const std::string& key, TrackedFlight& f, int seconds) {
    for (int i = 0; i < seconds; i += 5) {
      source.refresh(key, f, now);
      web.deliver();
      now += 5;
    }
    source.refresh(key, f, now);
  }
};

void names() {
  CHECK_EQ(radioName("BAW117"), "SPEEDBIRD 117");
  CHECK_EQ(radioName("BAW5CK"), "SPEEDBIRD 5CK");
  CHECK_EQ(radioName("DAL0042"), "DELTA 42");
  CHECK_EQ(radioName("N509CQ") + radioName("ZZZ12") + radioName(""), "");
  CHECK(isHeavy("B772") && isHeavy("A388") && !isHeavy("B39M") && !isHeavy("") && !isHeavy("B77"));
  CHECK_EQ(flightNumberOf("UAL2834"), "UA2834");
  CHECK_EQ(flightNumberOf("AMX025"), "AM25");
  CHECK_EQ(flightNumberOf("EZY53RA"), "EZY53RA");
  CHECK_EQ(flightNumberOf("N509CQ"), "N509CQ");
  CHECK_EQ(callsignOf("UA2834"), "UAL2834");
  CHECK_EQ(callsignOf("B6714"), "JBU714");
  CHECK_EQ(callsignOf("SKW3228"), "SKW3228");
  CHECK_EQ(callsignOf("ZZ12"), "");
  CHECK_EQ(airlineOf("UAL2834"), "UA");
  CHECK_EQ(airlineOf("B6402"), "B6");
  CHECK_EQ(airlineOf("N401FN"), "");  // a registration
  CHECK_EQ(aircraftName("B39M"), "737 MAX 9");
  CHECK_EQ(aircraftName("ZZZZ"), "ZZZZ");
  CHECK(aircraftShape("B738") == AircraftShape::Narrow);
  CHECK(aircraftShape("A21N") == AircraftShape::NarrowLong);
  CHECK(aircraftShape("E75L") == AircraftShape::NarrowShort);
  CHECK(aircraftShape("B77W") == AircraftShape::Wide);
  CHECK(aircraftShape("AT76") == AircraftShape::Turboprop);
  CHECK(aircraftShape("CRJ9") == AircraftShape::RearJet);
  CHECK(aircraftShape("B748") == AircraftShape::Jumbo747);
  CHECK(aircraftShape("A388") == AircraftShape::A380);
  for (const char* unknown : {"", " ", "ZZZZ", "A3"}) CHECK(aircraftShape(unknown) == AircraftShape::Narrow);
  CHECK_EQ(writeTime(readTime("2028-02-29T23:59:58Z")), "2028-02-29T23:59:58Z");
  CHECK_EQ(readTime("soon"), Utc{0});
}

// Planes over Hoboken on 31 December 2026. Most of the 32 were parked.
void overhead() {
  Bench b;
  b.web.answers["dist/"] = {200, file("area_v3.json")};
  b.web.answers["CMP815"] = {200, route("JFK", "PTY")};
  CHECK(!b.source.overhead(40.744, -74.032, 45, true, b.now).known);  // nothing yet
  CHECK_EQ(b.web.count("lat/40.74/lon/-74.03/dist/"), 1);             // no more exact than needed
  b.web.deliver();
  auto up = b.source.overhead(40.744, -74.032, 45, true, b.now);
  b.web.deliver();
  up = b.source.overhead(40.744, -74.032, 45, true, b.now);
  CHECK(up.known);
  CHECK_EQ(up.planes.size(), size_t{3});
  CHECK_EQ(up.planes.at(0).name, "CM815");  // nearest first, in miles
  CHECK(up.planes[0].distanceMi > 11 && up.planes[0].distanceMi < 13.5);
  CHECK_EQ(up.planes[0].origin + up.planes[0].dest, "JFKPTY");
  CHECK(up.planes[1].origin.empty());

  // It is climbing away from JFK, so a list that has it arriving there is wrong.
  Position climbing;
  climbing.lat = 40.6436, climbing.lon = -73.831, climbing.altFt = 1350, climbing.climbFpm = 1152, climbing.heading = 243;
  Leg out, in;
  CHECK(findAirport("JFK", out.from) && findAirport("PTY", out.to));
  in.from = out.to, in.to = out.from;
  CHECK(fits(out, climbing) && !fits(in, climbing));

  // A new range asks again right away. Until the answer comes it keeps the
  // planes it has, except those now outside it.
  const int asked = b.web.count("dist/");
  up = b.source.overhead(40.744, -74.032, 20, true, b.now);
  CHECK_EQ(b.web.count("dist/"), asked + 1);
  CHECK(up.known);
  CHECK_EQ(up.planes.size(), size_t{2});
  b.source.overhead(40.744, -74.032, 5, true, b.now);
  b.web.deliver();
  up = b.source.overhead(40.744, -74.032, 5, true, b.now);
  CHECK(up.known && up.planes.empty());

  // Every ten seconds, not every frame. Errors slow it down, and old news expires.
  const int before = b.web.count("dist/");
  for (int i = 0; i < 300; i++) b.source.overhead(40.744, -74.032, 5, true, b.now);
  CHECK_EQ(b.web.count("dist/"), before);
  b.web.answers["dist/"] = {429, "slow down"};
  for (int i = 0; i < 600; i++, b.now++) up = b.source.overhead(40.744, -74.032, 5, true, b.now), b.web.deliver();
  CHECK(!up.known);
  CHECK(b.web.count("dist/") - before < 10);
  CHECK(!b.source.overhead(40.744, -74.032, 5, false, b.now + 9999).known);
  CHECK(!b.source.overhead(34, -118, 5, true, b.now).known);  // moved house
}

// Every plane in range is listed. Routes come a couple at a time, nearest first,
// so that looking up a flight never waits behind a sky full of them.
void busySky() {
  Bench b;
  std::string all;
  for (int i = 0; i < 40; i++) {
    char s[200];
    std::snprintf(s, sizeof s, R"(%s{"flight":"UAL%d","alt_baro":30000,"gs":450,"track":90,"lat":%f,"lon":-74.03})", i ? "," : "", 100 + i, 40.75 + i * .01);
    all += s;
  }
  b.web.answers["dist/"] = {200, "{\"ac\":[" + all + "]}"};
  b.source.overhead(40.744, -74.032, 50, true, b.now);
  b.web.deliver();
  CHECK_EQ(b.source.overhead(40.744, -74.032, 50, true, b.now).planes.size(), size_t{40});
  CHECK_EQ(b.web.open.size(), size_t{2});
  CHECK(has(b.web.open.at(0).url, "UAL100"));
  size_t most = 0;
  for (int i = 0; i < 100; i++) {
    b.web.deliver();
    b.source.overhead(40.744, -74.032, 50, true, b.now);
    most = std::max(most, b.web.open.size());
  }
  CHECK(most <= 4);
  CHECK_EQ(b.web.count("vrs-standing-data"), 40);
}

// AAL2027 on approach to O'Hare. One free list has the right route and one does not.
void wrongRoutes() {
  Bench b;
  b.web.answers["v2/callsign/AAL2027"] = {200, file("aal2027_adsbfi.json")};
  b.web.answers["adsbdb.com"] = {200, file("aal2027_adsbdb.json")};
  auto r = b.lookup("AA2027", "2026-12-31");
  CHECK(r.status == LookupStatus::NotFound);
  CHECK(has(r.note, "don’t know where"));

  Bench c;
  c.web.answers = b.web.answers;
  c.web.answers["vrs-standing-data"] = {200, file("aal2027_adsblol.json")};
  r = c.lookup("AA2027", "2026-12-31");
  CHECK(r.status == LookupStatus::Found);
  CHECK_EQ(r.matches.at(0).origin + r.matches.at(0).dest, "PHXORD");
  CHECK_EQ(c.web.count("adsbdb"), 0);  // no need to ask

  CHECK_EQ(c.lookup("ZZ12", "2026-12-31").matches.size(), size_t{0});
  CHECK(!c.lookup("ZZ12", "2027-01-02").note.empty());
}

// UA1149 left San Francisco at 7:10 pm on the 30th.
void fromCruiseToLanding() {
  Bench b;
  b.web.answers["vrs-standing-data"] = {200, route("SFO", "EWR")};
  b.web.answers["v2/callsign/UAL1149"] = {200, plane("UAL1149", 41.83, -88.34, 37000, 470, 86, 0)};
  // At 2:30 am, "today" could mean the one in the air or tonight's.
  const auto r = b.lookup("UA1149", "2026-12-31");
  CHECK_EQ(r.matches.size(), size_t{2});
  CHECK(r.matches.at(0).inAir && !r.matches.at(1).inAir);
  CHECK_EQ(r.matches.at(0).date, "2026-12-30");
  CHECK_EQ(r.matches.at(0).destZone, "America/New_York");

  TrackedFlight tonight = b.start(r, 1), f = b.start(r, 0);
  b.run(r.matches[1].key, tonight, 120);
  CHECK_EQ(tonight.actDep, Utc{0});  // still waiting for its own day
  b.run(r.matches[0].key, f, 60);
  FlightView v = makeView(f, b.now);
  CHECK(v.airborne() && !v.estimated && !v.stale);
  CHECK(v.minutesLeft > 80 && v.minutesLeft < 115);
  CHECK_EQ(f.type, "757-200");
  CHECK(v.shape == AircraftShape::NarrowLong);
  CHECK_EQ(f.schedArr, Utc{0});

  // Nobody hears it for a while: keep counting down, and say the height is a guess.
  b.web.answers["v2/callsign/UAL1149"] = {200, R"({"ac":[]})"};
  const Utc arrival = f.estArr;
  b.run(r.matches[0].key, f, 1200);
  v = makeView(f, b.now);
  CHECK(v.airborne() && v.estimated && v.stale);
  CHECK_EQ(f.estArr, arrival);

  b.now = arrival - 120;
  b.web.answers["v2/callsign/UAL1149"] = {200, plane("UAL1149", 40.75, -74.15, 1500, 150, 210, -700)};
  b.run(r.matches[0].key, f, 60);
  CHECK(makeView(f, b.now).minutesLeft <= 4);
  // The last stretch is often out of range, so a plane that was about to land did.
  b.web.answers["v2/callsign/UAL1149"] = {200, R"({"ac":[]})"};
  b.run(r.matches[0].key, f, 700);
  CHECK(makeView(f, b.now).landed());
  const int asked = b.web.count("callsign/UAL1149");
  b.source.refresh(r.matches[0].key, f, b.now + 3600);
  CHECK_EQ(b.web.count("callsign/UAL1149"), asked);  // done with it
}

// A plane picked from the radar, followed wherever it goes.
void sightings() {
  Bench b;
  b.source.setKey("secret");  // and the key is never spent on it
  b.web.answers["vrs-standing-data"] = {200, route("SFO", "EWR")};
  b.web.answers["v2/callsign/UAL1149"] = {200, plane("UAL1149", 41.83, -88.34, 37000, 470, 86, 0)};
  const auto see = [&](const char* callsign, int seconds) {
    for (int i = 0; i < seconds; i++, b.now++) b.source.sight(callsign, b.now), b.web.deliver();
    return b.source.sight(callsign, b.now);
  };
  CHECK(!b.source.sight("UAL1149", b.now).airborne);  // no answer yet
  PlaneSighting s = see("UAL1149", 60);
  CHECK(s.airborne && s.at > kNow);
  CHECK_EQ(s.match.origin + s.match.dest, "SFOEWR");
  CHECK_EQ(s.match.flightNo, "UA1149");
  CHECK(has(s.match.key, "|2026-12-30|"));  // it left San Francisco yesterday
  CHECK(s.tookOff < b.now - 3 * 3600 && s.lands > b.now + 80 * 60 && s.lands < b.now + 115 * 60);
  CHECK_EQ(s.altFt, 37000.0);
  CHECK(b.web.count("v2/callsign/UAL1149") <= 4);  // about every 30 seconds
  CHECK_EQ(b.web.count("aeroapi"), 0);

  // Out of range: it says when it was last heard.
  const Utc heard = s.at;
  b.web.answers["v2/callsign/UAL1149"] = {200, R"({"ac":[]})"};
  s = see("UAL1149", 120);
  CHECK(!s.airborne && s.at >= heard && s.at < b.now - 60);

  // Picked from the radar, it is known at once, even if the service then falls silent.
  {
    Bench r;
    r.web.answers["vrs-standing-data"] = {200, route("SFO", "EWR")};
    r.web.answers["v3/lat"] = {200, plane("UAL1149", 41.83, -88.34, 37000, 470, 86, 0)};
    r.web.answers["v2/callsign"] = {429, ""};
    for (int i = 0; i < 5; i++, r.now++) r.source.overhead(41.8, -88.3, 20, true, r.now), r.web.deliver();
    const PlaneSighting now = r.source.sight("UAL1149", r.now);
    CHECK(now.airborne && now.at > kNow - 1 && now.match.origin + now.match.dest == "SFOEWR");
    CHECK_EQ(r.web.count("v2/callsign"), 0);
  }

  // A private plane sends its registration. There is no route to look up.
  b.web.answers["v2/callsign/N12114"] = {200, plane("N12114", 40.8, -74.1, 2500, 110, 20, 0)};
  const int routes = b.web.count("vrs-standing-data");
  s = see("N12114", 60);
  CHECK(s.airborne && s.match.key.empty() && !s.lands);
  CHECK_EQ(b.web.count("vrs-standing-data"), routes);
}

// Added a day ahead with a stale route; the plane turns out to fly another.
void routeCorrectedInTheAir() {
  Bench b;
  b.web.answers["vrs-standing-data"] = {200, route("GUM", "SFO")};
  b.web.answers["adsbdb.com"] = {200, R"({"response":{"flightroute":{"origin":{"iata_code":"PHX"},"destination":{"iata_code":"EWR"}}}})"};
  b.now = readTime("2026-12-30T18:00:00Z") - 86400;
  const auto r = b.lookup("UA2834", "2026-12-31");
  CHECK_EQ(r.matches.at(0).origin, "GUM");
  TrackedFlight f = b.start(r);
  b.now = readTime("2026-12-31T18:30:00Z");
  b.web.answers["v2/callsign/UAL2834"] = {200, plane("UAL2834", 38.5, -95.0, 37000, 480, 70, 0)};
  b.run(r.matches[0].key, f, 120);
  CHECK_EQ(f.origin + f.dest, "PHXEWR");
  CHECK(makeView(f, b.now).airborne() && !f.offRoute);

  Bench c;  // and when no list fits, say so instead of guessing
  c.web.answers["vrs-standing-data"] = {200, route("GUM", "SFO")};
  c.now = readTime("2026-12-29T18:00:00Z");
  const auto q = c.lookup("UA2834", "2026-12-31");
  TrackedFlight g = c.start(q);
  c.now = b.now;
  c.web.answers["v2/callsign/UAL2834"] = b.web.answers["v2/callsign/UAL2834"];
  c.run(q.matches.at(0).key, g, 120);
  CHECK(g.offRoute && !g.actDep);
}

void withFlightAware() {
  Bench b;
  b.source.setKey("abc123");
  b.web.answers["aeroapi"] = {200, "{\"flights\":[" + schedule(R"(,"cancelled":false,"diverted":false)") + "]}"};
  const auto r = b.lookup("UA2834", "2026-12-31");
  CHECK_EQ(r.matches.size(), size_t{1});
  CHECK_EQ(r.matches.at(0).dep, readTime("2026-12-31T17:03:00Z"));
  CHECK_EQ(r.matches[0].arr, readTime("2026-12-31T21:30:00Z"));
  CHECK_EQ(b.web.count("flights/UAL2834?ident_type=designator&start=2026-12-30T10:00:00Z&end=2027-01-01T14:00:00Z"), 1);
  for (int i = 0; i < 100; i++) b.source.lookup("UA2834", "2026-12-31", b.now, true);
  CHECK_EQ(b.source.lookupsThisMonth(), 1);  // each one costs money

  TrackedFlight f = b.start(r);
  b.run(r.matches[0].key, f, 60);
  CHECK_EQ(f.gate + f.bags, "C1126");
  CHECK_EQ((f.estArr - f.schedArr) / 60, 35);  // late by gate times
  CHECK_EQ(f.estArr, readTime("2026-12-31T21:50:00Z"));
  CHECK(!makeView(f, b.now).airborne());
  CHECK_EQ(b.web.count("adsb.fi"), 0);  // ten hours early

  // In the air: height and speed come from adsb.fi.
  b.now = readTime("2026-12-31T19:30:00Z");
  b.web.answers["aeroapi"].second = "{\"flights\":[" + schedule(R"(,"actual_out":"2026-12-31T17:40:00Z","actual_off":"2026-12-31T17:58:00Z")") + "]}";
  b.web.answers["v2/callsign/UAL2834"] = {200, plane("UAL2834", 38.5, -95.0, 35000, 480, 70, 0)};
  b.run(r.matches[0].key, f, 1800);
  const FlightView v = makeView(f, b.now);
  CHECK(v.airborne() && !v.estimated && v.altFt == 35000);

  // Diverted: a second record with the same id has the new destination.
  b.web.answers["aeroapi"].second = "{\"flights\":[" + schedule(R"(,"actual_off":"2026-12-31T17:58:00Z","diverted":true)") + "," +
                                    schedule(R"(,"actual_off":"2026-12-31T17:58:00Z")", "PHL") + "]}";
  b.run(r.matches[0].key, f, 1200);
  CHECK(f.diverted && !f.cancelled);
  CHECK_EQ(f.divertedTo, "PHL");

  Bench c;
  c.source.setKey("abc123");
  c.web.answers["aeroapi"] = {200, "{\"flights\":[" + schedule(R"(,"cancelled":true)") + "]}"};
  const auto q = c.lookup("UA2834", "2026-12-31");
  TrackedFlight g = c.start(q);
  c.run(q.matches.at(0).key, g, 60);
  CHECK(g.cancelled);

  c.source.setKey("wrong");
  c.web.answers["aeroapi"] = {401, ""};
  CHECK(c.lookup("UA2834", "2026-12-31").status == LookupStatus::Failed);
  CHECK(has(c.source.keyProblem(), "accept this key"));
  CHECK(c.lookup("UA2834", "2027-01-20").status == LookupStatus::TooEarly);
}

// Everywhere the plane goes, with one cancelled flight and one diversion in it.
void wholeDayOfAPlane() {
  const auto leg = [](const char* id, const char* from, const char* fromZone, const char* to, const char* toZone, const char* off, const char* on, const std::string& more) {
    return std::string(R"({"fa_flight_id":")") + id + R"(","origin":{"code_iata":")" + from + R"(","timezone":")" + fromZone + R"("},"destination":{"code_iata":")" + to + R"(","timezone":")" + toZone +
           R"("},"scheduled_off":"2026-12-31T)" + off + R"(:00Z","scheduled_on":"2026-12-31T)" + on + R"(:00Z")" + more + "}";
  };
  const char *ny = "America/New_York", *phx = "America/Phoenix", *den = "America/Denver";
  Bench b;
  b.now = readTime("2026-12-31T19:30:00Z");
  CHECK(!b.source.day("N47434", b.now));  // not without a key
  CHECK(b.web.all.empty());
  b.source.setKey("abc123");
  b.web.answers["aeroapi"] = {200, "{\"flights\":[" +
      leg("e", "EWR", ny, "ORD", "America/Chicago", "23:00", "23:59", "") + "," +
      leg("d", "PHX", phx, "EWR", ny, "17:20", "21:20", R"(,"actual_off":"2026-12-31T17:30:00Z","estimated_on":"2026-12-31T21:50:00Z","scheduled_in":"2026-12-31T21:30:00Z","estimated_in":"2026-12-31T22:00:00Z")") + "," +
      leg("c", "DEN", den, "LAX", phx, "13:00", "15:00", R"(,"actual_off":"2026-12-31T13:00:00Z","diverted":true)") + "," +
      leg("c", "DEN", den, "PHX", phx, "13:00", "15:00", R"(,"actual_off":"2026-12-31T13:05:00Z","actual_on":"2026-12-31T15:00:00Z")") + "," +
      leg("b", "DEN", den, "SFO", phx, "12:00", "14:00", R"(,"cancelled":true)") + "," +
      leg("a", "EWR", ny, "DEN", den, "02:00", "05:30", R"(,"actual_off":"2026-12-31T02:00:00Z","actual_on":"2026-12-31T05:30:00Z")") + "]}"};
  CHECK(!b.source.day("N47434", b.now));
  b.web.deliver();
  const auto day = b.source.day("N47434", b.now);
  CHECK_EQ(b.web.count("flights/N47434?ident_type=registration&start=2026-12-30T23:30:00Z&end=2027-01-01T15:30:00Z"), 1);
  CHECK(day != nullptr);
  if (!day) return;
  CHECK_EQ(day->legs.size(), size_t{3});  // the one to Denver left the evening before
  CHECK_EQ(day->legs.at(0).from + day->legs[0].to + day->legs.at(1).from + day->legs[1].to + day->legs.at(2).to, "DENPHXPHXEWRORD");
  CHECK_EQ(day->legs[0].offMinute, 6 * 60 + 5);
  CHECK_EQ(day->legs[1].onMinute, 16 * 60 + 50);
  CHECK_EQ(day->legs[1].lateMin, 30);
  CHECK(day->legs[0].landed && day->legs[1].left && !day->legs[1].landed && !day->legs[2].left);
  CHECK(day->legs[1].miles > 2000 && day->legs[1].miles < 2250);
  const double place = placeIn(*day, b.now);
  CHECK(place > 1.4 && place < 1.55);
  CHECK_EQ(placeIn(*day, b.now + 86400), 1.98);  // nobody has said that it landed

  const int paid = b.source.lookupsThisMonth();
  for (int i = 0; i < 2 * 3600; i += 10) b.source.day("N47434", b.now + i), b.web.deliver();
  CHECK_EQ(b.source.lookupsThisMonth(), paid);
  LiveSource restarted(b.web, &b.kept);
  restarted.setKey("abc123");
  const auto kept = restarted.day("N47434", b.now + 600);
  CHECK(kept && kept->legs.size() == 3 && kept->legs[1].to == "EWR" && kept->legs[1].lateMin == 30 && kept->registration == "N47434");
  CHECK_EQ(restarted.lookupsThisMonth(), paid);

  // Flights come first when the month's allowance runs low.
  b.kept.write("lookups", std::to_string(2026 * 12 + 12) + " " + std::to_string(LiveSource::kDayCap));
  LiveSource low(b.web, &b.kept);
  low.setKey("abc123");
  low.day("N1", b.now);
  CHECK_EQ(low.lookupsThisMonth(), LiveSource::kDayCap);
}

// A whole trip, watched every few seconds, against the monthly allowance.
void staysWithinBudget() {
  Bench b;
  b.source.setKey("abc123");
  b.web.answers["aeroapi"] = {200, "{\"flights\":[" + schedule("") + "]}"};
  const auto r = b.lookup("UA2834", "2026-12-31");
  TrackedFlight f = b.start(r);
  b.run(r.matches.at(0).key, f, 11 * 3600);
  b.web.answers["aeroapi"].second = "{\"flights\":[" + schedule(R"(,"actual_off":"2026-12-31T17:58:00Z")") + "]}";
  b.run(r.matches[0].key, f, 4 * 3600);
  b.web.answers["aeroapi"].second = "{\"flights\":[" + schedule(R"(,"actual_off":"2026-12-31T17:58:00Z","actual_on":"2026-12-31T22:00:00Z")") + "]}";
  b.run(r.matches[0].key, f, 5 * 3600);
  CHECK(makeView(f, b.now).landed());
  CHECK(b.source.lookupsThisMonth() > 20);
  CHECK(b.source.lookupsThisMonth() <= 60);
  std::cout << "live: one trip took " << b.source.lookupsThisMonth() << " FlightAware lookups\n";
}

// Just after midnight on a clock that is hours away from what the longitude says.
void nearMidnight() {
  const auto flight = [](const char* id, const char* out) {
    return std::string(R"({"fa_flight_id":")") + id + R"(","ident_icao":"IBE6251","origin":{"code_iata":"MAD","timezone":"Europe/Madrid"},"destination":{"code_iata":"JFK","timezone":"America/New_York"},"scheduled_out":")" + out + "\"}";
  };
  Bench b;
  b.now = readTime("2026-07-09T12:00:00Z");
  b.source.setKey("abc123");
  b.web.answers["aeroapi"] = {200, "{\"flights\":[" + flight("eleventh", "2026-07-10T22:30:00Z") + "," + flight("tenth", "2026-07-09T22:30:00Z") + "]}"};
  const auto r = b.lookup("IB6251", "2026-07-10");  // 12:30 am in Madrid
  CHECK_EQ(r.matches.size(), size_t{1});
  CHECK_EQ(r.matches.at(0).key, "tenth");
}

// Only lookups that FlightAware answered count, and the count outlasts a restart.
void countsFairly() {
  Bench b;
  b.source.setKey("abc123");
  b.web.answers["aeroapi"] = {200, "{\"flights\":[" + schedule("") + "]}"};
  const auto r = b.lookup("UA2834", "2026-12-31");
  TrackedFlight f = b.start(r);
  b.run(r.matches.at(0).key, f, 60);
  const int paid = b.source.lookupsThisMonth();
  b.web.answers["aeroapi"] = {0, ""};  // the internet is down
  b.now = readTime("2026-12-31T16:30:00Z");
  b.run(r.matches[0].key, f, 3 * 3600);
  b.web.deliver();
  CHECK_EQ(b.source.lookupsThisMonth(), paid);

  b.web.answers["aeroapi"] = {401, ""};  // a key that does not work is not tried all day
  const int asked = b.web.count("aeroapi");
  b.source.setKey("typo");
  b.run(r.matches[0].key, f, 3 * 3600);
  b.web.deliver();
  CHECK(b.web.count("aeroapi") - asked <= 4);
  CHECK_EQ(b.source.lookupsThisMonth(), paid);
  CHECK(has(b.source.keyProblem(), "accept this key"));
  b.web.answers["aeroapi"] = {200, "{\"flights\":[" + schedule("") + "]}"};
  b.source.setKey("abc123");  // the right one works at once
  CHECK(b.source.keyProblem().empty());
  b.run(r.matches[0].key, f, 10);
  CHECK_EQ(b.source.lookupsThisMonth(), paid + 1);

  LiveSource restarted(b.web, &b.kept);
  CHECK_EQ(restarted.lookupsThisMonth(), paid + 1);
}

// Nobody saw it land. It must not be asked about for ever, or turn into the next
// day's flight with the same number.
void landingMissed() {
  Bench b;
  b.web.answers["vrs-standing-data"] = {200, route("SFO", "EWR")};
  b.web.answers["v2/callsign/UAL1149"] = {200, plane("UAL1149", 41.83, -88.34, 37000, 470, 86, 0)};
  const auto r = b.lookup("UA1149", "2026-12-30");
  TrackedFlight f = b.start(r);
  b.run(r.matches.at(0).key, f, 60);
  const Utc arrival = f.estArr;
  CHECK(f.actDep && !f.actArr);
  b.web.answers["v2/callsign/UAL1149"] = {200, R"({"ac":[]})"};
  b.run(r.matches[0].key, f, 6 * 3600);
  CHECK_EQ(f.actArr, arrival);  // as good a guess as any
  const int asked = b.web.count("callsign/UAL1149");
  b.now += 14 * 3600;
  b.web.answers["v2/callsign/UAL1149"] = {200, plane("UAL1149", 41.83, -88.34, 37000, 470, 86, 0)};
  b.run(r.matches[0].key, f, 3600);
  CHECK_EQ(f.actArr, arrival);
  CHECK_EQ(b.web.count("callsign/UAL1149"), asked);

  Bench c;  // the same with a schedule, where each question costs money
  c.source.setKey("abc123");
  c.web.answers["aeroapi"] = {200, "{\"flights\":[" + schedule(R"(,"actual_off":"2026-12-31T17:58:00Z")") + "]}"};
  c.now = readTime("2026-12-31T18:00:00Z");
  const auto q = c.lookup("UA2834", "2026-12-31");
  TrackedFlight g = c.start(q);
  c.run(q.matches.at(0).key, g, 7 * 3600);
  const int paid = c.source.lookupsThisMonth();
  for (int hour = 0; hour < 72; hour++) c.run(q.matches[0].key, g, 60), c.now += 3540;
  CHECK(c.source.lookupsThisMonth() - paid <= 8);
}

// One bad moment, with several questions already on their way.
void oneBlip() {
  Bench b;
  for (int i = 0; i < 5; i++) b.source.sight("UAL" + std::to_string(i), b.now);
  for (auto& a : b.web.open) a.done(503, "");
  b.web.open.clear();
  b.now += 20;
  b.source.sight("UAL9", b.now);
  CHECK_EQ(b.web.count("callsign/UAL9"), 1);  // asking again after 15 seconds, not after minutes
}

// Months of flights leave nothing behind.
void forgets() {
  Bench b;
  b.web.answers["vrs-standing-data"] = {200, route("SFO", "EWR")};
  for (int i = 0; i < 300; i++) {
    TrackedFlight f;
    f.callsign = "UAL" + std::to_string(i), f.origin = "SFO", f.dest = "EWR";
    b.run(f.callsign + "|2026-12-31|SFO-EWR", f, 10);
    b.now += 3600;
  }
  CHECK(b.source.remembered() < 120);
}
}  // namespace

int main() {
  names();
  overhead();
  busySky();
  wrongRoutes();
  fromCruiseToLanding();
  sightings();
  routeCorrectedInTheAir();
  withFlightAware();
  wholeDayOfAPlane();
  staysWithinBudget();
  nearMidnight();
  countsFairly();
  landingMissed();
  oneBlip();
  forgets();
  std::cout << "live: " << (failures ? "FAILED" : "all passed") << "\n";
  return failures != 0;
}
