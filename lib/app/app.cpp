#include "app.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <sstream>

#include "codes.h"
#include "geo.h"
#include "route_maps.h"
#include "screens.h"
#include "web_data.h"

namespace {
constexpr size_t kMaxFlights = 12, kMaxPeople = 12, kMaxName = 12;

std::string quoted(const std::string& s) {
  std::string out = "\"";
  for (const char c : s) {
    if (c == '"' || c == '\\') out += '\\', out += c;
    else if (static_cast<unsigned char>(c) < 32) out += ' ';
    else out += c;
  }
  return out + '"';
}
const char* yes(bool b) { return b ? "true" : "false"; }

Response failure(int status, const std::string& message) { return {status, "application/json", "{\"error\":" + quoted(message) + "}"}; }

std::string upper(std::string s) {
  for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32;
  return s;
}

std::string trimmed(const std::string& s) {
  const size_t a = s.find_first_not_of(' ');
  return a == std::string::npos ? "" : s.substr(a, s.find_last_not_of(' ') - a + 1);
}

// The display's font only has plain ASCII.
bool showable(const std::string& s) {
  return std::all_of(s.begin(), s.end(), [](unsigned char c) { return c >= 32 && c < 127; });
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

uint32_t airlineColor(const std::string& code) {
  static const std::map<std::string, uint32_t> colors = {
      {"AA", 0x4a78ff}, {"DL", 0xe0364c}, {"AS", 0x28a99a}, {"B6", 0x3f7bff}, {"WN", 0xffb020}, {"BA", 0x4a78ff},
      {"LH", 0xffc917}, {"SQ", 0xe0a030}, {"AF", 0x5a70ff}, {"QF", 0xf03030}, {"AC", 0xf03030}, {"EK", 0xe03030}};
  const auto it = colors.find(code);
  return it == colors.end() ? 0xff5a4d : it->second;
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
}  // namespace

Drive App::drive(const std::string& airport) const {
  if (const auto it = drives_.find(airport); it != drives_.end()) return {it->second, true};
  Airport a;
  if (!home_.known() || !findAirport(airport, a)) return {};
  const double road = milesBetween(home_.lat, home_.lon, a.lat, a.lon) * 1.3;
  if (road > 250) return {};  // nobody drives that far to pick someone up
  return {static_cast<int>(std::ceil((10 + road / 40 * 60) / 5)) * 5, false};
}

// One try every ten minutes for anything that failed.
bool App::mayAsk(const std::string& what, Utc now) {
  if (!http_) return false;
  const auto it = asked_.find(what);
  if (it != asked_.end() && now >= it->second && now - it->second < 600) return false;
  asked_[what] = now;
  return true;
}

void App::wantDrive(const std::string& airport, Utc now) {
  const Drive known = drive(airport);
  Airport a;
  if (known.routed || known.minutes < 0 || !findAirport(airport, a) || !mayAsk("drive " + airport, now)) return;
  http_->get(driveUrl(home_.lat, home_.lon, a.lat, a.lon), [this, airport, version = homeVersion_](int status, const std::string& body) {
    const int minutes = status == 200 ? driveMinutesFrom(body) : -1;
    if (minutes > 0 && version == homeVersion_) drives_[airport] = minutes;
  });
}

void App::wantLogo(const std::string& airline, Utc now) {
  if (airline.size() != 2 || logos_.count(airline) || ownLogos_.count(airline) || !mayAsk("logo " + airline, now)) return;
  http_->get(logoUrl(airline), [this, airline](int status, const std::string& body) {
    if (auto logo = status == 200 ? logoFromPng(body) : nullptr) logos_[airline] = logo;
  });
}

void App::setHome(Place p) {
  home_ = std::move(p);
  homeVersion_++;
  drives_.clear();
  for (auto it = asked_.begin(); it != asked_.end();) it = it->first[0] == 'd' ? asked_.erase(it) : std::next(it);
}

void App::resolve(Entry& e, const FlightMatch& m) {
  e.key = m.key;
  e.originZone = m.originZone;
  e.destZone = m.destZone;
  TrackedFlight& f = e.flight;
  f.flightNo = m.flightNo;
  f.callsign = m.callsign;
  f.type = m.type;
  f.registration = m.registration;
  f.origin = m.origin;
  f.dest = m.dest;
  f.map = makeRouteMap(m.origin, m.dest);
}

const char* App::add(const std::string& rawName, const FlightMatch& m, const std::string& date, bool pickup, Utc now) {
  const std::string person = upper(trimmed(rawName));
  if (person.empty()) return "Who is flying? Pick or type a name.";
  if (person.size() > kMaxName) return "That name is too long for the display. Use 12 letters or fewer.";
  if (!showable(person)) return "The display can only show plain letters, without accents.";
  if (entries_.size() >= kMaxFlights) return "The display holds 12 flights. Remove one first.";
  for (const auto& e : entries_)
    if (e.flight.person == person && e.flight.flightNo == m.flightNo && e.date == date) return "That flight is already on the list.";
  Entry e;
  e.flight.id = nextId_++;
  e.flight.person = person;
  e.date = date;
  e.pickup = pickup;
  resolve(e, m);
  entries_.push_back(e);
  if (std::find(people_.begin(), people_.end(), person) == people_.end()) {
    people_.insert(people_.begin(), person);
    if (people_.size() > kMaxPeople) people_.pop_back();
  }
  refresh(now);
  return nullptr;
}

void App::refresh(Utc now) {
  source_.setKey(key_);
  in_.flights.clear();
  for (auto& e : entries_) {
    TrackedFlight& f = e.flight;
    if (e.key.empty()) {  // the source decides cheaply when it is still too early
      const auto found = source_.lookup(f.flightNo, e.date, now, false);
      e.choose = found.matches.size() > 1;  // never guess which one was meant
      if (found.matches.size() == 1) resolve(e, found.matches[0]);
    }
    if (!e.key.empty()) {
      const std::string route = f.origin + f.dest;
      source_.refresh(e.key, f, now);
      if (f.origin + f.dest != route) {  // the first guess at the route was wrong
        Airport a;
        if (findAirport(f.origin, a)) e.originZone = a.zone;
        if (findAirport(f.dest, a)) e.destZone = a.zone;
        f.map = makeRouteMap(f.origin, f.dest);
      }
    }
    f.driveMin = -1;
    if (e.pickup && !f.dest.empty()) {
      wantDrive(f.dest, now);
      const int minutes = drive(f.dest).minutes;
      if (minutes >= 0) f.driveMin = minutes + extraMin_;
    }
    f.tailColor = airlineColor(airlineOf(f.flightNo));
    const std::string airline = airlineOf(f.flightNo);
    wantLogo(airline, now);
    const auto own = ownLogos_.find(airline), found = logos_.find(airline);
    f.logo = own != ownLogos_.end() ? own->second : found != logos_.end() ? found->second : nullptr;
    in_.flights.push_back(f);
  }
  // Planes overhead show when nobody is flying, so that is when to ask for them.
  const bool idle = std::none_of(in_.flights.begin(), in_.flights.end(), [&](const TrackedFlight& f) { return isActive(f, now, in_.settings) || needsAlert(f); });
  Overhead up;
  if (home_.known()) up = source_.overhead(home_.lat, home_.lon, in_.settings.overheadRadiusMi, idle && in_.settings.enabled(Screen::Overhead), now);
  in_.overhead = std::move(up.planes);
  in_.overheadKnown = up.known;
  dimmed_ = isNight(now);
}

bool App::isNight(Utc now) const {
  if (!night_ || nightFrom_ == nightTo_) return false;
  const int hour = static_cast<int>(((now + utcOffsetMin_ * 60) / 3600) % 24);
  return nightFrom_ < nightTo_ ? hour >= nightFrom_ && hour < nightTo_ : hour >= nightFrom_ || hour < nightTo_;
}

void App::frame(Utc now, double dt, Canvas& c) {
  refresh(now);
  if (setup_ == Setup::Done) return display_.frame(in_, now, dt, c);
  c.clear();
  if (setup_ == Setup::Connecting) return drawMessage(c, {}, "CONNECTING TO", upper(wifi_).substr(0, 21), "ONE MOMENT");
  if (setup_ == Setup::Connected) return drawMessage(c, {std::string("http://") + kAddress, "", ""}, "SCAN TO FINISH", upper(kAddress), "OR OPEN ON PHONE");
  // The password keeps the home Wi-Fi password private while it is being sent.
  drawMessage(c, {std::string("WIFI:T:WPA;S:") + kSetupNetwork + ";P:", setupPassword_, ";;"},
              wifiFailed_ ? "TRY AGAIN" : "SCAN TO SET UP", kSetupNetwork, "PASSWORD " + setupPassword_);
}

void App::startSetup(const std::string& setupPassword) {
  setup_ = Setup::NeedsWifi;
  setupPassword_ = setupPassword;
  wifi_.clear();
  wifiFailed_ = false;
  entries_.clear();
  removed_.clear();
  people_.clear();
  logos_.clear();
  ownLogos_.clear();
  setHome({});
  key_.clear();
  in_.settings = Settings{};
}

void App::wifiResult(bool connected) {
  if (setup_ != Setup::Connecting) return;
  wifiPassword_.clear();
  wifiFailed_ = !connected;
  setup_ = connected ? Setup::Connected : Setup::NeedsWifi;
}

Response App::handle(const Request& r, Utc now) {
  Response out;
  if (r.method == "GET" && r.path == "/api/state") {
  } else if (r.method == "GET" && r.path == "/api/lookup") {
    return lookup(r, now);
  } else if (r.method == "GET" && r.path == "/api/preview") {
    return preview(r, now);
  } else if (r.path == "/api/logo") {
    out = logo(r);
    if (r.method == "GET") return out;
  } else if (r.method == "POST" && r.path == "/api/flights") {
    out = addFlight(r, now);
  } else if (r.method == "POST" && r.path == "/api/flight") {
    out = changeFlight(r);
  } else if (r.method == "POST" && r.path == "/api/undo") {
    for (auto& e : removed_) entries_.push_back(e);
    removed_.clear();
  } else if (r.method == "POST" && r.path == "/api/settings") {
    out = changeSettings(r);
  } else if (r.method == "POST" && r.path == "/api/wifi") {
    if (get(r, "ssid").empty()) return failure(400, "Choose a network.");
    wifi_ = get(r, "ssid").substr(0, 32);
    wifiPassword_ = get(r, "password");
    wifiFailed_ = false;
    setup_ = Setup::Connecting;
  } else {
    return failure(404, "Not found.");
  }
  if (out.status != 200) return out;
  refresh(now);
  out.body = state(now);  // every change answers with the new state
  return out;
}

Response App::lookup(const Request& r, Utc now) {
  const std::string number = flightNumber(get(r, "flight")), date = get(r, "date");
  if (number.empty()) return failure(400, "Enter a flight number like UA2834: the airline's two letters, then the number.");
  if (date.size() != 10) return failure(400, "Choose the day the flight leaves.");
  source_.setKey(key_);
  const LookupResult found = source_.lookup(number, date, now);
  wantLogo(airlineOf(number), now);
  switch (found.status) {
    case LookupStatus::Pending: return {200, "application/json", "{\"pending\":true}"};
    case LookupStatus::NotFound: return failure(404, !found.note.empty() ? found.note : "No " + number + " that day. Check the number and the date it leaves.");
    case LookupStatus::Failed: return failure(502, !found.note.empty() ? found.note : "The display could not get online to look that up. Try again in a minute.");
    default: break;
  }
  std::ostringstream o;
  o << "{\"flight\":" << quoted(number) << ",\"tooEarly\":" << yes(found.status == LookupStatus::TooEarly) << ",\"matches\":[";
  for (size_t i = 0; i < found.matches.size(); i++) {
    const auto& m = found.matches[i];
    wantDrive(m.dest, now);
    o << (i ? "," : "") << "{\"key\":" << quoted(m.key) << ",\"flight\":" << quoted(m.flightNo) << ",\"type\":" << quoted(m.type)
      << ",\"origin\":" << quoted(m.origin) << ",\"originCity\":" << quoted(cityOf(m.origin)) << ",\"originZone\":" << quoted(m.originZone)
      << ",\"dest\":" << quoted(m.dest) << ",\"destCity\":" << quoted(cityOf(m.dest)) << ",\"destZone\":" << quoted(m.destZone)
      << ",\"dep\":" << m.dep << ",\"arr\":" << m.arr << ",\"drive\":" << drive(m.dest).minutes << ",\"date\":" << quoted(m.date.empty() ? date : m.date) << ",\"inAir\":" << yes(m.inAir) << "}";
  }
  o << "]}";
  return {200, "application/json", o.str()};
}

Response App::addFlight(const Request& r, Utc now) {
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
  const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.flight.id == id; });
  if (it == entries_.end()) return failure(404, "That flight is no longer on the list.");
  if (isOn(get(r, "remove"))) {
    removed_ = {*it};
    entries_.erase(it);
    return {};
  }
  if (const auto* v = find(r, "paused")) it->flight.paused = isOn(*v);
  if (const auto* v = find(r, "dismissed")) it->flight.dismissed = isOn(*v);
  if (const auto* v = find(r, "pickup")) it->pickup = isOn(*v);
  return {};
}

Response App::changeSettings(const Request& r) {
  int v;
  if (readInt(r, "slide", 2, 60, v)) in_.settings.slideSeconds = v;
  if (readInt(r, "brightness", 5, 100, v)) brightness_ = v;
  if (readInt(r, "nightBrightness", 0, 100, v)) nightBrightness_ = v;
  if (readInt(r, "nightFrom", 0, 23, v)) nightFrom_ = v;
  if (readInt(r, "nightTo", 0, 23, v)) nightTo_ = v;
  if (readInt(r, "utcOffset", -840, 840, v)) utcOffsetMin_ = v;
  if (readInt(r, "radius", 2, 50, v)) in_.settings.overheadRadiusMi = v;
  if (const auto* s = find(r, "night")) night_ = isOn(*s);
  if (readInt(r, "screen", 0, static_cast<int>(Screen::Overhead), v)) {
    if (isOn(get(r, "on"))) in_.settings.disabledScreens &= ~(1u << v);
    else in_.settings.disabledScreens |= 1u << v;
  }
  if (const auto* s = find(r, "home"); s && !s->empty()) {
    const double lat = std::atof(get(r, "lat").c_str()), lon = std::atof(get(r, "lon").c_str());
    if (std::abs(lat) > 90 || std::abs(lon) > 180 || (!lat && !lon)) return failure(400, "That location is not valid.");
    setHome({s->substr(0, 60), lat, lon});
    if (setup_ == Setup::Connected) setup_ = Setup::Done;
  }
  if (const auto* s = find(r, "key")) {
    const std::string key = trimmed(*s);
    if (key.size() > 80 || !std::all_of(key.begin(), key.end(), [](unsigned char c) { return std::isalnum(c) || c == '-' || c == '_'; }))
      return failure(400, "That doesn’t look like a FlightAware key. Copy it again from your FlightAware account.");
    key_ = key;
  }
  if (readInt(r, "extra", 0, 60, v)) extraMin_ = v;
  return {};
}

Response App::logo(const Request& r) {
  const std::string code = upper(trimmed(get(r, "code")));
  if (code.size() != 2) return failure(400, "Use the airline's two-letter code, like UA.");
  if (r.method == "GET") {
    auto it = ownLogos_.find(code);
    if (it == ownLogos_.end()) it = logos_.find(code);
    if (it == logos_.end()) return failure(404, "No logo for " + code + ".");
    return {200, "application/octet-stream", {it->second->begin(), it->second->end()}};
  }
  if (isOn(get(r, "remove"))) {
    ownLogos_.erase(code);
    return {};
  }
  // The phone does the resizing, so the device never has to decode an image.
  if (r.body.size() != Logo().size()) return failure(400, "The logo has to be 24 by 24 pixels.");
  auto logo = std::make_shared<Logo>();
  std::copy(r.body.begin(), r.body.end(), logo->begin());
  ownLogos_[code] = logo;
  return {};
}

// Any screen, drawn as it would look right now. Shows a made-up traveler when
// there is no real one, so the screen list always has something to show.
Response App::preview(const Request& r, Utc now) {
  int screen = 0;
  if (!readInt(r, "screen", 0, static_cast<int>(Screen::Overhead), screen)) return failure(400, "Which screen?");
  const int id = std::atoi(get(r, "flight").c_str());
  const TrackedFlight* chosen = nullptr;
  for (const auto& f : in_.flights)
    if (f.id == id || (!id && !chosen && isActive(f, now, in_.settings))) chosen = &f;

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

  Canvas c;
  const double t = 1;
  switch (static_cast<Screen>(screen)) {
    case Screen::Flight: drawFlight(c, v, t); break;
    case Screen::Map: if (v.map) drawMap(c, v); break;
    case Screen::Aircraft: drawAircraft(c, v, t); break;
    case Screen::Deck: drawDeck(c, v); break;
    case Screen::Pickup:
      if (!v.pickup) v.leaveInMin = v.minutesLeft - 45;
      drawPickup(c, v, t);
      break;
    case Screen::Everyone: {
      std::vector<FlightView> all;
      for (const auto& x : in_.flights) if (all.size() < 3 && isActive(x, now, in_.settings)) all.push_back(makeView(x, now));
      if (all.size() < 2) {
        TrackedFlight other = demo;
        other.person = "ALEX", other.origin = "LHR", other.dest = "BOS";
        other.actDep -= 3600;
        all.push_back(makeView(demo, now));
        all.push_back(makeView(other, now));
      }
      drawEveryone(c, all.data(), static_cast<int>(std::min<size_t>(3, all.size())));
      break;
    }
    default: {
      const std::vector<OverheadPlane> sample = {{"SKY202", "A320", "BOS", "ORD", 34000, 4.2, 310}, {"SKY303", "737", "JFK", "SEA", 21000, 6.5, 80}};
      drawOverhead(c, in_.overhead.empty() ? sample : in_.overhead, in_.settings.overheadRadiusMi, t);
    }
  }
  return {200, "application/octet-stream", {reinterpret_cast<const char*>(c.data()), Canvas::kBytes}};
}

std::string App::state(Utc now) const {
  static const char* const screens[] = {"Flight", "Map", "Aircraft", "Flight deck", "Pickup", "Everyone", "Overhead"};
  static const char* const stages[] = {"wifi", "connecting", "connected", "done"};
  std::ostringstream o;
  o << "{\"name\":" << quoted(kProductName) << ",\"address\":" << quoted(kAddress) << ",\"locateUrl\":" << quoted(kLocateUrl) << ",\"clock\":" << now << ",\"setup\":\""
    << stages[static_cast<int>(setup_)] << "\",\"wifi\":" << quoted(wifi_) << ",\"wifiFailed\":" << yes(wifiFailed_) << ",\"hasKey\":" << yes(!key_.empty()) << ",\"keyProblem\":" << quoted(source_.keyProblem()) << ",\"home\":";
  if (home_.known()) o << "{\"name\":" << quoted(home_.name) << "}";
  else o << "null";
  o << ",\"canUndo\":" << yes(!removed_.empty()) << ",\"people\":[";
  for (size_t i = 0; i < people_.size(); i++) o << (i ? "," : "") << quoted(people_[i]);
  o << "],\"flights\":[";
  for (size_t i = 0; i < entries_.size(); i++) {
    const Entry& e = entries_[i];
    const TrackedFlight& f = e.flight;
    const FlightView v = makeView(f, now);
    const bool active = isActive(f, now, in_.settings), alert = needsAlert(f), waiting = e.key.empty();
    const bool over = !waiting && !active && !alert && (v.landed() || f.cancelled);
    const Drive way = f.dest.empty() ? Drive{} : drive(f.dest);
    o << (i ? "," : "") << "{\"id\":" << f.id << ",\"person\":" << quoted(f.person) << ",\"flight\":" << quoted(f.flightNo)
      << ",\"date\":" << quoted(e.date) << ",\"waiting\":" << yes(waiting) << ",\"choose\":" << yes(e.choose) << ",\"phase\":\"" << (waiting ? "WAITING" : over && !f.cancelled ? "DONE" : phaseName(v.phase))
      << "\",\"active\":" << yes(active || alert) << ",\"over\":" << yes(over) << ",\"alert\":" << yes(alert) << ",\"paused\":" << yes(f.paused)
      << ",\"origin\":" << quoted(f.origin) << ",\"originCity\":" << quoted(waiting ? "" : cityOf(f.origin)) << ",\"originZone\":" << quoted(e.originZone)
      << ",\"dest\":" << quoted(v.dest) << ",\"destCity\":" << quoted(waiting ? "" : cityOf(v.dest)) << ",\"destZone\":" << quoted(e.destZone)
      << ",\"dep\":" << (f.actDep ? f.actDep : f.estDep) << ",\"arr\":" << (f.actArr ? f.actArr : f.estArr) << ",\"progress\":" << v.progress
      << ",\"minutesLeft\":" << v.minutesLeft << ",\"lateMin\":" << (f.schedArr ? (f.estArr - f.schedArr) / 60 : 0) << ",\"stale\":" << yes(v.stale)
      << ",\"estimated\":" << yes(v.airborne() && v.estimated) << ",\"type\":" << quoted(f.type) << ",\"gate\":" << quoted(f.gate) << ",\"bags\":" << quoted(f.bags)
      << ",\"pickup\":" << yes(e.pickup) << ",\"drive\":" << way.minutes << ",\"routed\":" << yes(way.routed)
      << ",\"registration\":" << quoted(f.registration) << ",\"altitude\":" << static_cast<long>(v.altFt) << ",\"speed\":" << static_cast<long>(v.speedMph)
      << ",\"offRoute\":" << yes(f.offRoute) << ",\"scheduled\":" << yes(f.schedArr != 0) << ",\"hasLogo\":" << yes(f.logo != nullptr) << "}";
  }
  o << "],\"screens\":[";
  for (int i = 0; i < 7; i++) o << (i ? "," : "") << "{\"name\":\"" << screens[i] << "\",\"on\":" << yes(in_.settings.enabled(static_cast<Screen>(i))) << "}";
  o << "],\"slide\":" << in_.settings.slideSeconds << ",\"radius\":" << in_.settings.overheadRadiusMi << ",\"brightness\":" << brightness_
    << ",\"night\":" << yes(night_) << ",\"nightBrightness\":" << nightBrightness_ << ",\"nightFrom\":" << nightFrom_ << ",\"nightTo\":" << nightTo_ << ",\"extra\":" << extraMin_ << ",\"drives\":{";
  bool first = true;
  for (const auto& [code, minutes] : drives_) {
    o << (first ? "" : ",") << quoted(code) << ":" << minutes;
    first = false;
  }
  o << "},\"logos\":[";
  first = true;
  std::map<std::string, bool> all;
  for (const auto& l : logos_) all[l.first] = false;
  for (const auto& l : ownLogos_) all[l.first] = true;
  for (const auto& [code, own] : all) {
    o << (first ? "" : ",") << "{\"code\":" << quoted(code) << ",\"own\":" << yes(own) << "}";
    first = false;
  }
  o << "]}";
  return o.str();
}
