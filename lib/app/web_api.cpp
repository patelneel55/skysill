// The web API that the phone page talks to. data/index.html is its only user.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

#include "app.h"
#include "codes.h"
#include "json.h"
#include "route_maps.h"
#include "screens.h"
#include "text.h"

namespace {
Response failure(int status, const std::string& message) { return {status, "application/json", JsonWriter().object().field("error", message).end().text()}; }
Response noClock() { return failure(503, "The display is still finding out what time it is. Try again in a minute."); }

// Anyone on the Wi-Fi can use the page, but other websites that they visit must
// not. A browser says which site a form came from. It also says which address it
// asked for, and a stranger's address can be made to lead here.
bool fromOurPage(const Request& r) {
  const std::string name = r.host.substr(0, r.host.find(':'));
  const bool ours = name.empty() || name == kAddress || name == "localhost" || name.find_first_not_of("0123456789.") == std::string::npos;
  return ours && (r.origin.empty() || r.origin == "http://" + r.host);
}

// "ua 2834" -> "UA2834". Empty if it cannot be a flight number.
std::string flightNumber(const std::string& raw) {
  std::string s;
  for (const char c : upper(raw)) if (c != ' ' && c != '-') s += c;
  if (s.size() < 3 || s.size() > 7) return "";
  bool letter = false;
  for (size_t i = 0; i < s.size(); i++) {
    const bool digit = s[i] >= '0' && s[i] <= '9', alpha = s[i] >= 'A' && s[i] <= 'Z';
    if (!digit && !alpha) return "";
    if (i < 2) letter |= alpha;
    if (i > 2 && i + 1 < s.size() && !digit) return "";
  }
  return letter ? s : "";
}

std::string cityOf(const std::string& code) {
  Airport a;
  return findAirport(code, a) ? a.city : code;
}

const std::string* find(const Request& r, const char* name) {
  const auto it = r.params.find(name);
  return it == r.params.end() ? nullptr : &it->second;
}
std::string get(const Request& r, const char* name) {
  const auto* v = find(r, name);
  return v ? *v : "";
}
bool readInt(const Request& r, const char* name, int low, int high, int& out) {
  const auto* v = find(r, name);
  if (!v || v->empty()) return false;
  out = std::clamp(std::atoi(v->c_str()), low, high);
  return true;
}
bool isOn(const std::string& s) { return s == "1" || s == "true" || s == "on"; }
bool isKey(const std::string& s) {
  return s.size() <= 80 && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isalnum(c) || c == '-' || c == '_'; });
}
}  // namespace

Response App::handle(const Request& r, Utc now) {
  if (!fromOurPage(r)) return failure(403, "Open the display’s own page to do that.");
  Response out = route(r, now);
  if (out.status != 200 || !out.body.empty()) return out;
  refresh(now);
  changed_ = true;
  out.body = stateJson(now);  // every change answers with the new state
  return out;
}

// An empty body stands for the new state.
Response App::route(const Request& r, Utc now) {
  if (r.method == "GET") {
    if (r.path == "/api/state") return {};
    if (r.path == "/api/lookup") return lookup(r, now);
    if (r.path == "/api/preview") return preview(r, now);
    if (r.path == "/api/logo") return logo(r);
  } else if (r.method == "POST") {
    if (r.path == "/api/flights") return addFlight(r, now);
    if (r.path == "/api/flight") return changeFlight(r);
    if (r.path == "/api/undo") return undo();
    if (r.path == "/api/settings") return changeSettings(r);
    if (r.path == "/api/wifi") return joinWifi(r);
  }
  return failure(404, "Not found.");
}

Response App::lookup(const Request& r, Utc now) {
  if (!clockIsSet(now)) return noClock();
  const std::string number = flightNumber(get(r, "flight")), date = get(r, "date");
  if (number.empty()) return failure(400, "Enter a flight number like UA2834: the airline's two letters, then the number.");
  if (date.size() != 10) return failure(400, "Choose the day the flight leaves.");
  source_.setKey(state_.key);
  const LookupResult found = source_.lookup(number, date, now);
  web_.askLogo(airlineOf(number), now);
  switch (found.status) {
    case LookupStatus::Pending:
      // A page from before this answer existed would do nothing with it.
      if (get(r, "wait").empty()) return failure(503, "Still looking that up. Tap Find flight again in a few seconds.");
      return {200, "application/json", "{\"pending\":true}"};
    case LookupStatus::NotFound: return failure(404, !found.note.empty() ? found.note : "No " + number + " that day. Check the number and the date it leaves.");
    case LookupStatus::Failed: return failure(502, !found.note.empty() ? found.note : "The display could not get online to look that up. Try again in a minute.");
    default: break;
  }
  JsonWriter j;
  j.object().field("flight", number).field("tooEarly", found.status == LookupStatus::TooEarly).array("matches");
  for (const FlightMatch& m : found.matches) {
    web_.askDrive(m.dest, now);
    j.object().field("key", m.key).field("flight", m.flightNo).field("type", m.type);
    j.field("origin", m.origin).field("originCity", cityOf(m.origin)).field("originZone", m.originZone);
    j.field("dest", m.dest).field("destCity", cityOf(m.dest)).field("destZone", m.destZone);
    j.field("dep", m.dep).field("arr", m.arr).field("drive", web_.drive(m.dest).minutes);
    j.field("date", m.date.empty() ? date : m.date).field("inAir", m.inAir).end();
  }
  j.end().end();
  return {200, "application/json", j.text()};
}

Response App::addFlight(const Request& r, Utc now) {
  if (!clockIsSet(now)) return noClock();
  const std::string number = flightNumber(get(r, "flight")), date = get(r, "date"), key = get(r, "key");
  if (number.empty() || date.size() != 10) return failure(400, "Look the flight up first.");
  FlightMatch match;
  match.flightNo = number;
  if (!key.empty()) {
    const auto found = source_.lookup(number, date, now);
    const auto it = std::find_if(found.matches.begin(), found.matches.end(), [&](const FlightMatch& m) { return m.key == key; });
    if (it == found.matches.end()) return failure(409, "That flight has changed. Look it up again.");
    match = *it;
  }
  const bool pickup = isOn(get(r, "pickup"));
  if (const char* problem = add(get(r, "person"), match, match.date.empty() ? date : match.date, pickup, now)) return failure(400, problem);
  return {};
}

Response App::changeFlight(const Request& r) {
  const int id = std::atoi(get(r, "id").c_str());
  const auto it = std::find_if(state_.entries.begin(), state_.entries.end(), [&](const Entry& e) { return e.flight.id == id; });
  if (it == state_.entries.end()) return failure(404, "That flight is no longer on the list.");
  if (isOn(get(r, "remove"))) {
    removed_ = {*it};
    state_.entries.erase(it);
    return {};
  }
  if (const auto* v = find(r, "paused")) it->flight.paused = isOn(*v);
  if (const auto* v = find(r, "dismissed")) it->flight.dismissed = isOn(*v);
  if (const auto* v = find(r, "pickup")) it->pickup = isOn(*v);
  return {};
}

Response App::undo() {
  for (const Entry& e : removed_) {
    if (const char* problem = problemWith(e.flight.person, e.flight.flightNo, e.date)) return failure(409, problem);
    const auto after = std::find_if(state_.entries.begin(), state_.entries.end(), [&](const Entry& x) { return x.flight.id > e.flight.id; });
    state_.entries.insert(after, e)->slot = -1;
  }
  removed_.clear();
  return {};
}

// All of it or none of it, so nothing changes until everything has been checked.
Response App::changeSettings(const Request& r) {
  Settings next = state_.settings;
  for (const NumberSetting& n : kNumberSettings) readInt(r, n.name, n.low, n.high, next.*n.value);
  if (const auto* id = find(r, "screen")) {
    Screen screen;
    if (!findScreen(*id, screen) || !infoFor(screen).optional) return failure(400, "Which screen?");
    next.enable(screen, isOn(get(r, "on")));
  }
  Place home;
  if (const auto* s = find(r, "home"); s && !s->empty()) {
    home = {s->substr(0, 60), std::atof(get(r, "lat").c_str()), std::atof(get(r, "lon").c_str())};
    if (!(std::abs(home.lat) <= 90 && std::abs(home.lon) <= 180) || (!home.lat && !home.lon)) return failure(400, "That location is not valid.");
  }
  const auto* key = find(r, "key");
  if (key && !isKey(trimmed(*key))) return failure(400, "That doesn’t look like a FlightAware key. Copy it again from your FlightAware account.");

  state_.settings = next;
  if (key) state_.key = trimmed(*key);
  if (home.known()) {
    setHome(home);
    if (setup_ == Setup::Connected) setup_ = Setup::Done;
  }
  return {};
}

Response App::joinWifi(const Request& r) {
  if (get(r, "ssid").empty()) return failure(400, "Choose a network.");
  if (setup_ == Setup::Done) wifiBefore_ = state_.wifi;
  state_.wifi = wifiTried_ = get(r, "ssid").substr(0, 32);
  wifiPassword_ = get(r, "password");
  wifiFailed_ = false;
  setup_ = Setup::Connecting;
  return {};
}

Response App::logo(const Request& r) const {
  const auto logo = web_.logo(upper(trimmed(get(r, "code"))));
  if (!logo) return failure(404, "No logo for that airline.");
  return {200, "application/octet-stream", {logo->begin(), logo->end()}};
}

// Any screen, drawn as it would look right now. Shows a made-up traveler when
// there is no real one, so the screen list always has something to show.
Response App::preview(const Request& r, Utc now) {
  Screen screen;
  if (!findScreen(get(r, "screen"), screen) || !infoFor(screen).optional) return failure(400, "Which screen?");
  const int id = std::atoi(get(r, "flight").c_str());
  const TrackedFlight* chosen = nullptr;
  for (const auto& f : in_.flights)
    if (f.id == id || (!id && !chosen && isActive(f, now, state_.settings))) chosen = &f;

  static const auto demoMap = makeRouteMap("LAX", "JFK");
  TrackedFlight demo;
  demo.person = "SAM";
  demo.flightNo = demo.callsign = "SKY101";
  demo.type = "737-800";
  demo.registration = "N101SK";
  demo.origin = "LAX", demo.dest = "JFK";
  demo.schedDep = demo.actDep = now - 200 * 60;
  demo.schedArr = demo.estArr = now + 110 * 60;
  demo.gate = "B22", demo.bags = "4";
  demo.driveMin = 45;
  demo.map = demoMap;
  demo.updatedAt = now;
  const TrackedFlight& f = chosen ? *chosen : demo;
  FlightView v = makeView(f, now);
  if (!v.pickup) v.leaveInMin = v.minutesLeft - 45;

  PlaneDay day = {v.registration, {}};
  const auto addLeg = [&](const std::string& from, const std::string& to, int hour, int late) {
    PlaneLeg l;
    l.from = from, l.to = to, l.offMinute = hour * 60, l.onMinute = hour * 60 + 150, l.lateMin = late, l.miles = 1100, l.landed = hour < 9;
    day.legs.push_back(l);
  };
  addLeg("ORD", v.origin, 6, 0), addLeg(v.origin, v.dest, 10, 12), addLeg(v.dest, "BOS", 16, 0);
  if (!v.day) v.day = std::make_shared<PlaneDay>(day), v.dayPlace = 1 + v.progress;
  Pilot pilot;
  pilot.fly(v, 0);

  std::vector<FlightView> people;
  for (const auto& x : in_.flights) if (people.size() < 3 && isActive(x, now, state_.settings)) people.push_back(makeView(x, now));
  if (people.size() < 2) {
    TrackedFlight other = demo;
    other.person = "ALEX", other.origin = "LHR", other.dest = "BOS";
    other.actDep -= 3600;
    people = {makeView(demo, now), makeView(other, now)};
  }
  const std::vector<OverheadPlane> sample = {{"SKY202", "A320", "BOS", "ORD", 34000, 4.2, 310}, {"SKY303", "737", "JFK", "SEA", 21000, 6.5, 80}};

  ScreenData d;
  d.flight = &v, d.instruments = &pilot.instruments();
  d.people = people.data(), d.peopleCount = static_cast<int>(people.size());
  d.planes = in_.overhead.empty() ? &sample : &in_.overhead, d.radiusMi = state_.settings.overheadRadiusMi;
  const auto c = std::make_unique<Canvas>();  // too big for the stack of a small computer's web server
  drawScreen(*c, screen, d, 1);
  return {200, "application/octet-stream", {reinterpret_cast<const char*>(c->data()), Canvas::kBytes}};
}

std::string App::stateJson(Utc now) const {
  static const char* const stages[] = {"wifi", "connecting", "connected", "done"};
  JsonWriter j;
  j.object().field("name", kProductName).field("address", kAddress).field("locateUrl", kLocateUrl).field("clock", now);
  j.field("setup", stages[static_cast<int>(setup_)]).field("wifi", state_.wifi).field("wifiFailed", wifiFailed_).field("wifiTried", wifiTried_);
  j.field("hasKey", !state_.key.empty()).field("keyProblem", source_.keyProblem());
  if (state_.home.known()) j.object("home").field("name", state_.home.name).end();
  else j.field("home", nullptr);
  j.array("people");
  for (const auto& p : state_.people) j.item(p);
  j.end().array("flights");
  for (const Entry& e : state_.entries) {
    const TrackedFlight& f = e.flight;
    const FlightView v = makeView(f, now);
    const bool active = isActive(f, now, state_.settings), alert = needsAlert(f), waiting = e.key.empty();
    const bool over = !waiting && !active && !alert && (v.landed() || f.cancelled);
    j.object().field("id", f.id).field("person", f.person).field("flight", f.flightNo).field("date", e.date);
    j.field("waiting", waiting).field("choose", e.choose).field("phase", waiting ? "WAITING" : over && !f.cancelled ? "DONE" : phaseName(v.phase));
    j.field("over", over).field("alert", alert).field("paused", f.paused).field("offRoute", f.offRoute);
    j.field("origin", f.origin).field("originCity", waiting ? "" : cityOf(f.origin)).field("originZone", e.originZone);
    j.field("dest", v.dest).field("destCity", waiting ? "" : cityOf(v.dest)).field("destZone", e.destZone);
    j.field("dep", f.actDep ? f.actDep : f.estDep).field("arr", f.actArr ? f.actArr : f.estArr).field("scheduled", f.schedArr != 0);
    j.field("progress", v.progress).field("minutesLeft", v.minutesLeft).field("lateMin", f.schedArr ? (f.estArr - f.schedArr) / 60 : 0);
    j.field("type", f.type).field("registration", f.registration).field("gate", f.gate).field("bags", f.bags);
    j.field("altitude", static_cast<long>(v.altFt)).field("speed", static_cast<long>(v.speedMph));
    j.field("pickup", e.pickup).field("drive", f.dest.empty() ? -1 : web_.drive(f.dest).minutes).end();
  }
  j.end().array("screens");
  for (int i = 0; i < kScreenCount; i++) {
    const Screen s = static_cast<Screen>(i);
    const ScreenInfo& info = infoFor(s);
    if (info.optional) j.object().field("id", info.id).field("name", info.name).field("about", info.about).field("on", state_.settings.enabled(s)).end();
  }
  j.end();
  for (const NumberSetting& n : kNumberSettings) j.field(n.name, state_.settings.*n.value);
  j.object("drives");
  for (const auto& [code, minutes] : web_.routedDrives()) j.field(code, minutes);
  j.end().array("logos");
  for (const auto& l : web_.logos()) j.item(l.first);
  j.end().end();
  return j.text();
}
