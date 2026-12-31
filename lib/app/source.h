// Where flight information comes from. The device will use AeroAPI and ADS-B;
// the simulator has its own sample flights.
#pragma once
#include <string>
#include <vector>

#include "flight.h"

struct FlightMatch {
  std::string key;  // identifies this departure to the source
  std::string flightNo, callsign, type, registration, origin, dest;
  std::string originZone, destZone;  // IANA names; the browser turns them into local times
  Utc dep = 0, arr = 0;
};

enum class LookupStatus { Found, NotFound, TooEarly, Failed };
struct LookupResult {
  LookupStatus status = LookupStatus::NotFound;
  std::vector<FlightMatch> matches;
};

class FlightSource {
 public:
  virtual ~FlightSource() = default;
  virtual LookupResult lookup(const std::string& flightNo, const std::string& date, Utc now) = 0;
  // With a key there are schedules, gates and delays. Without one, a flight is
  // only seen once it is in the air, and `dep` and `arr` stay 0 in matches.
  virtual void setKey(bool hasKey) = 0;
  virtual void refresh(const std::string& key, TrackedFlight&, Utc now) = 0;
};
