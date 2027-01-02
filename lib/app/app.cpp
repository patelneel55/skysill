#include "app.h"

#include <algorithm>
#include <cmath>

#include "codes.h"
#include "geo.h"
#include "flights/follow.h"
#include "route_maps.h"
#include "screens.h"
#include "text.h"
#include "timezone.h"

namespace {
uint32_t airlineColor(const std::string& code) {
  static const std::map<std::string, uint32_t> colors = {
      {"AA", 0x4a78ff}, {"DL", 0xe0364c}, {"AS", 0x28a99a}, {"B6", 0x3f7bff}, {"WN", 0xffb020}, {"BA", 0x4a78ff},
      {"LH", 0xffc917}, {"SQ", 0xe0a030}, {"AF", 0x5a70ff}, {"QF", 0xf03030}, {"AC", 0xf03030}, {"EK", 0xe03030}};
  const auto it = colors.find(code);
  return it == colors.end() ? 0xff5a4d : it->second;
}

}  // namespace

App::App(FlightSource& source, HttpClient* http, Storage* storage) : source_(source), web_(http), keeper_(storage), state_(loadState(keeper_)), modes_(keeper_) {
  if (!state_.entries.empty()) nextId_ = state_.entries.back().flight.id + 1;
  setHome(state_.home);
}

void App::save() {
  saveState(keeper_, state_);
  modes_.save();
}

void App::setHome(Place p) {
  changed_ = true;
  state_.home = std::move(p);
  homeZone_ = state_.home.known() ? zoneNear(state_.home.lat, state_.home.lon) : "";
  if (state_.home.known()) web_.setHome(state_.home.lat, state_.home.lon);
  else web_.clearHome();
}

void App::paint(TrackedFlight& f, const std::string& airline, Utc now) {
  web_.askLogo(airline, now);
  f.tailColor = airlineColor(airline);
  f.logo = web_.logo(airline);
}

void App::resolve(Entry& e, const FlightMatch& m) {
  e.key = m.key;
  e.originZone = m.originZone;
  e.destZone = m.destZone;
  TrackedFlight& f = e.flight;
  f.flightNo = m.flightNo;
  f.callsign = m.callsign;
  f.type = m.type;
  f.shape = m.shape;
  f.registration = m.registration;
  f.origin = m.origin;
  f.dest = m.dest;
}

const char* App::problemWith(const std::string& person, const std::string& flightNo, const std::string& date) const {
  if (state_.entries.size() >= kMaxFlights) return "The display holds 12 flights. Remove one first.";
  for (const auto& e : state_.entries)
    if (e.flight.person == person && e.flight.flightNo == flightNo && e.date == date) return "That flight is already on the list.";
  return nullptr;
}

const char* App::add(const std::string& rawName, const FlightMatch& m, const std::string& date, bool pickup, Utc now) {
  const std::string person = upper(trimmed(rawName));
  if (person.empty()) return "Who is flying? Pick or type a name.";
  if (person.size() > kMaxName) return "That name is too long for the display. Use 12 letters or fewer.";
  if (!showable(person)) return "The display can only show plain letters, without accents.";
  if (const char* problem = problemWith(person, m.flightNo, date)) return problem;
  Entry e;
  e.flight.id = nextId_++;
  e.flight.person = person;
  e.date = date;
  e.pickup = pickup;
  resolve(e, m);
  state_.entries.push_back(e);
  if (std::find(state_.people.begin(), state_.people.end(), person) == state_.people.end()) {
    state_.people.insert(state_.people.begin(), person);
    if (state_.people.size() > kMaxPeople) state_.people.pop_back();
  }
  changed_ = true;
  refresh(now);
  return nullptr;
}

void App::refresh(Utc now) {
  source_.setKey(state_.key);
  in_.settings = state_.settings;
  in_.flights.clear();
  if (!clockIsSet(now)) {  // nothing can be said about a flight yet, or asked
    in_.overhead.clear();
    in_.overheadKnown = false;
    dimmed_ = state_.settings.night;  // rather than light up a bedroom at 3 in the morning
    return;
  }
  refreshFollowed(now);
  // Nobody is waiting for a plane from the radar, so it goes once it has landed.
  const auto finished = [&](const Entry& e) { return e.picked() && !e.flight.paused && !needsAlert(e.flight) && !isActive(e.flight, now, state_.settings); };
  state_.entries.erase(std::remove_if(state_.entries.begin(), state_.entries.end(), finished), state_.entries.end());
  for (auto& e : state_.entries) {
    TrackedFlight& f = e.flight;
    if (e.key.empty()) {  // the source decides cheaply when it is still too early
      const auto found = source_.lookup(f.flightNo, e.date, now, false);
      e.choose = found.matches.size() > 1;  // never guess which one was meant
      if (found.matches.size() == 1) resolve(e, found.matches[0]);
    }
    if (!e.key.empty()) source_.refresh(e.key, f, now);
    if (const std::string route = f.origin + f.dest; route != e.mapped) {
      Airport a;
      if (!e.mapped.empty()) {  // the first guess at the route was wrong
        if (findAirport(f.origin, a)) e.originZone = a.zone;
        if (findAirport(f.dest, a)) e.destZone = a.zone;
      }
      f.map = makeRouteMap(f.origin, f.dest);
      e.mapped = route;
    }
    f.driveMin = -1;
    if (e.pickup && !f.dest.empty()) {
      web_.askDrive(f.dest, now);
      const int minutes = web_.drive(f.dest).minutes;
      if (minutes >= 0) f.driveMin = minutes + state_.settings.extraMin;
    }
    f.day = dayOf(f, now);
    paint(f, airlineOf(f.flightNo), now);
    in_.flights.push_back(f);
  }
  // Planes overhead show when nobody is flying, or when someone is choosing one
  // to follow, so that is when to ask for them.
  const bool idle = std::none_of(in_.flights.begin(), in_.flights.end(), [&](const TrackedFlight& f) { return isActive(f, now, state_.settings) || needsAlert(f); });
  Overhead up;
  const bool choosing = modes_.current().wantsPlanes();
  if (state_.home.known()) up = source_.overhead(state_.home.lat, state_.home.lon, state_.settings.overheadRadiusMi, choosing || (idle && state_.settings.enabled(Screen::Overhead)), now);
  in_.overhead = std::move(up.planes);
  in_.overheadKnown = up.known;
  if (modes_.current().wantsForecast()) web_.askForecast(now);
  if (modes_.current().wantsStation()) web_.askStation(now);
  dimmed_ = isNight(now);
}

// Only for planes whose screens are coming up, because it costs a lookup.
std::shared_ptr<const PlaneDay> App::dayOf(const TrackedFlight& f, Utc now) {
  if (f.registration.empty() || !state_.settings.enabled(Screen::Day) || !isActive(f, now, state_.settings)) return nullptr;
  return modes_.showsFlights() || f.day ? source_.day(f.registration, now) : nullptr;
}

int App::homeOffset(Utc now) const {
  const char* rule = zoneRule(homeZone_);
  return rule ? utcOffset(rule, now) : state_.settings.utcOffsetMin * 60;
}

bool App::isNight(Utc now) const {
  const Settings& s = state_.settings;
  if (!s.night || s.nightFrom == s.nightTo) return false;
  const int hour = static_cast<int>(((now + homeOffset(now)) / 3600) % 24);
  return s.nightFrom < s.nightTo ? hour >= s.nightFrom && hour < s.nightTo : hour >= s.nightFrom || hour < s.nightTo;
}

void App::frame(Utc now, double dt, Canvas& c) {
  if (now != now_ || changed_) {  // time is in whole seconds
    now_ = now;
    changed_ = false;
    refresh(now);
    refreshClocks(now);
    display_.update(in_, now);
  }
  if (keeper_.due(dt)) save();
  ear_.step(dt);
  heard_ -= dt;
  const auto inputs = controls_.update(dt);  // taken even during setup, so they do not pile up
  if (setup_ == Setup::Done) {
    // First the time that has passed, then what was done by the end of it.
    modes_.step(dt, context(), alerting());
    for (const Input& i : inputs) act(i);
    if (waitingForClock()) c.clear(), drawMessage(c, {}, "FINDING THE TIME", "ONE MOMENT", "WAITING FOR WI-FI");
    else if (alerting() || modes_.showsFlights()) {
      display_.frame(in_, dt, c);
      const Slide* slide = display_.rotator().current();
      if (slide && controls_.holding() > 0 && wasPicked(*slide)) drawHoldToFollow(c, true, controls_.holding());
    }
    else modes_.draw(c, context());
    if ((brightnessShown_ -= dt) > 0) drawBrightness(c, static_cast<int>(brightness() * 100 + .5));
    return;
  }
  c.clear();
  if (setup_ == Setup::Connecting) return drawMessage(c, {}, "CONNECTING TO", upper(state_.wifi).substr(0, 21), "ONE MOMENT");
  if (setup_ == Setup::Connected) return drawMessage(c, {std::string("http://") + kAddress, "", ""}, "SCAN TO FINISH", upper(kAddress), "OR OPEN ON PHONE");
  // The password keeps the home Wi-Fi password private while it is being sent.
  drawMessage(c, {std::string("WIFI:T:WPA;S:") + kSetupNetwork + ";P:", setupPassword_, ";;"},
              wifiFailed_ ? "TRY AGAIN" : "SCAN TO SET UP", kSetupNetwork, "PASSWORD " + setupPassword_);
}

/* ---- the knob and the button ---- */

// A mode that is calling, such as the alarm, comes first. The alert waits behind it.
bool App::alerting() const { return !modes_.calling() && std::any_of(in_.flights.begin(), in_.flights.end(), needsAlert); }

// The router takes longer to start than the display. Anything that does not need
// the time, such as a game, can be used meanwhile.
bool App::waitingForClock() const { return !clockIsSet(now_) && (modes_.showsFlights() || modes_.needsClock()); }

ModeContext App::context() {
  return {random_, *this, now_, local_, controls_.holding(), in_.overhead, in_.overheadKnown, state_.settings.overheadRadiusMi,
          cities_, sun_, web_.forecast(),
          {state_.home.lat, state_.home.lon, state_.home.known()}, web_.station(), heard_ > 0 ? &ear_.sound() : nullptr};
}

void App::hear(const int16_t* samples, size_t count) {
  constexpr double kGap = 1;  // without any for this long, there is no microphone
  if (!wantsSound()) return;
  if (heard_ <= 0) ear_ = {};
  heard_ = kGap;
  ear_.hear(samples, count);
}

double App::brightness() const {
  const double usual = (dimmed_ ? state_.settings.nightBrightness : state_.settings.brightness) / 100.0;
  return usual + (1 - usual) * modes_.current().light();
}

void App::act(const Input& i) {
  changed_ = true;
  if (i.gesture == Gesture::HeldTurn) {  // the same everywhere
    int& b = dimmed_ ? state_.settings.nightBrightness : state_.settings.brightness;
    b = std::clamp(((b + 5) / 10 + i.by) * 10, 10, 100);
    brightnessShown_ = 1.3;
    return;
  }
  if (alerting()) {
    if (i.gesture == Gesture::Press) dismiss();
    return;
  }
  if (waitingForClock() && i.gesture != Gesture::Press && i.gesture != Gesture::ButtonHold) return;
  const Slide* slide = display_.rotator().current();
  const bool live = modes_.showsFlights();
  const ModeContext now = context();
  // Steps into Follow a plane, at the one on screen.
  const auto openRadar = [&] {
    modes_.open("follow", now);
    static_cast<FollowMode&>(modes_.current()).choose(display_.planeShown());
  };
  switch (i.gesture) {
    case Gesture::Press: modes_.press(now); break;
    case Gesture::ButtonHold:
      if (modes_.calling()) return modes_.press(now);  // half asleep, a long push is a push
      modes_.home();
      display_.resume();
      break;
    case Gesture::Turn:
      if (live && slide && slide->screen == Screen::Overhead && display_.rotator().count() == 1) {
        // The radar is all there is, so the knob goes through its planes.
        openRadar();
        modes_.turn(i.by, now);
      } else if (live) display_.turn(i.by);
      else modes_.turn(i.by, now);
      break;
    case Gesture::Click:
      if (live && slide && slide->screen == Screen::Overhead) openRadar();
      else if (live) display_.resume();
      else {
        modes_.click(now);
        if (modes_.showsFlights()) display_.resume();
      }
      break;
    case Gesture::Down: modes_.down(i.ago, now); break;
    case Gesture::LongHold:
      if (live && slide && wasPicked(*slide)) {
        const auto e = std::find_if(state_.entries.begin(), state_.entries.end(), [&](const Entry& x) { return x.flight.id == slide->flightId; });
        stopFollowing(e == state_.entries.end() ? followed_.flight.callsign : e->flight.callsign);
        display_.resume();
      } else modes_.hold(now);
      break;
    case Gesture::Knock: modes_.knock(now); break;
    case Gesture::Shake: modes_.shake(now); break;
    case Gesture::HeldTurn: break;
  }
}

// Only the alert on screen. The phone page still lists the flight.
void App::dismiss() {
  const Slide* slide = display_.rotator().current();
  if (!slide || slide->screen != Screen::Alert) return;
  for (auto& e : state_.entries) if (e.flight.id == slide->flightId) e.flight.dismissed = true;
  for (auto& f : in_.flights) if (f.id == slide->flightId) f.dismissed = true;
  display_.update(in_, now_);
}

ModeHost::Tracked App::tracked(const OverheadPlane& p) const {
  if (p.callsign.empty()) return Tracked::No;
  if (followed_.on && followed_.flight.callsign == p.callsign) return Tracked::Picked;
  for (const Entry& e : state_.entries)
    if (e.flight.callsign == p.callsign && isActive(e.flight, now_, state_.settings)) return e.picked() ? Tracked::Picked : Tracked::Listed;
  return Tracked::No;
}

bool App::wasPicked(const Slide& s) const {
  return s.flightId == kFollowedId || std::any_of(state_.entries.begin(), state_.entries.end(), [&](const Entry& e) { return e.flight.id == s.flightId && e.picked(); });
}

void App::stopFollowing(const OverheadPlane& p) { stopFollowing(p.callsign); }

void App::stopFollowing(const std::string& callsign) {
  if (followed_.flight.callsign == callsign) followed_ = {}, in_.following = false;
  const auto same = [&](const Entry& e) { return e.picked() && e.flight.callsign == callsign; };
  state_.entries.erase(std::remove_if(state_.entries.begin(), state_.entries.end(), same), state_.entries.end());
  changed_ = true;
}

bool App::follow(const OverheadPlane& p) {
  changed_ = true;
  for (const Entry& e : state_.entries)
    if (e.flight.callsign == p.callsign && isActive(e.flight, now_, state_.settings)) return display_.show(e.flight.id), true;
  if (state_.entries.size() >= kMaxFlights) return false;
  followed_ = {};
  followed_.on = true;
  followed_.plane = p;
  followed_.since = now_;
  TrackedFlight& f = followed_.flight;
  f.flightNo = p.name, f.callsign = p.callsign, f.type = p.type, f.origin = p.origin, f.dest = p.dest;
  display_.show(kFollowedId);
  return true;
}

// With a FlightAware key, somebody adding this flight on a phone would get its
// schedule, so this looks that up too. False while the answer is on its way.
bool App::schedule(FlightMatch& m, Utc tookOff, Utc now) {
  constexpr int kWaitSec = 30, kDelaySec = 8 * 3600;
  if (state_.key.empty()) return true;
  const auto found = source_.lookup(m.flightNo, m.date, now);
  if (found.status == LookupStatus::Pending && now - followed_.since < kWaitSec) return false;
  Utc closest = kDelaySec;
  FlightMatch best = m;
  for (const FlightMatch& x : found.matches) {
    const Utc apart = std::abs(x.dep - tookOff);
    if (x.origin == m.origin && x.dest == m.dest && apart < closest) closest = apart, best = x;
  }
  m = best;
  return true;
}

// It becomes one of the flights as soon as it is known where it is going.
void App::refreshFollowed(Utc now) {
  in_.following = followed_.on;
  if (!followed_.on) return;
  constexpr int kLostSec = 5 * 60, kForgetSec = 45 * 60;
  TrackedFlight& f = followed_.flight;
  const PlaneSighting s = source_.sight(f.callsign, now);
  if (s.airborne) followed_.last = s;
  FlightMatch match = s.match;
  if (!match.key.empty() && state_.entries.size() < kMaxFlights && schedule(match, s.tookOff, now)) {
    Entry e;
    e.date = match.date.empty() ? s.match.date : match.date;
    resolve(e, match);
    if (e.flight.type.empty()) e.flight.type = f.type;
    if (e.flight.registration.empty()) e.flight.registration = s.match.registration;
    e.flight.callsign = f.callsign;  // it is the one in the air
    e.flight.id = nextId_++;
    // On its way already. The source puts these right, at once for a schedule.
    e.flight.actDep = s.tookOff, e.flight.estArr = s.lands, e.flight.updatedAt = match.key == s.match.key ? now : 0;
    display_.renamed(kFollowedId, e.flight.id);
    state_.entries.push_back(std::move(e));
    followed_ = {};
    in_.following = false;
    return;
  }

  const PlaneSighting& last = followed_.last;
  const Utc heard = std::max(last.at, followed_.since);
  if (now - heard > kForgetSec) {
    followed_ = {};
    in_.following = false;
    return;
  }
  // American private planes send their registration, and N401FN is not airline N4.
  const std::string& sign = f.callsign;
  const bool isPrivate = sign.size() > 1 && sign[0] == 'N' && sign[1] >= '0' && sign[1] <= '9';
  paint(f, isPrivate ? "" : airlineOf(f.flightNo), now);

  FollowedPlane& out = in_.followed;
  out.flight = makeView(f, now);
  out.hasRoute = !f.origin.empty() && !f.dest.empty();
  out.lost = now - heard > kLostSec;
  out.distanceMi = last.at ? milesBetween(state_.home.lat, state_.home.lon, last.lat, last.lon) : followed_.plane.distanceMi;
  out.flight.altFt = last.at ? last.altFt : followed_.plane.altFt;
  out.flight.speedMph = last.speedMph;
  out.flight.heading = std::max(0.0, last.heading), out.flight.climbFpm = last.climbFpm;
}

// Home first, then wherever people are flying from and to, then a few that are
// always there.
void App::refreshClocks(Utc now) {
  const auto minuteOf = [&](const char* rule) { return static_cast<int>(((now + utcOffset(rule, now)) / 60) % 1440); };
  const int offset = homeOffset(now);
  local_ = now + offset;
  sun_ = state_.home.known() ? sunTimes(state_.home.lat, state_.home.lon, local_ / 86400, offset) : SunTimes{};
  cities_.clear();
  cities_.push_back({"HOME", "", static_cast<int>(local_ % 86400 / 60)});
  const auto add = [&](const std::string& airport, const std::string& who) {
    Airport a;
    if (!findAirport(airport, a)) return;
    const char* rule = zoneRule(a.zone);
    const std::string name = upper(a.city);
    if (!rule || !showable(name)) return;
    for (const auto& c : cities_) if (c.name == name) return;
    cities_.push_back({name, who, minuteOf(rule)});
  };
  for (const auto& f : in_.flights) {
    if (f.actArr && now > f.actArr + 7 * 86400) continue;
    add(f.dest, f.person);
    add(f.origin, "");
  }
  for (const char* airport : {"JFK", "LAX", "LHR", "CDG", "DXB", "HND", "SYD"}) add(airport, "");
}

void App::startSetup(const std::string& setupPassword) {
  keeper_.forget();
  state_ = {};
  state_.wifi.clear();
  setHome({});
  removed_.clear();
  web_.forget();
  followed_ = {};
  in_ = {};
  modes_.restart();
  askForWifi(setupPassword);
}

void App::askForWifi(const std::string& setupPassword) {
  setup_ = Setup::NeedsWifi;
  setupPassword_ = setupPassword;
  wifiFailed_ = false;
  wifiBefore_.clear();
  changed_ = true;
}

void App::wifiResult(bool connected) {
  if (setup_ != Setup::Connecting) return;
  wifiPassword_.clear();
  wifiFailed_ = !connected;
  if (connected) setup_ = state_.home.known() ? Setup::Done : Setup::Connected;
  else if (wifiBefore_.empty()) setup_ = Setup::NeedsWifi;
  else {
    state_.wifi = wifiBefore_;
    setup_ = Setup::Done;
  }
  wifiBefore_.clear();
}
