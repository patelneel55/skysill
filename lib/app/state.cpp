#include "state.h"

#include <algorithm>
#include <cmath>
#include <type_traits>

#include "../third_party/ArduinoJson.h"
#include "json.h"
#include "screens.h"
#include "text.h"

// Each record has one list of its fields, used in both directions: `f` is either
// a Writer or a Reader. Names are never changed or used again for something else.
namespace {
struct Writer {
  JsonWriter j;
  Writer() { j.object(); }
  template <class T>
  void operator()(const char* name, T& value) { j.field(name, value); }
  void operator()(const char* name, double& value) {  // places need more digits than JsonWriter gives
    char text[32];
    std::snprintf(text, sizeof text, "%.5f", value);
    j.field(name, std::string(text));
  }
  void operator()(const char* name, AircraftShape& shape) { j.field(name, static_cast<int>(shape)); }
  void operator()(const char* name, std::vector<std::string>& all) {
    j.array(name);
    for (const auto& one : all) j.item(one);
    j.end();
  }
  std::string text() { return j.end().text(); }
};

// Keeps the value it has when there is none, or one that makes no sense.
struct Reader {
  JsonDocument doc;
  bool ok;
  explicit Reader(const std::string& text) { ok = !text.empty() && !deserializeJson(doc, text) && doc.is<JsonObject>(); }
  template <class T>
  void operator()(const char* name, T& value) {
    if (doc[name].is<T>()) value = doc[name].as<T>();
  }
  void operator()(const char* name, std::string& value) {
    if (doc[name].is<const char*>()) value = doc[name].as<const char*>();
  }
  void operator()(const char* name, double& value) {
    if (doc[name].is<const char*>()) value = std::atof(doc[name].as<const char*>());
  }
  void operator()(const char* name, AircraftShape& shape) {
    const int n = doc[name] | 0;
    if (n >= 0 && n <= static_cast<int>(AircraftShape::A380)) shape = static_cast<AircraftShape>(n);
  }
  void operator()(const char* name, std::vector<std::string>& all) {
    for (JsonVariantConst one : doc[name].as<JsonArrayConst>()) if (one.is<const char*>()) all.push_back(one.as<const char*>());
  }
};

template <class F>
void device(F& f, State& s) {
  f("wifi", s.wifi);
  f("key", s.key);
  f("people", s.people);
}

template <class F>
void place(F& f, Place& p) {
  f("name", p.name);
  f("lat", p.lat);
  f("lon", p.lon);
}

template <class F>
void settings(F& f, Settings& s) {
  for (const NumberSetting& n : kNumberSettings) f(n.name, s.*n.value);
  for (int i = 0; i < kScreenCount; i++) {
    const Screen screen = static_cast<Screen>(i);
    if (!infoFor(screen).optional) continue;
    bool on = s.enabled(screen);
    f((std::string("screen-") + infoFor(screen).id).c_str(), on);
    s.enable(screen, on);
  }
}

template <class F>
void flight(F& f, Entry& e) {
  TrackedFlight& s = e.flight;
  f("id", s.id), f("person", s.person), f("flight", s.flightNo), f("date", e.date), f("key", e.key);
  f("pickup", e.pickup), f("paused", s.paused), f("dismissed", s.dismissed);
  f("originZone", e.originZone), f("destZone", e.destZone);
  f("callsign", s.callsign), f("registration", s.registration), f("type", s.type), f("shape", s.shape);
  f("origin", s.origin), f("dest", s.dest), f("gate", s.gate), f("bags", s.bags);
  f("schedDep", s.schedDep), f("estDep", s.estDep), f("actDep", s.actDep), f("schedArr", s.schedArr), f("actArr", s.actArr);
  f("estArr", e.savedArr), f("updatedAt", e.savedUpdate);
  f("cancelled", s.cancelled), f("diverted", s.diverted), f("divertedTo", s.divertedTo), f("offRoute", s.offRoute);
}

// One record for each flight, so that a change to one writes only that one. The
// flash of an ESP32 takes up to 4,000 bytes a record, and a flight needs about 600.
std::string recordFor(int i) { return "flight" + std::to_string(i); }

bool sensible(const Entry& e) {
  const std::string& person = e.flight.person;
  return !person.empty() && person.size() <= kMaxName && showable(person) && !e.flight.flightNo.empty() && e.date.size() == 10 && e.flight.id > 0;
}
}  // namespace

State loadState(Keeper& keeper) {
  State s;
  {
    Reader r(keeper.load("device"));
    if (r.ok) device(r, s);
    if (s.people.size() > kMaxPeople) s.people.resize(kMaxPeople);
  }
  {
    Reader r(keeper.load("home"));
    Place p;
    if (r.ok) place(r, p);
    if (std::abs(p.lat) <= 90 && std::abs(p.lon) <= 180) s.home = p;
  }
  {
    Reader r(keeper.load("settings"));
    if (r.ok) settings(r, s.settings);
    for (const NumberSetting& n : kNumberSettings) s.settings.*n.value = std::clamp(s.settings.*n.value, n.low, n.high);
  }
  for (int i = 0; i < static_cast<int>(kMaxFlights); i++) {
    Reader r(keeper.load(recordFor(i)));
    if (!r.ok) continue;
    Entry e;
    flight(r, e);
    e.slot = i;
    e.flight.estArr = e.savedArr, e.flight.updatedAt = e.savedUpdate;
    const auto sameId = [&](const Entry& other) { return other.flight.id == e.flight.id; };
    if (sensible(e) && std::none_of(s.entries.begin(), s.entries.end(), sameId)) s.entries.push_back(std::move(e));
  }
  std::sort(s.entries.begin(), s.entries.end(), [](const Entry& a, const Entry& b) { return a.flight.id < b.flight.id; });
  return s;
}

void saveState(Keeper& keeper, State& s) {
  Writer about, prefs;
  device(about, s), settings(prefs, s.settings);
  keeper.keep("device", about.text());
  keeper.keep("settings", prefs.text());
  Writer where;
  place(where, s.home);
  keeper.keep("home", s.home.known() ? where.text() : "");

  // A flight stays in the slot it got, so that removing one does not write the rest.
  bool used[kMaxFlights] = {};
  for (const Entry& e : s.entries) if (e.slot >= 0) used[e.slot] = true;
  for (Entry& e : s.entries) {
    if (e.slot < 0) {
      e.slot = static_cast<int>(std::find(used, used + kMaxFlights, false) - used);
      used[e.slot] = true;
    }
    // In the air these two change every few seconds. Being a few minutes behind
    // after a power cut is fine: the next answer puts it right.
    const TrackedFlight& f = e.flight;
    if (f.actArr || f.updatedAt < e.savedUpdate || f.updatedAt - e.savedUpdate >= 5 * 60) e.savedArr = f.estArr, e.savedUpdate = f.updatedAt;
    Writer w;
    flight(w, e);
    keeper.keep(recordFor(e.slot), w.text());
  }
  for (int i = 0; i < static_cast<int>(kMaxFlights); i++) if (!used[i]) keeper.keep(recordFor(i), "");
}
