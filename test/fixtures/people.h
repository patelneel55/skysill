// The simulator's sample people and planes, expressed as real timestamps.
#pragma once
#include <vector>

#include "flight.h"
#include "phx_ewr_map.gen.h"

namespace fixtures {

constexpr Utc kNeelArrival = 1798317480;  // 26 December 2026, 3:38 pm in Newark
constexpr int kNeelMinutes = 235;
constexpr Utc kNeelDeparture = kNeelArrival - kNeelMinutes * 60;

// The full story of each flight. `observe` hides what has not happened yet.
inline TrackedFlight story(int id, const char* person, const char* number, const char* callsign, const char* type,
                           const char* registration, const char* origin, const char* dest, Utc dep, int minutes,
                           int lateMin, uint32_t color) {
  TrackedFlight f;
  f.id = id;
  f.person = person;
  f.flightNo = number;
  f.callsign = callsign;
  f.type = type;
  f.registration = registration;
  f.origin = origin;
  f.dest = dest;
  f.estDep = f.actDep = dep;
  f.schedDep = dep - lateMin * 60;
  f.estArr = f.actArr = dep + minutes * 60;
  f.schedArr = f.estArr - lateMin * 60;
  f.tailColor = color;
  return f;
}

inline TrackedFlight observe(TrackedFlight f, Utc now) {
  if (now <= f.actDep) f.actDep = 0;
  if (now < f.actArr) f.actArr = 0;
  f.updatedAt = now;
  return f;
}

// Everyone, placed where the simulator has them when Neel's progress is `p`.
inline std::vector<TrackedFlight> stories(double p) {
  const Utc now = kNeelDeparture + static_cast<Utc>(p * kNeelMinutes * 60 + .5);
  const auto departed = [&](double progress, int minutes) { return now - static_cast<Utc>(progress * minutes * 60 + .5); };
  std::vector<TrackedFlight> all = {
      story(1, "NEEL", "UA2834", "UAL2834", "737 MAX 9", "N47434", "PHX", "EWR", kNeelDeparture, kNeelMinutes, -20, 0xff5a4d),
      story(2, "MAYA", "AS386", "ASA386", "737-900", "N000AS", "SEA", "BOS", departed(p * .9 + .18 > 1 ? 1 : p * .9 + .18, 292), 292, 0, 0x28a99a),
      story(3, "ARJUN", "BA117", "BAW117", "777-200", "G-SAMP", "LHR", "JFK", departed(p * .62, 460), 460, 35, 0x4a78ff)};
  all[0].shape = all[1].shape = AircraftShape::NarrowLong;
  all[2].shape = AircraftShape::Wide;
  all[0].map = std::make_shared<RouteMap>(kPhxEwr);
  all[0].gate = "C112";
  all[0].bags = "6";
  all[0].arrivalTemp = "38F";
  all[0].driveMin = 25;
  all[0].meetNote = "MEET AT DOOR 4";
  return all;
}
inline Utc timeAt(double p) { return kNeelDeparture + static_cast<Utc>(p * kNeelMinutes * 60 + .5); }

inline std::vector<OverheadPlane> planes() {
  return {{"DL1187", "A321", "ATL", "BOS", 31200, 3.1, 310},
          {"B6402", "A320", "MCO", "JFK", 11400, 5.4, 95},
          {"LH411", "A350", "JFK", "MUC", 8900, 7.8, 200},
          {"FX1440", "767F", "MEM", "EWR", 6300, 9.2, 30}};
}
}  // namespace fixtures
