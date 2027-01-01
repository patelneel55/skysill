#include "flight.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr int kBoardingMin = 40;
constexpr int kOnTimeSlackMin = 5;
constexpr int kStaleSec = 15 * 60;
constexpr int kGiveUpSec = 3 * 3600;  // no landing report this long after the expected landing

Utc firstKnown(Utc a, Utc b, Utc c = 0) { return a ? a : b ? b : c; }
int toMinutes(Utc seconds) { return static_cast<int>(std::floor(seconds / 60.0 + 0.5)); }
Utc departure(const TrackedFlight& f) { return firstKnown(f.actDep, f.estDep, f.schedDep); }
Utc arrival(const TrackedFlight& f) { return firstKnown(f.actArr, f.estArr, f.schedArr); }

std::string padded(int hours, int minutes, const char* format) {
  char buf[24];
  std::snprintf(buf, sizeof buf, format, hours, minutes);
  return buf;
}

// "20M EARLY", "1H35 LATE"
std::string timing(int lateMin) {
  if (std::abs(lateMin) <= kOnTimeSlackMin) return "ON TIME";
  const int m = std::abs(lateMin);
  return (m < 60 ? std::to_string(m) + "M" : padded(m / 60, m % 60, "%dH%02d")) + (lateMin > 0 ? " LATE" : " EARLY");
}
}  // namespace

const char* phaseName(Phase p) {
  static const char* const names[] = {"SCHEDULED", "DELAYED", "BOARDING", "CLIMB", "CRUISE",
                                      "DESCENT", "LANDED", "DONE", "CANCELLED", "DIVERTED"};
  return names[static_cast<int>(p)];
}

std::string withCommas(double value) {
  std::string s = std::to_string(static_cast<long long>(std::floor(value + 0.5)));
  for (int i = static_cast<int>(s.size()) - 3; i > (s[0] == '-' ? 1 : 0); i -= 3) s.insert(i, ",");
  return s;
}

std::string hoursMinutes(int m) {
  return m >= 60 ? padded(m / 60, m % 60, "%dH %02dM") : std::to_string(m) + " MIN";
}

double estimatedAltitude(double p) {
  if (p <= 0 || p >= 1) return 0;
  if (p < .11) return kCruiseFt * std::sin(p / .11 * kPi / 2);
  if (p > .87) return kCruiseFt * std::sin((1 - p) / .13 * kPi / 2);
  return kCruiseFt;
}

bool needsAlert(const TrackedFlight& f) { return !f.paused && !f.dismissed && (f.cancelled || f.diverted); }

bool isActive(const TrackedFlight& f, Utc now, const Settings& s) {
  if (f.paused || f.cancelled || !departure(f)) return false;
  if (f.actArr) return now < f.actArr + s.activeAfterMin * 60;
  if (arrival(f) && now > arrival(f) + kGiveUpSec) return false;
  return now >= departure(f) - s.activeBeforeMin * 60;
}

double placeIn(const PlaneDay& day, Utc now) {
  for (size_t i = 0; i < day.legs.size(); i++) {
    const PlaneLeg& l = day.legs[i];
    if (l.landed) continue;
    if (!l.left || l.on <= l.off) return static_cast<double>(i);
    return i + std::clamp(static_cast<double>(now - l.off) / (l.on - l.off), .02, .98);
  }
  return static_cast<double>(day.legs.size());
}

FlightView makeView(const TrackedFlight& f, Utc now) {
  FlightView v;
  v.id = f.id;
  v.person = f.person;
  v.flightNo = f.flightNo;
  v.callsign = f.callsign;
  v.registration = f.registration;
  v.type = f.type;
  v.shape = f.shape;
  v.origin = f.origin;
  v.dest = f.diverted && !f.divertedTo.empty() ? f.divertedTo : f.dest;
  v.gate = f.gate;
  v.bags = f.bags;
  v.arrivalTemp = f.arrivalTemp;
  v.meetNote = f.meetNote;
  v.divertedTo = f.divertedTo;
  v.tailColor = f.tailColor;
  v.logo = f.logo;
  v.map = f.map;
  v.day = f.day;
  if (v.day) v.dayPlace = placeIn(*v.day, now);

  const Utc dep = departure(f), arr = arrival(f);
  v.minutesLeft = std::max(0, toMinutes(arr - now));
  if (f.actArr) {
    v.progress = 1;
  } else if (f.actDep && arr > dep) {
    // Without a landing report the plane waits just short of the airport.
    v.progress = std::clamp(static_cast<double>(now - dep) / (arr - dep), 0.001, 0.995);
  }
  v.stale = v.airborne() && f.updatedAt && now - f.updatedAt > kStaleSec;

  const int lateMin = f.schedArr && arr ? toMinutes(arr - f.schedArr) : 0;
  v.late = lateMin > kOnTimeSlackMin;

  v.estimated = !(v.airborne() && f.hasLive);
  v.altFt = v.estimated ? estimatedAltitude(v.progress) : f.liveAltFt;
  v.speedMph = !v.airborne() ? 0 : v.estimated ? 160 + 405 * std::min(1.0, v.altFt / 33000) : f.liveSpeedMph;

  if (v.airborne()) {
    const double minutes = (arr - dep) / 60.0;
    v.climbFpm = !v.estimated ? f.liveClimbFpm : (estimatedAltitude(v.progress + .5 / minutes) - estimatedAltitude(v.progress - .5 / minutes));
    v.heading = !v.estimated && f.liveHeading >= 0 ? f.liveHeading : v.map ? v.map->courseAt(v.progress) : 90;
    // Between two reports it goes on as it was.
    if (!v.estimated && f.liveAt) v.altFt = std::max(0.0, v.altFt + v.climbFpm * std::clamp<double>(now - f.liveAt, 0, 60) / 60);
  }

  const int toDeparture = toMinutes(dep - now);
  if (f.cancelled) v.phase = Phase::Cancelled;
  else if (f.diverted) v.phase = Phase::Diverted;
  else if (v.landed()) v.phase = Phase::Landed;
  else if (v.airborne()) v.phase = v.progress < .11 ? Phase::Climb : v.progress > .87 ? Phase::Descent : Phase::Cruise;
  else if (toDeparture <= kBoardingMin) v.phase = Phase::Boarding;
  else v.phase = v.late ? Phase::Delayed : Phase::Scheduled;

  if (v.landed()) {
    v.headline = "LANDED";
    v.shortStatus = "HERE";
    if (!v.gate.empty()) v.details.push_back("GATE " + v.gate);
    if (!v.bags.empty()) v.details.push_back("BAGS " + v.bags);
  } else {
    if (v.airborne()) {
      v.headline = v.minutesLeft ? hoursMinutes(v.minutesLeft) : "LANDING";
      v.shortStatus = v.minutesLeft >= 60 ? padded(v.minutesLeft / 60, v.minutesLeft % 60, "%dH%02dM")
                                          : std::to_string(v.minutesLeft) + "M";
    } else {
      v.shortStatus = "SOON";
      if (v.phase == Phase::Boarding) v.headline = "BOARDING";
      else if (v.phase == Phase::Scheduled) v.headline = "IN " + hoursMinutes(toDeparture);
      else {
        v.headline = "DELAYED";
        v.details.push_back("IN " + hoursMinutes(toDeparture));
      }
    }
    if (!v.type.empty()) v.details.push_back(v.type);
    if (f.schedArr) v.details.push_back(timing(lateMin));  // without a schedule, nobody knows
    if (v.airborne() && v.map) {
      const std::string& over = v.map->spans[v.map->spanAt(v.progress)].name;
      if (!over.empty()) v.details.push_back(over.substr(0, 12));
    }
  }

  v.pickup = f.driveMin >= 0;
  v.leaveInMin = v.minutesLeft - std::max(0, f.driveMin);
  return v;
}

std::vector<std::string> FollowedPlane::facts() const {
  std::vector<std::string> out;
  if (flight.landed()) return {"LANDED"};
  if (lost && !hasRoute) return {"OUT OF RANGE"};
  if (!lost) out.push_back(withCommas(distanceMi) + " MI FROM YOU");
  out.push_back(withCommas(flight.altFt) + " FT");
  if (flight.speedMph > 0) out.push_back(withCommas(flight.speedMph) + " MPH");
  if (hasRoute) out.push_back(flight.minutesLeft ? "LANDS IN " + hoursMinutes(flight.minutesLeft) : "LANDING");
  return out;
}
