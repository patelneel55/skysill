// Driving times, the weather, airline logos and the space station, from free web services. Each has
// an address to ask and a way to read the answer; WebData does the asking and
// keeps what it learns. To add a service, add those two and a method there.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>

#include "flight.h"
#include "http.h"
#include "orbit.h"
#include "sky.h"

// Driving time from OpenStreetMap data, through the public OSRM server. It does
// not know about traffic. Policy: light use only, and credit OSRM and OSM.
std::string driveUrl(double fromLat, double fromLon, double toLat, double toLon);
int driveMinutesFrom(const std::string& json);  // -1 if there is no route

// The weather by the hour, yesterday to tomorrow, from Open-Meteo. Free for
// non-commercial use with credit. The place is rounded to about 10 km first.
std::string forecastUrl(double lat, double lon);
bool readForecast(const std::string& json, Forecast&);

// The space station's orbit, from CelesTrak. Free, but they ask for no more than
// one request every two hours.
std::string stationUrl();
bool readOrbit(const std::string& json, Orbit&);

// Airline logos by two-letter code. Neither address is an official public API,
// so expect it to stop working one day. The colored tail is the fallback.
std::string logoUrl(const std::string& airline);
std::shared_ptr<const Logo> logoFromPng(const std::string& png);  // null if it cannot be used
std::shared_ptr<const Logo> logoFromPixels(const uint8_t* rgba, int width, int height);

struct Drive {
  int minutes = -1;
  bool routed = false;  // from real roads, not a guess from the distance
};

// Nothing here waits. The `ask` functions fetch what is missing, at most every
// ten minutes, and the others answer with what is known by now.
class WebData {
 public:
  explicit WebData(HttpClient* http) : http_(http) {}  // null: guesses, plain tails and clear skies
  WebData(const WebData&) = delete;                    // web answers point back here

  void setHome(double lat, double lon);
  void clearHome();
  void forget();  // everything

  void askDrive(const std::string& airport, Utc now);
  Drive drive(const std::string& airport) const;  // from home, a guess until there is a route
  const std::map<std::string, int>& routedDrives() const { return drives_; }

  void askLogo(const std::string& airline, Utc now);
  std::shared_ptr<const Logo> logo(const std::string& airline) const;  // null if there is none
  const std::map<std::string, std::shared_ptr<const Logo>>& logos() const { return logos_; }

  void askForecast(Utc now);
  const Forecast& forecast() const { return forecast_; }

  void askStation(Utc now);
  const Orbit* station() const { return station_.known() ? &station_ : nullptr; }

 private:
  struct Asked {
    Utc at = 0;
    int wait = 0;     // seconds before asking again
    bool forHome = false;
  };
  void ask(const std::string& what, bool forHome, const std::string& url, Utc now, std::function<void(const std::string& body)> use);

  HttpClient* http_;
  std::map<std::string, Asked> asked_;
  bool hasHome_ = false;
  double lat_ = 0, lon_ = 0;
  int homeVersion_ = 0;  // answers about an earlier home are dropped
  std::map<std::string, int> drives_;
  std::map<std::string, std::shared_ptr<const Logo>> logos_;
  Forecast forecast_;
  Utc forecastAt_ = 0;
  Orbit station_;
  Utc stationAt_ = 0;
};
