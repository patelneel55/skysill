// Real flights. Positions come from adsb.fi and routes from adsb.lol and
// adsbdb, all without an account. A FlightAware key adds schedules, delays,
// gates and bags. Limits and terms are in SCOPE.md.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "http.h"
#include "route_maps.h"
#include "source.h"
#include "storage.h"

struct Leg {
  Airport from, to;
};
struct Position {
  bool airborne = false, onGround = false;  // neither: nobody is receiving it
  double lat = 0, lon = 0, altFt = 0, speedMph = 0, climbFpm = 0, heading = -1;
  std::string registration, type;
};

// Where one aircraft goes today, from FlightAware.
struct PaidDay {
  std::shared_ptr<const PlaneDay> known;
  Utc asked = 0, used = 0;
};

// Free route lists are often out of date, so a route only counts if the plane
// is where that route would have it, going the right way.
bool fits(const Leg&, const Position&);

class LiveSource : public FlightSource {
 public:
  // With storage, a restart does not start the count of paid lookups again.
  explicit LiveSource(HttpClient&, Storage* = nullptr);
  LiveSource(const LiveSource&) = delete;  // web answers point back here

  LookupResult lookup(const std::string& flightNo, const std::string& date, Utc now, bool eager) override;
  void setKey(const std::string& key) override;
  std::string keyProblem() const override { return keyProblem_; }
  void refresh(const std::string& key, TrackedFlight&, Utc now) override;
  PlaneSighting sight(const std::string& callsign, Utc now) override;
  Overhead overhead(double lat, double lon, double miles, bool wanted, Utc now) override;
  std::shared_ptr<const PlaneDay> day(const std::string& registration, Utc now) override;

  static constexpr int kMonthlyCap = 900;  // of FlightAware's paid lookups
  static constexpr int kDayCap = 700;      // from here on they are only for flights, not for what else a plane does
  int lookupsThisMonth() const { return paid_; }
  size_t remembered() const { return tracks_.size() + sightings_.size() + searches_.size() + routes_.size() + days_.size(); }

 private:
  struct Routes {  // what the free lists say about one callsign
    std::vector<Leg> first, second;  // adsb.lol, adsbdb
    bool askedFirst = false, askedSecond = false, gotFirst = false, gotSecond = false, failed = false;
    Utc at = 0;
  };
  struct Sighting {
    Position now;
    Utc asked = 0, answered = 0, seen = 0;  // seen: last time it was in the air
    bool waiting = false;
  };
  struct Plane {
    std::string id, callsign;
    Position at;
    double miles = 0, bearing = 0;
  };
  struct Search {
    LookupResult result;
    Utc asked = 0, answered = 0;
  };
  struct Track {  // one departure being followed
    FlightStatus known;
    Leg leg;
    bool paid = false;    // times come from FlightAware
    bool placed = false;  // seen in the air, on this route
    std::string date;     // the day it leaves, at the origin
    Utc nextAsk = 0, usedSighting = 0, lastSeen = 0, used = 0;
    double milesLeft = 1e9, lastAltFt = 0;
  };

  Routes& routes(const std::string& callsign);
  void askSecond(const std::string& callsign, Routes&);
  // Null when no list has a leg that fits. `done` is false while still asking.
  const Leg* legFor(const std::string& callsign, const Position&, bool& done);
  Sighting& look(const std::string& callsign, int everySec);
  bool ask(const std::string& url, HttpClient::Done done);  // adsb.fi, false during a pause after errors

  void keepDays();

  LookupResult freeLookup(const std::string& flightNo, const std::string& callsign, const std::string& date);
  LookupResult paidLookup(const std::string& flightNo, const std::string& ident, const std::string& date, bool eager);
  void follow(Track&);
  void tick(Utc now);  // every call starts with this
  void forgetOld();
  bool pay();  // counts one FlightAware lookup, or refuses
  void paidAnswer(int status, int keyVersion);  // gives it back if they did not do the work
  void keepCount();
  int askEvery(const Track&) const;  // seconds between paid questions, 0 when there is nothing left to ask
  void askSchedule(const std::string& key, Track&);

  HttpClient& http_;
  Storage* storage_;
  Utc clock_ = 0;  // the latest `now`, for answers that arrive between calls
  std::string key_, keyProblem_;
  int keyVersion_ = 0, paid_ = 0, paidMonth_ = 0;
  Utc refusedUntil_ = 0;  // the key does not work, so leave it a while
  std::map<std::string, Routes> routes_;
  std::map<std::string, Sighting> sightings_;
  std::map<std::string, Search> searches_;
  std::map<std::string, Track> tracks_;
  std::map<std::string, PaidDay> days_;  // by registration
  std::vector<Plane> planes_;
  double lat_ = 0, lon_ = 0, miles_ = 0;
  int areaVersion_ = 0;
  Utc areaAsked_ = 0, areaAnswered_ = 0, pauseUntil_ = 0, tidied_ = 0;
  int pauseSec_ = 0;
  bool areaWaiting_ = false;
};
