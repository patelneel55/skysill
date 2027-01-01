// Where flight information comes from. LiveSource asks the real services; the
// simulator also has made-up flights. Calls never wait: a source answers with
// what it knows now and fetches the rest in the background.
#pragma once
#include <string>
#include <vector>

#include "flight.h"

struct FlightMatch {
  std::string key;  // identifies this departure to the source
  std::string flightNo, callsign, type, registration, origin, dest;
  std::string originZone, destZone;  // IANA names; the browser turns them into local times
  Utc dep = 0, arr = 0;
  std::string date;    // when it is not the day that was asked for
  bool inAir = false;  // seen flying just now
  AircraftShape shape = AircraftShape::Narrow;
};

enum class LookupStatus { Found, NotFound, TooEarly, Failed, Pending };
struct LookupResult {
  LookupStatus status = LookupStatus::NotFound;
  std::vector<FlightMatch> matches;
  std::string note;  // why there is nothing, when there is more to say than "not found"
};

struct Overhead {
  bool known = false;  // false until there is a recent answer
  std::vector<OverheadPlane> planes;
};

// One plane, wherever it is now.
struct PlaneSighting {
  bool airborne = false;
  Utc at = 0;  // when it was last heard in the air, 0 = not yet
  double lat = 0, lon = 0, altFt = 0, speedMph = 0;  // from then
  double heading = -1, climbFpm = 0;
  FlightMatch match;            // its key is empty while the route is unknown
  Utc tookOff = 0, lands = 0;   // estimates, only with a route
};

class FlightSource {
 public:
  virtual ~FlightSource() = default;
  // Ask again while the answer is Pending. `eager` is for someone waiting at
  // the screen; without it, an old "not found" is good for hours.
  virtual LookupResult lookup(const std::string& flightNo, const std::string& date, Utc now, bool eager = true) = 0;
  // With a FlightAware key there are schedules, gates and delays. Without one, a
  // flight is only seen once it is in the air, and `dep` and `arr` stay 0 in matches.
  virtual void setKey(const std::string& key) = 0;
  virtual std::string keyProblem() const { return ""; }  // empty while the key works
  virtual void refresh(const std::string& key, TrackedFlight&, Utc now) = 0;
  // For following a plane from the radar. Free, even with a FlightAware key.
  virtual PlaneSighting sight(const std::string& callsign, Utc now) = 0;
  // Everywhere a plane goes today, by registration. Null while unknown, and
  // always without a FlightAware key, because each question costs money.
  virtual std::shared_ptr<const PlaneDay> day(const std::string& /*registration*/, Utc /*now*/) { return nullptr; }
  // Planes in the air within `miles`. Without `wanted`, nothing new is fetched.
  virtual Overhead overhead(double lat, double lon, double miles, bool wanted, Utc now) = 0;
};
