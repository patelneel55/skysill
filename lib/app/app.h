// The whole device: what it remembers, what the knob and button do, and which
// picture is up. It does no networking or storage itself, so it runs the same on
// a computer and an ESP32. The web API it answers is in web_api.cpp.
//
// It belongs to one thread. Firmware must call everything here, web requests and
// answers from HttpClient included, from the loop that calls frame().
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "controls.h"
#include "display.h"
#include "http.h"
#include "modes.h"
#include "sky.h"
#include "source.h"
#include "storage.h"
#include "web_data.h"

constexpr const char* kProductName = "Skysill";
constexpr const char* kAddress = "skysill.local";
constexpr const char* kSetupNetwork = "SKYSILL";
// A small https page that asks the phone for GPS and hands it back, because
// browsers refuse GPS to plain http addresses. Source: web/locate.html. Empty
// until it is hosted somewhere; the setup page then offers search only.
constexpr const char* kLocateUrl = "";

struct Request {
  std::string method, path;
  std::map<std::string, std::string> params;  // query string and form fields together
  std::string host = {}, origin = {};         // those headers, to turn other websites away
};
struct Response {
  int status = 200;
  std::string type = "application/json", body;
};

struct Entry {
  TrackedFlight flight;
  std::string key;   // empty while waiting for the airline's schedule
  std::string date;  // as entered, YYYY-MM-DD at the origin
  std::string originZone, destZone;
  bool pickup = false;
  bool choose = false;  // the schedule is out, and the number is used twice that day
};

struct Place {
  std::string name;
  double lat = 0, lon = 0;
  bool known() const { return !name.empty(); }
};

enum class Setup { NeedsWifi, Connecting, Connected, Done };

class App : private ModeHost {
 public:
  // Without a client, drive times are guesses, logos are colored tails and the
  // weather is clear. Without storage, alarms and countdowns are forgotten.
  explicit App(FlightSource& source, HttpClient* http = nullptr, Storage* storage = nullptr) : source_(source), web_(http), modes_(storage) {}
  App(const App&) = delete;  // web answers point back here

  Response handle(const Request&, Utc now);
  void frame(Utc now, double dt, Canvas&);

  // Null, or the reason the flight could not be added.
  const char* add(const std::string& person, const FlightMatch&, const std::string& date, bool pickup, Utc now);
  void setKey(const std::string& key) { key_ = key, changed_ = true; }  // FlightAware, empty for none
  void setHome(Place);
  void startSetup(const std::string& setupPassword);  // 8 digits, new each time
  Setup setup() const { return setup_; }
  const std::string& wifiName() const { return wifi_; }
  const std::string& wifiPassword() const { return wifiPassword_; }  // only while connecting
  void wifiResult(bool connected);

  // The knob and button. Whatever reads them reports here.
  Controls& controls() { return controls_; }
  const Modes& modes() const { return modes_; }

  Display& display() { return display_; }
  const DisplayInput& input() const { return in_; }
  const std::vector<Entry>& entries() const { return entries_; }
  double brightness() const;
  Drive drive(const std::string& airport) const { return web_.drive(airport); }

 private:
  // app.cpp
  void refresh(Utc now);  // everything that depends on the time or on web answers
  void resolve(Entry&, const FlightMatch&);
  void paint(TrackedFlight&, const std::string& airline, Utc now);  // its logo and color
  const char* problemWith(const std::string& person, const std::string& flightNo, const std::string& date) const;
  int homeOffset(Utc now) const;  // seconds from UTC to the clock at home
  bool isNight(Utc now) const;
  bool alerting() const;
  void act(const Input&);
  void dismiss();
  void follow(const OverheadPlane&) override;
  void stopFollowing() override;
  void refreshFollowed(Utc now);
  void refreshClocks(Utc now);
  ModeContext context();

  // web_api.cpp
  Response route(const Request&, Utc now);
  std::string state(Utc now) const;
  Response lookup(const Request&, Utc now);
  Response addFlight(const Request&, Utc now);
  Response changeFlight(const Request&);
  Response undo();
  Response changeSettings(const Request&);
  Response joinWifi(const Request&);
  Response logo(const Request&) const;
  Response preview(const Request&, Utc now);

  struct Followed {
    bool on = false;
    OverheadPlane plane;  // as it was when it was picked
    TrackedFlight flight;
    std::string key;      // empty while the route is unknown
    PlaneSighting last;
    Utc since = 0;
  };

  FlightSource& source_;
  WebData web_;
  std::vector<Entry> entries_;
  std::vector<Entry> removed_;  // the last one, for undo
  std::vector<std::string> people_;
  int nextId_ = 1;
  Place home_;
  std::string homeZone_;
  std::string key_;
  DisplayInput in_;  // has the settings
  Display display_;
  Controls controls_;
  Modes modes_;
  Followed followed_;
  Random random_;

  Setup setup_ = Setup::Done;
  std::string wifi_ = "Home", wifiPassword_, setupPassword_;
  bool wifiFailed_ = false;

  // Worked out from the rest.
  Utc now_ = 0;
  bool changed_ = true;  // so work it out again, without waiting for the next second
  int64_t local_ = 0;  // the clock at home, as seconds since 1970 there
  std::vector<ClockCity> cities_;
  SunTimes sun_;
  bool dimmed_ = false;
  double brightnessShown_ = 0;  // seconds left to show it
};
