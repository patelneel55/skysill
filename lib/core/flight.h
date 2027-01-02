// What we know about a flight, and what that means at a given moment.
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "route_map.h"
#include "settings.h"

using Logo = std::array<uint8_t, 24 * 24 * 3>;  // RGB rows, black is off

using Utc = int64_t;  // seconds since 1970, 0 = unknown
// False until the device has been online to learn the time, as after a power cut.
inline bool clockIsSet(Utc now) { return now >= 1600000000; }

enum class Phase { Scheduled, Delayed, Boarding, Climb, Cruise, Descent, Landed, Done, Cancelled, Diverted };
const char* phaseName(Phase);

// The drawings on the Aircraft screen. Narrow is also for types we do not know.
enum class AircraftShape { Narrow, NarrowLong, NarrowShort, Wide, Turboprop, RearJet, Jumbo747, A380 };

// Everywhere one aircraft goes in a day.
struct PlaneLeg {
  std::string from, to;
  Utc off = 0, on = 0;            // takeoff and landing, expected until they are known
  int offMinute = 0, onMinute = 0;  // on the clocks of the two airports
  int lateMin = 0;
  double miles = 0;
  bool left = false, landed = false;
};
struct PlaneDay {
  std::string registration;
  std::vector<PlaneLeg> legs;  // in order, one or more
};
// Where it is: 2.5 is halfway through the third leg, 2 is on the ground before it.
double placeIn(const PlaneDay&, Utc now);

// What a source of flight data says about one flight.
struct FlightStatus {
  std::string callsign, registration, type, origin, dest;
  AircraftShape shape = AircraftShape::Narrow;
  Utc schedDep = 0, estDep = 0, actDep = 0;
  Utc schedArr = 0, estArr = 0, actArr = 0;
  std::string gate, bags, arrivalTemp;
  std::string meetNote;       // shown on Pickup after landing
  bool cancelled = false, diverted = false;
  std::string divertedTo;
  bool offRoute = false;      // the plane with this flight number is somewhere else entirely
  Utc updatedAt = 0;          // last successful update, 0 = never
  bool hasLive = false;       // altitude and speed below come from ADS-B
  double liveAltFt = 0, liveSpeedMph = 0;
  double liveHeading = -1, liveClimbFpm = 0;  // degrees from north, -1 = unknown
  Utc liveAt = 0;
};

// The same, and what the user and the app add to it.
struct TrackedFlight : FlightStatus {
  int id = 0;
  std::string person, flightNo;
  int driveMin = -1;          // drive to the arrival airport, -1 = nobody is picking them up
  bool paused = false, dismissed = false;
  uint32_t tailColor = 0xff5a4d;
  std::shared_ptr<const Logo> logo;  // null = a plain tail in tailColor
  std::shared_ptr<const RouteMap> map;  // null when the route is unknown
  std::shared_ptr<const PlaneDay> day;  // null when nobody knows
};

// Everything the renderer needs, already worked out. Rebuild about once a second.
struct FlightView {
  int id = 0;
  std::string person, flightNo, callsign, registration, type, origin, dest;
  AircraftShape shape = AircraftShape::Narrow;
  Phase phase = Phase::Scheduled;
  double progress = 0;        // 0 until takeoff, 1 once landed
  int minutesLeft = 0;
  bool late = false, stale = false;
  bool estimated = true;      // altitude and speed are not live
  double altFt = 0, speedMph = 0;
  double heading = 0, climbFpm = 0;
  std::string headline;       // time left, or a status when not in the air
  std::string shortStatus;    // the same for Everyone, 6 characters at most
  std::vector<std::string> details;
  std::string gate, bags, arrivalTemp, meetNote, divertedTo;
  bool pickup = false;
  int leaveInMin = 0;
  uint32_t tailColor = 0;
  std::shared_ptr<const Logo> logo;
  std::shared_ptr<const RouteMap> map;  // null when the route is unknown
  std::shared_ptr<const PlaneDay> day;  // null when nobody knows
  double dayPlace = 0;                  // as from placeIn()

  // A flight picked from the radar has nobody on it.
  const std::string& who() const { return person.empty() ? flightNo : person; }
  bool landed() const { return progress >= 1; }
  bool airborne() const { return progress > 0 && progress < 1; }
};

FlightView makeView(const TrackedFlight&, Utc now);
bool isActive(const TrackedFlight&, Utc now, const Settings&);
bool needsAlert(const TrackedFlight&);

// Rough altitude for a point along the route, used when there is no live data
// and for the part of the profile that has not been flown yet.
constexpr double kCruiseFt = 37000;
double estimatedAltitude(double progress);

struct OverheadPlane {
  std::string name, type, origin, dest;  // origin and dest are empty when the route is unknown
  double altFt = 0, distanceMi = 0, bearing = 0;
  std::string callsign = {};  // empty when it does not send one, and then it cannot be followed
  std::string radio = {};     // what controllers call it, empty when that is unknown
  bool heavy = false;         // and they add that
};

// A plane picked from the radar, until its route is known. Then it is a flight
// like any other. Private planes never get that far.
struct FollowedPlane {
  FlightView flight;
  bool hasRoute = false;  // false: only where it is, not where it is going
  double distanceMi = 0;
  bool lost = false;      // no receiver has heard it for a while
  std::vector<std::string> facts() const;
};

std::string withCommas(double);
std::string hoursMinutes(int minutes);  // "3H 55M" or "45 MIN"
