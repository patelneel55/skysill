#include "live_source.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "../third_party/ArduinoJson.h"
#include "codes.h"
#include "dates.h"
#include "geo.h"
#include "timezone.h"

namespace {
constexpr int kPatience = 60;  // seconds until an unanswered request counts as lost
constexpr int kMinute = 60, kHour = 3600, kDay = 86400;
constexpr int kGiveUp = 3 * kHour;  // after the expected landing, like isActive()
constexpr size_t kMostPlanes = 100;  // only to bound memory
const char* const kAdsb = "https://opendata.adsb.fi/api/";
const char* const kAeroApi = "https://aeroapi.flightaware.com/aeroapi/flights/";

std::string text(JsonVariantConst v) { return v.is<const char*>() ? v.as<const char*>() : ""; }
Utc timeOf(JsonVariantConst v) { return readTime(text(v)); }
Utc either(Utc a, Utc b) { return a ? a : b; }

// Broadcast names come padded, and sometimes with stray symbols.
std::string plain(const std::string& s) {
  std::string out;
  for (const char c : s) if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) out += c;
  return out;
}

double milesTo(const Airport& a, const Position& p) { return milesBetween(p.lat, p.lon, a.lat, a.lon); }

// Seconds from UTC to the clock at the airport. Every airport has a time zone,
// but should one be missing its rule, its longitude gets within an hour or two.
int offsetAt(const Airport& a, Utc t) {
  const char* rule = zoneRule(a.zone);
  return rule ? utcOffset(rule, t) : static_cast<int>(a.lon / 15 * kHour);
}
Utc midnightAt(const std::string& date, const Airport& a) {
  const Utc day = readTime(date);
  return day - offsetAt(a, day - offsetAt(a, day));
}

int minutesSinceTakeoff(double miles) { return static_cast<int>(miles < 50 ? 1 + miles / 230 * 60 : 8 + miles * 1.04 / 460 * 60); }
int minutesToLanding(double miles, double mph) {
  return static_cast<int>(miles < 50 ? 2 + miles / 200 * 60 : 10 + miles * 1.04 / std::clamp(mph, 380.0, 650.0) * 60);
}

const Leg* bestFit(const std::vector<Leg>& legs, const Position& p) {
  const Leg* best = nullptr;
  double least = 0;
  for (const Leg& l : legs) {
    if (!fits(l, p)) continue;
    const double extra = milesTo(l.from, p) + milesTo(l.to, p) - milesBetween(l.from.lat, l.from.lon, l.to.lat, l.to.lon);
    if (!best || extra < least) best = &l, least = extra;
  }
  return best;
}

void addLeg(std::vector<Leg>& legs, const std::string& from, const std::string& to) {
  Leg l;
  if (from == to || !findAirport(from, l.from) || !findAirport(to, l.to)) return;
  for (const Leg& k : legs) if (k.from.code == from && k.to.code == to) return;
  legs.push_back(l);
}

void positionFields(JsonObject f) {
  for (const char* k : {"flight", "r", "t", "alt_baro", "gs", "lat", "lon", "track", "baro_rate", "category", "seen_pos"}) f[k] = true;
}

Position positionOf(JsonVariantConst a) {
  Position p;
  p.registration = text(a["r"]);
  p.type = text(a["t"]);
  if (!a["lat"].is<double>() || !a["lon"].is<double>() || (a["seen_pos"] | 0.0) > 60) return p;
  p.lat = a["lat"], p.lon = a["lon"];
  p.speedMph = (a["gs"] | 0.0) * 1.15078;
  p.climbFpm = a["baro_rate"] | 0.0;
  p.heading = a["track"] | -1.0;
  p.onGround = text(a["alt_baro"]) == "ground";
  if (!a["alt_baro"].is<double>()) return p;
  p.altFt = std::max(0.0, a["alt_baro"].as<double>());
  // Some parked planes report height 0 instead of "ground".
  p.onGround = p.speedMph < 45 && p.altFt < 1500;
  p.airborne = !p.onGround;
  return p;
}

// Private planes broadcast their registration, which no route list has.
bool isAirline(const std::string& callsign, const std::string& registration) {
  return callsign.size() > 3 && std::isalpha(static_cast<unsigned char>(callsign[1])) && std::isalpha(static_cast<unsigned char>(callsign[2])) && callsign != plain(registration);
}

FlightMatch matchFor(const std::string& flightNo, const std::string& callsign, const std::string& date, const Leg& l) {
  FlightMatch m;
  m.key = callsign + "|" + date + "|" + l.from.code + "-" + l.to.code;
  m.flightNo = flightNo, m.callsign = callsign;
  m.origin = l.from.code, m.dest = l.to.code;
  m.originZone = l.from.zone, m.destZone = l.to.zone;
  return m;
}
bool isFreeKey(const std::string& key) { return key.find('|') != std::string::npos; }

void scheduleFields(JsonObject f) {
  for (const char* k : {"fa_flight_id", "ident_icao", "atc_ident", "registration", "aircraft_type", "cancelled", "diverted", "gate_destination", "terminal_destination",
                        "baggage_claim", "scheduled_out", "estimated_out", "actual_out", "scheduled_off", "estimated_off", "actual_off", "scheduled_on",
                        "estimated_on", "actual_on", "scheduled_in", "estimated_in", "actual_in"}) f[k] = true;
  for (const char* end : {"origin", "destination"}) {
    f[end]["code_iata"] = true;
    f[end]["timezone"] = true;
  }
}

std::string callsignIn(JsonVariantConst f) {
  const std::string s = plain(text(f["atc_ident"]));
  return s.empty() ? plain(text(f["ident_icao"])) : s;
}

// People meet planes when they land, but tickets show the time at the gate. So
// arrivals are landings, and "late" compares gate times.
void readTimes(JsonVariantConst f, FlightStatus& t) {
  t.schedDep = either(timeOf(f["scheduled_out"]), timeOf(f["scheduled_off"]));
  t.estDep = either(timeOf(f["actual_out"]), either(either(timeOf(f["estimated_out"]), timeOf(f["estimated_off"])), t.schedDep));
  t.actDep = timeOf(f["actual_off"]);
  const Utc schedIn = timeOf(f["scheduled_in"]), estIn = either(either(timeOf(f["actual_in"]), timeOf(f["estimated_in"])), schedIn);
  t.actArr = timeOf(f["actual_on"]);
  t.estArr = either(t.actArr, either(either(timeOf(f["estimated_on"]), timeOf(f["scheduled_on"])), estIn));
  t.schedArr = schedIn ? t.estArr - (estIn - schedIn) : timeOf(f["scheduled_on"]);
}
int minuteOn(const std::string& zone, Utc t) {
  const char* rule = zoneRule(zone);
  return static_cast<int>((t + (rule ? utcOffset(rule, t) : 0)) % kDay / 60);
}

// The flights that leave on the same day as the one it is on, or is on next, by
// the clock where that one leaves. They come latest first.
std::shared_ptr<const PlaneDay> dayFrom(JsonArrayConst flights, const std::string& registration, Utc now) {
  struct Found {
    std::string id, zone;
    PlaneLeg leg;
  };
  std::vector<Found> all;
  for (JsonVariantConst f : flights) {
    if (f["cancelled"] | false) continue;
    Found n;
    n.id = text(f["fa_flight_id"]), n.zone = text(f["origin"]["timezone"]);
    PlaneLeg& l = n.leg;
    l.from = text(f["origin"]["code_iata"]), l.to = text(f["destination"]["code_iata"]);
    FlightStatus s;
    readTimes(f, s);
    l.off = either(s.actDep, either(either(timeOf(f["estimated_off"]), timeOf(f["scheduled_off"])), s.estDep));
    l.on = s.estArr;
    l.left = s.actDep, l.landed = s.actArr;
    if (l.from.empty() || l.to.empty() || !l.off || !l.on) continue;
    l.offMinute = minuteOn(n.zone, l.off), l.onMinute = minuteOn(text(f["destination"]["timezone"]), l.on);
    l.lateMin = s.schedArr ? static_cast<int>(std::lround((l.on - s.schedArr) / 60.0)) : 0;
    Airport a, b;
    if (findAirport(l.from, a) && findAirport(l.to, b)) l.miles = milesBetween(a.lat, a.lon, b.lat, b.lon);
    // A diverted flight comes twice: the plan, marked as diverted, and where it really goes.
    if (const auto same = std::find_if(all.begin(), all.end(), [&](const Found& o) { return o.id == n.id; }); same != all.end()) {
      if (!(f["diverted"] | false)) *same = n;
      continue;
    }
    all.push_back(n);
  }
  std::sort(all.begin(), all.end(), [](const Found& a, const Found& b) { return a.leg.off < b.leg.off; });
  const auto on = std::find_if(all.begin(), all.end(), [&](const Found& f) { return !f.leg.landed && f.leg.on > now - 2 * kHour; });
  if (all.empty()) return nullptr;
  const Found& anchor = on == all.end() ? all.back() : *on;
  const char* rule = zoneRule(anchor.zone);
  const auto dayOf = [&](Utc t) { return (t + (rule ? utcOffset(rule, t) : 0)) / kDay; };
  auto day = std::make_shared<PlaneDay>();
  day->registration = registration;
  for (const Found& f : all) if (dayOf(f.leg.off) == dayOf(anchor.leg.off)) day->legs.push_back(f.leg);
  return day;
}
// A line for each plane, and one for each of its flights.
std::string writeDays(const std::map<std::string, PaidDay>& days) {
  std::string out;
  for (const auto& [registration, d] : days) {
    char line[120];
    std::snprintf(line, sizeof line, "%.12s %lld\n", registration.c_str(), static_cast<long long>(d.asked));
    std::string one = line;
    for (const PlaneLeg& l : d.known ? d.known->legs : std::vector<PlaneLeg>{}) {
      std::snprintf(line, sizeof line, "- %.4s %.4s %lld %lld %d %d %d %d %d %d\n", l.from.c_str(), l.to.c_str(), static_cast<long long>(l.off), static_cast<long long>(l.on),
                    l.offMinute, l.onMinute, l.lateMin, static_cast<int>(l.miles), l.left, l.landed);
      one += line;
    }
    if (out.size() + one.size() < 3900) out += one;
  }
  return out;
}

std::map<std::string, PaidDay> readDays(const std::string& text) {
  std::map<std::string, PaidDay> out;
  PaidDay* day = nullptr;
  std::shared_ptr<PlaneDay> legs;
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find('\n', at), text.size());
    const std::string line = text.substr(at, end - at);
    at = end + 1;
    char a[16], b[16];
    long long off, on;
    int from, to, late, miles, left, landed;
    if (day && std::sscanf(line.c_str(), "- %15s %15s %lld %lld %d %d %d %d %d %d", a, b, &off, &on, &from, &to, &late, &miles, &left, &landed) == 10) {
      PlaneLeg l;
      l.from = a, l.to = b, l.off = off, l.on = on, l.offMinute = from, l.onMinute = to, l.lateMin = late, l.miles = miles, l.left = left, l.landed = landed;
      legs->legs.push_back(l);
      day->known = legs;
    } else if (std::sscanf(line.c_str(), "%15s %lld", a, &off) == 2 && a[0] != '-') {
      day = &out[a];
      day->asked = day->used = off;
      legs = std::make_shared<PlaneDay>();
      legs->registration = a;
    }
  }
  return out;
}
}  // namespace

bool fits(const Leg& l, const Position& p) {
  const double whole = milesBetween(l.from.lat, l.from.lon, l.to.lat, l.to.lon), flown = milesTo(l.from, p), left = milesTo(l.to, p);
  if (flown + left - whole > std::max(60.0, .15 * whole)) return false;
  if (std::min(flown, left) < 50) {  // turning to line up with a runway, so go by height instead
    if (p.altFt > 10000) return true;
    return flown < left ? p.climbFpm > -500 : p.climbFpm < 500;
  }
  if (p.heading < 0) return true;
  const double off = std::abs(std::remainder(p.heading - bearingTo(p.lat, p.lon, l.to.lat, l.to.lon), 360));
  return off < 75;
}

LiveSource::LiveSource(HttpClient& http, Storage* storage) : http_(http), storage_(storage) {
  if (!storage_) return;
  std::sscanf(storage_->read("lookups").c_str(), "%d %d", &paidMonth_, &paid_);
  days_ = readDays(storage_->read("days"));
}

void LiveSource::tick(Utc now) {
  clock_ = now;
  if (now < tidied_ || now - tidied_ >= kHour || routes_.size() > 3 * kMostPlanes) forgetOld();
}

// Flights that were removed, and planes that passed by long ago.
void LiveSource::forgetOld() {
  tidied_ = clock_;
  const auto drop = [](auto& all, const auto& isOld) {
    for (auto it = all.begin(); it != all.end();) it = isOld(it->second) ? all.erase(it) : std::next(it);
  };
  const int routesFor = routes_.size() > 3 * kMostPlanes ? kHour : 12 * kHour;
  drop(routes_, [&](const Routes& r) { return clock_ - r.at > routesFor; });
  drop(sightings_, [&](const Sighting& s) { return clock_ - s.asked > kHour; });
  drop(searches_, [&](const Search& s) { return clock_ - std::max(s.asked, s.answered) > kDay; });
  drop(days_, [&](const PaidDay& d) { return clock_ - d.used > 6 * kHour; });
  drop(tracks_, [&](const Track& t) { return clock_ - t.used > kDay; });
}

/* ---- free services ---- */

bool LiveSource::ask(const std::string& url, HttpClient::Done done) {
  if (clock_ < pauseUntil_) return false;
  http_.get(url, [this, done = std::move(done)](int status, const std::string& body) {
    if (status == 200 || status == 404) pauseSec_ = 0;
    else if (clock_ >= pauseUntil_) {  // not for the others that were sent with the first
      pauseSec_ = std::clamp(pauseSec_ * 2, 15, 300);
      pauseUntil_ = clock_ + pauseSec_;
    }
    done(status, body);
  });
  return true;
}

LiveSource::Routes& LiveSource::routes(const std::string& callsign) {
  Routes& r = routes_[callsign];
  if (r.askedFirst && clock_ - r.at > (r.failed ? 10 * kMinute : 12 * kHour)) r = {};
  if (r.askedFirst) return r;
  r.askedFirst = true;
  r.at = clock_;
  http_.get("https://vrs-standing-data.adsb.lol/routes/" + callsign.substr(0, 2) + "/" + callsign + ".json", [this, callsign](int status, const std::string& body) {
    const auto it = routes_.find(callsign);
    if (it == routes_.end()) return;
    Routes& to = it->second;
    to.gotFirst = true;
    JsonDocument filter, doc;
    filter["_airports"][0]["iata"] = true;
    if (status != 200 || deserializeJson(doc, body, DeserializationOption::Filter(filter))) {
      to.failed |= status != 404;
      return;
    }
    std::string last;
    for (JsonVariantConst a : doc["_airports"].as<JsonArrayConst>()) {
      const std::string code = text(a["iata"]);
      addLeg(to.first, last, code);
      last = code;
    }
  });
  return r;
}

void LiveSource::askSecond(const std::string& callsign, Routes& r) {
  if (r.askedSecond) return;
  r.askedSecond = true;
  http_.get("https://api.adsbdb.com/v0/callsign/" + callsign, [this, callsign](int status, const std::string& body) {
    const auto it = routes_.find(callsign);
    if (it == routes_.end()) return;
    it->second.gotSecond = true;
    JsonDocument doc;
    if (status != 200 || deserializeJson(doc, body)) {
      it->second.failed |= status != 404;
      return;
    }
    const auto route = doc["response"]["flightroute"];
    addLeg(it->second.second, text(route["origin"]["iata_code"]), text(route["destination"]["iata_code"]));
  });
}

const Leg* LiveSource::legFor(const std::string& callsign, const Position& p, bool& done) {
  Routes& r = routes(callsign);
  done = true;
  if (const Leg* l = bestFit(r.first, p)) return l;
  if (r.gotFirst) askSecond(callsign, r);
  if (const Leg* l = bestFit(r.second, p)) return l;
  done = r.gotFirst && r.gotSecond;
  return nullptr;
}

LiveSource::Sighting& LiveSource::look(const std::string& callsign, int everySec) {
  Sighting& s = sightings_[callsign];
  // The radar may have heard it just now, and then there is no need to wait.
  if (areaAnswered_ > s.answered && clock_ - areaAnswered_ < everySec)
    for (const Plane& p : planes_)
      if (p.callsign == callsign) s.now = p.at, s.seen = s.answered = areaAnswered_, s.asked = std::max(s.asked, areaAnswered_);
  if (clock_ - s.asked < (s.waiting ? kPatience : everySec)) return s;
  const bool sent = ask(std::string(kAdsb) + "v2/callsign/" + callsign, [this, callsign](int status, const std::string& body) {
    Sighting& to = sightings_[callsign];
    to.waiting = false;
    JsonDocument filter, doc;
    positionFields(filter["ac"][0].to<JsonObject>());
    if ((status != 200 && status != 404) || (status == 200 && deserializeJson(doc, body, DeserializationOption::Filter(filter)))) return;
    to.answered = clock_;
    to.now = {};
    for (JsonVariantConst a : doc["ac"].as<JsonArrayConst>()) {
      const Position p = positionOf(a);
      if (p.airborne || !to.now.airborne) to.now = p;
      if (p.airborne) break;
    }
    if (to.now.airborne) to.seen = clock_;
  });
  if (sent) s.waiting = true, s.asked = clock_;
  return s;
}

Overhead LiveSource::overhead(double lat, double lon, double miles, bool wanted, Utc now) {
  tick(now);
  if (!wanted) return {};
  if (lat != lat_ || lon != lon_) {
    planes_.clear();
    areaAnswered_ = 0;
  }
  if (lat != lat_ || lon != lon_ || miles != miles_) {
    lat_ = lat, lon_ = lon, miles_ = miles;
    areaVersion_++;
    areaAsked_ = 0;
    areaWaiting_ = false;
    planes_.erase(std::remove_if(planes_.begin(), planes_.end(), [&](const Plane& p) { return p.miles > miles; }), planes_.end());
  }
  if (now - areaAsked_ >= (areaWaiting_ ? kPatience : 10)) {
    // The address in the request is rounded to about half a mile, which is all
    // the service needs to know. Distances are measured here, from the real one.
    char url[120];
    std::snprintf(url, sizeof url, "%sv3/lat/%.2f/lon/%.2f/dist/%d", kAdsb, lat, lon, static_cast<int>(std::ceil((miles + .7) / 1.15078)));
    const bool sent = ask(url, [this, version = areaVersion_](int status, const std::string& body) {
      if (version != areaVersion_) return;
      areaWaiting_ = false;
      JsonDocument filter, doc;
      positionFields(filter["ac"][0].to<JsonObject>());
      if (status != 200 || deserializeJson(doc, body, DeserializationOption::Filter(filter))) return;
      areaAnswered_ = clock_;
      std::vector<Plane> found;
      for (JsonVariantConst a : doc["ac"].as<JsonArrayConst>()) {
        Plane p;
        p.at = positionOf(a);
        p.callsign = plain(text(a["flight"]));
        p.id = p.callsign.empty() ? p.at.registration : p.callsign;
        p.miles = milesBetween(lat_, lon_, p.at.lat, p.at.lon);
        p.bearing = bearingTo(lat_, lon_, p.at.lat, p.at.lon);
        if (p.at.airborne && p.at.altFt >= 100 && !p.id.empty() && p.miles <= miles_ && text(a["category"])[0] != 'C') found.push_back(p);  // C is ground vehicles
      }
      std::sort(found.begin(), found.end(), [](const Plane& a, const Plane& b) { return a.miles < b.miles; });
      if (found.size() > kMostPlanes) found.resize(kMostPlanes);
      // Planes already listed keep their place, so the display does not jump around.
      std::vector<Plane> next;
      for (const Plane& old : planes_)
        for (const Plane& p : found) if (p.id == old.id) next.push_back(p);
      for (const Plane& p : found)
        if (std::none_of(next.begin(), next.end(), [&](const Plane& n) { return n.id == p.id; })) next.push_back(p);
      planes_ = std::move(next);
    });
    if (sent) areaWaiting_ = true, areaAsked_ = now;
  }

  Overhead out;
  out.known = areaAnswered_ && now - areaAnswered_ < kPatience;
  if (!out.known) return out;
  // Ask for routes a couple at a time, in the order the planes are shown. A
  // full sky would otherwise hold up everything else.
  int asking = 0;
  for (const auto& r : routes_) asking += (r.second.askedFirst && !r.second.gotFirst) || (r.second.askedSecond && !r.second.gotSecond);
  for (const Plane& p : planes_) {
    OverheadPlane o;
    o.name = flightNumberOf(p.id);
    o.callsign = p.callsign;
    o.type = aircraftName(p.at.type);
    o.radio = radioName(p.callsign), o.heavy = isHeavy(p.at.type);
    o.altFt = p.at.altFt, o.distanceMi = p.miles, o.bearing = p.bearing;
    bool done;
    const bool scheduled = isAirline(p.callsign, p.at.registration);
    if (scheduled && (asking < 2 || routes_.count(p.callsign))) {
      const bool isNew = !routes_.count(p.callsign);
      if (const Leg* l = legFor(p.callsign, p.at, done)) o.origin = l->from.code, o.dest = l->to.code;
      asking += isNew;
    }
    out.planes.push_back(o);
  }
  return out;
}

PlaneSighting LiveSource::sight(const std::string& callsign, Utc now) {
  tick(now);
  const Sighting& s = look(callsign, 30);
  PlaneSighting out;
  out.at = s.seen;
  out.airborne = s.now.airborne;
  if (!s.now.airborne) return out;
  const Position& p = s.now;
  out.lat = p.lat, out.lon = p.lon, out.altFt = p.altFt, out.speedMph = p.speedMph, out.heading = p.heading, out.climbFpm = p.climbFpm;
  bool done;
  const Leg* l = isAirline(callsign, p.registration) ? legFor(callsign, p, done) : nullptr;
  if (!l) return out;
  out.tookOff = s.answered - minutesSinceTakeoff(milesTo(l->from, p)) * kMinute;
  out.lands = s.answered + minutesToLanding(milesTo(l->to, p), p.speedMph) * kMinute;
  // The day it left, on the clock at the origin.
  const std::string date = writeTime(out.tookOff + offsetAt(l->from, out.tookOff)).substr(0, 10);
  out.match = matchFor(flightNumberOf(callsign), callsign, date, *l);
  out.match.date = date;
  out.match.type = aircraftName(p.type), out.match.shape = aircraftShape(p.type), out.match.registration = p.registration;
  return out;
}

LookupResult LiveSource::freeLookup(const std::string& flightNo, const std::string& callsign, const std::string& date) {
  const Utc day = readTime(date);
  LookupResult out;
  if (callsign.empty()) {
    out.note = "Skysill doesn’t know the airline code " + flightNo.substr(0, 2) + ". A FlightAware key may find it.";
    return out;
  }
  if (!day || clock_ > day + 2 * kDay) return out;
  Routes& r = routes(callsign);
  if (!r.gotFirst) return {LookupStatus::Pending, {}, ""};

  if (clock_ > day - 14 * kHour && clock_ < day + 38 * kHour) {  // it may be in the air right now
    const Sighting& s = look(callsign, kMinute);
    if (!s.answered && s.waiting && clock_ - s.asked < 20) return {LookupStatus::Pending, {}, ""};
    if (s.now.airborne) {
      bool done;
      const Leg* l = legFor(callsign, s.now, done);
      if (!done) return {LookupStatus::Pending, {}, ""};
      if (l) {
        out = {LookupStatus::Found, {matchFor(flightNo, callsign, date, *l)}, ""};
        // Past midnight, "today" can mean the flight that left last evening or
        // the next one with the same number. Offer both.
        const Utc tookOff = clock_ - minutesSinceTakeoff(milesTo(l->from, s.now)) * kMinute, start = midnightAt(date, l->from);
        if (tookOff >= start - kHour && tookOff < start + 25 * kHour) out.matches[0].inAir = true;
        if (tookOff < start && tookOff > start - kDay) {
          const std::string before = writeTime(day - kDay).substr(0, 10);
          FlightMatch flying = matchFor(flightNo, callsign, before, *l);
          flying.date = before, flying.inAir = true;
          if (out.matches[0].inAir) out.matches.clear();  // within an hour of midnight, it is the same flight
          out.matches.insert(out.matches.begin(), flying);
        }
        return out;
      }
      out.note = flightNo + " is in the air, but the free route lists don’t know where it’s going. A FlightAware key would.";
      return out;
    }
  }
  if (r.first.empty()) {
    askSecond(callsign, r);
    if (!r.gotSecond) return {LookupStatus::Pending, {}, ""};
  }
  for (const Leg& l : r.first.empty() ? r.second : r.first) out.matches.push_back(matchFor(flightNo, callsign, date, l));
  out.status = !out.matches.empty() ? LookupStatus::Found : r.failed ? LookupStatus::Failed : LookupStatus::NotFound;
  if (out.status == LookupStatus::NotFound) out.note = "The free route lists don’t have " + flightNo + ". Flights run by a partner airline often need a FlightAware key.";
  return out;
}

/* ---- FlightAware ---- */

void LiveSource::setKey(const std::string& key) {
  if (key == key_) return;
  if (!key_.empty()) days_.clear();  // when it starts there is none yet
  key_ = key;
  keyVersion_++;
  keyProblem_.clear();
  refusedUntil_ = 0;
  searches_.clear();
  for (auto& t : tracks_) t.second.nextAsk = 0;
}

void LiveSource::keepCount() {
  if (storage_) storage_->write("lookups", std::to_string(paidMonth_) + " " + std::to_string(paid_));
}

bool LiveSource::pay() {
  if (clock_ < refusedUntil_) return false;
  const int month = std::atoi(writeTime(clock_).substr(0, 4).c_str()) * 12 + std::atoi(writeTime(clock_).substr(5, 2).c_str());
  if (month != paidMonth_) paidMonth_ = month, paid_ = 0;
  if (paid_ >= kMonthlyCap) {
    keyProblem_ = "This month’s FlightAware lookups are used up. Times come back next month.";
    return false;
  }
  paid_++;
  keepCount();
  return true;
}

void LiveSource::paidAnswer(int status, int version) {
  const bool refused = status == 401 || status == 403;
  if (refused && version == keyVersion_) {
    keyProblem_ = "FlightAware didn’t accept this key. Check it and paste it again.";
    refusedUntil_ = clock_ + kHour;
  }
  if ((refused || !status) && paid_ > 0) paid_--, keepCount();
}

LookupResult LiveSource::paidLookup(const std::string& flightNo, const std::string& ident, const std::string& date, bool eager) {
  const Utc day = readTime(date), from = day - 14 * kHour, to = day + 38 * kHour, limit = clock_ + 2 * kDay - 5 * kMinute;
  if (!day || day < clock_ - 3 * kDay) return {};
  if (from > limit) return {LookupStatus::TooEarly, {}, ""};

  Search& s = searches_[flightNo + "|" + date];
  const bool waiting = s.asked > s.answered;
  if (waiting && clock_ - s.asked < 30) return {LookupStatus::Pending, {}, ""};
  if (s.answered && !waiting) {
    const LookupStatus was = s.result.status;
    const int good = was == LookupStatus::Found ? 30 * kMinute : was == LookupStatus::Failed ? (eager ? 10 : 10 * kMinute) : (eager ? 30 : 4 * kHour);
    if (clock_ - s.answered < good) return s.result;
  }
  if (waiting) {  // no answer at all
    s.answered = clock_;
    s.result = {LookupStatus::Failed, {}, ""};
    return s.result;
  }
  if (!pay()) return {LookupStatus::Failed, {}, keyProblem_};
  s.asked = clock_;
  s.answered = 0;
  const std::string url = kAeroApi + ident + "?ident_type=designator&start=" + writeTime(from) + "&end=" + writeTime(std::min(to, limit)) + "&max_pages=1";
  http_.get(url, [this, flightNo, date, version = keyVersion_, cut = to > limit](int status, const std::string& body) {
    paidAnswer(status, version);
    if (version != keyVersion_) return;
    Search& to = searches_[flightNo + "|" + date];
    to.answered = std::max(clock_, to.asked);
    to.result = {};
    JsonDocument filter, doc;
    scheduleFields(filter["flights"][0].to<JsonObject>());
    if (status != 200 || deserializeJson(doc, body, DeserializationOption::Filter(filter))) {
      to.result = {status == 404 || status == 400 ? LookupStatus::NotFound : LookupStatus::Failed, {}, keyProblem_};
      return;
    }
    keyProblem_.clear();
    std::string last;
    for (JsonVariantConst f : doc["flights"].as<JsonArrayConst>()) {
      Airport a, b;
      FlightMatch m;
      m.key = text(f["fa_flight_id"]);
      m.origin = text(f["origin"]["code_iata"]), m.dest = text(f["destination"]["code_iata"]);
      if (m.key.empty() || m.key == last || !findAirport(m.origin, a) || m.dest.empty()) continue;  // a diversion repeats the id
      last = m.key;
      m.flightNo = flightNo, m.callsign = callsignIn(f);
      m.type = aircraftName(text(f["aircraft_type"])), m.shape = aircraftShape(text(f["aircraft_type"])), m.registration = text(f["registration"]);
      m.originZone = text(f["origin"]["timezone"]), m.destZone = text(f["destination"]["timezone"]);
      m.dep = either(timeOf(f["scheduled_out"]), timeOf(f["scheduled_off"]));
      m.arr = either(timeOf(f["scheduled_in"]), timeOf(f["scheduled_on"]));
      const Utc start = midnightAt(date, a);
      if (m.dep >= start && m.dep < start + kDay) to.result.matches.push_back(m);
    }
    std::reverse(to.result.matches.begin(), to.result.matches.end());  // they come latest first
    to.result.status = !to.result.matches.empty() ? LookupStatus::Found : cut ? LookupStatus::TooEarly : LookupStatus::NotFound;
  }, key_);
  return {LookupStatus::Pending, {}, ""};
}

std::shared_ptr<const PlaneDay> LiveSource::day(const std::string& registration, Utc now) {
  tick(now);
  if (key_.empty() || registration.empty()) return nullptr;
  PaidDay& d = days_[registration];
  d.used = clock_;
  // Times move, but asking more often would use up what the flights need.
  if ((d.asked && clock_ - d.asked < 3 * kHour) || paid_ >= kDayCap || !pay()) return d.known;
  d.asked = clock_;
  keepDays();
  const std::string url = kAeroApi + registration + "?ident_type=registration&start=" + writeTime(clock_ - 20 * kHour) + "&end=" + writeTime(clock_ + 20 * kHour) + "&max_pages=1";
  http_.get(url, [this, registration, version = keyVersion_](int status, const std::string& body) {
    paidAnswer(status, version);
    const auto it = days_.find(registration);
    if (version != keyVersion_ || it == days_.end()) return;
    JsonDocument filter, doc;
    scheduleFields(filter["flights"][0].to<JsonObject>());
    if (status != 200 || deserializeJson(doc, body, DeserializationOption::Filter(filter))) return;
    it->second.known = dayFrom(doc["flights"].as<JsonArrayConst>(), registration, clock_);
    keepDays();
  }, key_);
  return d.known;
}

// So that a power cut does not pay for the same answer again.
void LiveSource::keepDays() {
  if (storage_) storage_->write("days", writeDays(days_));
}

LookupResult LiveSource::lookup(const std::string& flightNo, const std::string& date, Utc now, bool eager) {
  tick(now);
  const std::string callsign = callsignOf(flightNo);
  return key_.empty() ? freeLookup(flightNo, callsign, date) : paidLookup(flightNo, callsign.empty() ? flightNo : callsign, date, eager);
}

int LiveSource::askEvery(const Track& t) const {
  const FlightStatus& k = t.known;
  const Utc toDeparture = either(k.estDep, k.schedDep) - clock_;
  const Utc overdue = k.actDep && !k.actArr ? clock_ - either(k.estArr, k.actDep + kDay) : 0;
  if (overdue > kDay) return 0;  // nobody will say when it landed
  if (k.actArr && clock_ > k.actArr + 35 * kMinute) return 0;
  if (!k.actDep && !t.placed && k.schedDep && toDeparture < -12 * kHour) return 0;  // it never left, as far as anyone knows
  if (overdue > kGiveUp) return 4 * kHour;
  if (k.actArr) return 10 * kMinute;  // gate and bags often come after landing
  if (k.cancelled) return 4 * kHour;
  if (k.actDep || t.placed) return k.estArr - clock_ < 45 * kMinute || !k.actDep ? 5 * kMinute : 10 * kMinute;
  return toDeparture < 3 * kHour ? 20 * kMinute : toDeparture < kDay ? 4 * kHour : 12 * kHour;
}

void LiveSource::askSchedule(const std::string& key, Track& t) {
  if (key_.empty() || clock_ < t.nextAsk) return;
  const int every = askEvery(t);
  if (!every) return;
  t.nextAsk = clock_ + every;
  if (!pay()) return;
  http_.get(kAeroApi + key + "?ident_type=fa_flight_id", [this, key, version = keyVersion_](int status, const std::string& body) {
    paidAnswer(status, version);
    if (version != keyVersion_) return;
    const auto it = tracks_.find(key);
    if (it == tracks_.end()) return;
    Track& to = it->second;
    JsonDocument filter, doc;
    scheduleFields(filter["flights"][0].to<JsonObject>());
    if (status != 200 || deserializeJson(doc, body, DeserializationOption::Filter(filter))) {
      to.nextAsk = clock_ + 5 * kMinute;
      return;
    }
    keyProblem_.clear();
    // A diverted flight comes as two records with the same id: the plan, and
    // the leg to where it is really going.
    JsonVariantConst plan, detour;
    for (JsonVariantConst f : doc["flights"].as<JsonArrayConst>()) {
      if (text(f["fa_flight_id"]) != key) continue;
      const std::string dest = text(f["destination"]["code_iata"]);
      if (dest == to.leg.to.code || (plan.isNull() && detour.isNull() && !(f["diverted"] | false))) plan = f;
      else detour = f;
    }
    const JsonVariantConst f = plan.isNull() ? detour : plan;
    if (f.isNull()) return;
    FlightStatus& k = to.known;
    readTimes(f, k);
    k.cancelled = (f["cancelled"] | false) && !k.actDep;
    k.diverted = (f["diverted"] | false) || (!plan.isNull() && !detour.isNull());
    if (k.diverted) {
      k.cancelled = false;
      k.divertedTo = detour.isNull() ? "" : text(detour["destination"]["code_iata"]);
      if (!detour.isNull()) {
        FlightStatus real;
        readTimes(detour, real);
        k.estArr = either(real.estArr, k.estArr), k.actArr = real.actArr;
      }
    }
    k.gate = text(f["gate_destination"]);
    if (k.gate.empty() && !text(f["terminal_destination"]).empty()) k.gate = "T" + text(f["terminal_destination"]);
    k.bags = text(f["baggage_claim"]);
    if (!text(f["registration"]).empty()) k.registration = text(f["registration"]);
    if (const std::string code = text(f["aircraft_type"]); !code.empty()) k.type = aircraftName(code), k.shape = aircraftShape(code);
    if (const std::string c = callsignIn(f); !c.empty()) k.callsign = c;
    k.updatedAt = clock_;
  }, key_);
}

/* ---- following one flight ---- */

void LiveSource::follow(Track& t) {
  FlightStatus& k = t.known;
  if (k.actArr || k.cancelled || k.callsign.empty()) return;
  if (k.actDep && k.estArr && clock_ > k.estArr + kGiveUp) {
    // Without a schedule nobody else will say, so it landed when it should have.
    if (!t.paid) k.actArr = k.estArr;
    k.hasLive = false;
    return;
  }
  const Utc dep = either(k.actDep, either(k.estDep, k.schedDep)), day = readTime(t.date);
  if (t.paid ? !dep || clock_ < dep - 10 * kMinute || clock_ > dep + kDay : !k.actDep && (clock_ < day - 14 * kHour || clock_ > day + 56 * kHour)) return;
  const Sighting& s = look(k.callsign, !t.placed ? kMinute : k.estArr - clock_ < 45 * kMinute ? 15 : 30);

  if (s.answered && s.answered != t.usedSighting) {
    const Position& p = s.now;
    if (p.airborne) {
      if (!t.placed && !fits(t.leg, p)) {
        bool done = true;
        const Leg* other = t.paid ? nullptr : legFor(k.callsign, p, done);
        if (!done) return;  // look at this sighting again once the lists have answered
        if (!other) {
          k.offRoute = !t.paid;  // with a schedule, this is just the plane's previous flight
          t.usedSighting = s.answered;
          return;
        }
        t.leg = *other;
        k.origin = other->from.code, k.dest = other->to.code;
      }
      k.offRoute = false;
      const double left = milesTo(t.leg.to, p);
      if (!t.paid) {
        if (!k.actDep) {
          const Utc tookOff = clock_ - minutesSinceTakeoff(milesTo(t.leg.from, p)) * kMinute, start = midnightAt(t.date, t.leg.from);
          if (tookOff < start - 2 * kHour || tookOff > start + 26 * kHour) {  // another day's flight with this number
            t.usedSighting = s.answered;
            return;
          }
          k.actDep = tookOff;
        }
        k.estArr = clock_ + minutesToLanding(left, p.speedMph) * kMinute;
        k.updatedAt = s.answered;
      }
      t.placed = true;
      if (!t.paid || k.registration.empty()) k.registration = p.registration;
      if (!t.paid || k.type.empty()) k.type = aircraftName(p.type), k.shape = aircraftShape(p.type);
      k.liveAltFt = p.altFt, k.liveSpeedMph = p.speedMph, k.liveHeading = p.heading, k.liveClimbFpm = p.climbFpm, k.liveAt = s.answered;
      t.lastSeen = s.answered, t.milesLeft = left, t.lastAltFt = p.altFt;
    } else if (p.onGround && t.placed && !t.paid && milesTo(t.leg.to, p) < 8) {
      k.actArr = k.estArr = k.updatedAt = clock_;
    }
    t.usedSighting = s.answered;
  }
  if (!t.paid && t.placed && !k.actArr && clock_ - t.lastSeen > 10 * kMinute) {
    // Receivers often lose a plane just before it touches down.
    if (t.milesLeft < 30 && t.lastAltFt < 8000) k.actArr = k.estArr = t.lastSeen + minutesToLanding(t.milesLeft, k.liveSpeedMph) * kMinute;
    // Or it landed while the power was off.
    else if (s.answered && !s.now.airborne && clock_ > k.estArr + 30 * kMinute) k.actArr = k.estArr;
  }
  k.hasLive = t.placed && !k.actArr && clock_ - t.lastSeen < 2 * kMinute;
}

void LiveSource::refresh(const std::string& key, TrackedFlight& f, Utc now) {
  tick(now);
  const auto [it, isNew] = tracks_.try_emplace(key);
  Track& t = it->second;
  t.used = now;
  if (isNew) {
    t.known = f;
    t.paid = !isFreeKey(key);
    findAirport(f.origin, t.leg.from);
    findAirport(f.dest, t.leg.to);
    if (!t.paid) t.date = key.substr(key.find('|') + 1, 10);
    if (f.updatedAt) {  // known from before a restart, so go on from there
      t.placed = !t.paid && f.actDep;
      t.lastSeen = f.updatedAt;
      t.nextAsk = f.updatedAt + askEvery(t);  // without paying for the same answer again
    }
  }
  if (t.paid) askSchedule(key, t);
  follow(t);

  static_cast<FlightStatus&>(f) = t.known;
}
