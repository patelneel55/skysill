// Everything the device remembers, and the web API that changes it. It does no
// networking or storage itself, so it runs the same on a computer and an ESP32.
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

struct Drive {
  int minutes = -1;
  bool routed = false;  // from real roads, not a guess from the distance
};

class App : private ModeHost {
 public:
  // Without a client, drive times are guesses, logos are colored tails and the
  // weather is clear. Without storage, alarms and countdowns are forgotten.
  explicit App(FlightSource& source, HttpClient* http = nullptr, Storage* storage = nullptr) : source_(source), http_(http), modes_(storage) {}
  App(const App&) = delete;  // web answers point back here

  Response handle(const Request&, Utc now);
  void frame(Utc now, double dt, Canvas&);

  // Null, or the reason the flight could not be added.
  const char* add(const std::string& person, const FlightMatch&, const std::string& date, bool pickup, Utc now);
  void setKey(const std::string& key) { key_ = key; }  // FlightAware, empty for none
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
  Drive drive(const std::string& airport) const;

 private:
  void refresh(Utc now);
  void resolve(Entry&, const FlightMatch&);
  std::string state(Utc now) const;
  Response lookup(const Request&, Utc now);
  Response addFlight(const Request&, Utc now);
  Response changeFlight(const Request&);
  Response changeSettings(const Request&);
  Response logo(const Request&) const;
  Response preview(const Request&, Utc now);
  void wantDrive(const std::string& airport, Utc now);
  void wantLogo(const std::string& airline, Utc now);
  void wantForecast(Utc now);
  bool mayAsk(const std::string& what, Utc now);
  bool isNight(Utc now) const;
  bool alerting() const;
  void act(const Input&);
  void dismiss();
  void follow(const OverheadPlane&) override;
  void stopFollowing() override;
  void refreshFollowed(Utc now);
  void refreshClocks(Utc now);
  ModeContext context();

  struct Followed {
    bool on = false;
    OverheadPlane plane;  // as it was when it was picked
    TrackedFlight flight;
    std::string key;      // empty while the route is unknown
    PlaneSighting last;
    Utc since = 0;
  };

  FlightSource& source_;
  HttpClient* http_;
  std::map<std::string, Utc> asked_;
  std::vector<Entry> entries_;
  std::vector<Entry> removed_;  // the last one, for undo
  std::vector<std::string> people_;
  std::map<std::string, int> drives_;  // from `home_`, by airport
  int homeVersion_ = 0;
  std::map<std::string, std::shared_ptr<const Logo>> logos_;
  Place home_;
  DisplayInput in_;
  Display display_;
  Controls controls_;
  Modes modes_;
  Followed followed_;
  Utc now_ = 0;
  std::string homeZone_;
  std::vector<ClockCity> cities_;
  int64_t local_ = 0;  // the clock at home, as seconds since 1970 there
  SunTimes sun_;
  Forecast forecast_;
  Utc forecastAt_ = 0;
  Random random_;
  double brightnessShown_ = 0;  // seconds left to show it
  Setup setup_ = Setup::Done;
  std::string wifi_ = "Home", wifiPassword_, setupPassword_;
  bool wifiFailed_ = false;
  int extraMin_ = 10;  // traffic, parking, walking in
  std::string key_;
  int brightness_ = 80, nightBrightness_ = 15, nightFrom_ = 22, nightTo_ = 7, utcOffsetMin_ = 0;
  bool night_ = false, dimmed_ = false;
  int nextId_ = 1;
};
