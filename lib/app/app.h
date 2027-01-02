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
#include "state.h"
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

enum class Setup { NeedsWifi, Connecting, Connected, Done };

class App : private ModeHost {
 public:
  // Picks up where it was when the power went, from what is in storage. Without
  // storage it forgets. Without a client, drive times are guesses, logos are
  // colored tails and the weather is clear.
  explicit App(FlightSource&, HttpClient* = nullptr, Storage* = nullptr);
  App(const App&) = delete;  // web answers point back here

  Response handle(const Request&, Utc now);
  void frame(Utc now, double dt, Canvas&);

  // Null, or the reason the flight could not be added.
  const char* add(const std::string& person, const FlightMatch&, const std::string& date, bool pickup, Utc now);
  void setKey(const std::string& key) { state_.key = key, changed_ = true; }  // FlightAware, empty for none
  void setHome(Place);
  bool needsSetup() const { return !state_.home.known(); }  // new, or stopped halfway
  void startSetup(const std::string& setupPassword);  // 8 digits, new each time. Forgets everything
  void askForWifi(const std::string& setupPassword);  // the same way, without forgetting anything
  Setup setup() const { return setup_; }
  const std::string& wifiName() const { return state_.wifi; }  // the one to join
  const std::string& setupPassword() const { return setupPassword_; }
  const std::string& wifiPassword() const { return wifiPassword_; }  // only while connecting
  void wifiResult(bool connected);
  void save();  // happens by itself every two seconds. Call it before a planned restart

  // The knob and button. Whatever reads them reports here.
  Controls& controls() { return controls_; }
  // The microphone should only be on while this is true. What it hears goes to
  // hear(), at Ear::kRate, and is forgotten right away.
  bool wantsSound() const { return setup_ == Setup::Done && modes_.wantsSound() && !alerting(); }
  void hear(const int16_t* samples, size_t count);
  const Modes& modes() const { return modes_; }

  Display& display() { return display_; }
  const DisplayInput& input() const { return in_; }
  const std::vector<Entry>& entries() const { return state_.entries; }
  double brightness() const;
  Drive drive(const std::string& airport) const { return web_.drive(airport); }

 private:
  // app.cpp
  void refresh(Utc now);  // everything that depends on the time or on web answers
  void resolve(Entry&, const FlightMatch&);
  void paint(TrackedFlight&, const std::string& airline, Utc now);  // its logo and color
  const char* problemWith(const std::string& person, const std::string& flightNo, const std::string& date) const;
  std::shared_ptr<const PlaneDay> dayOf(const TrackedFlight&, Utc now);
  int homeOffset(Utc now) const;  // seconds from UTC to the clock at home
  bool isNight(Utc now) const;
  bool alerting() const;
  bool waitingForClock() const;
  void act(const Input&);
  void dismiss();
  Tracked tracked(const OverheadPlane&) const override;
  bool follow(const OverheadPlane&) override;
  void stopFollowing(const OverheadPlane&) override;
  bool wasPicked(const Slide&) const;  // about a plane from the radar
  void stopFollowing(const std::string& callsign);
  bool schedule(FlightMatch&, Utc tookOff, Utc now);
  void refreshFollowed(Utc now);
  void refreshClocks(Utc now);
  ModeContext context();

  // web_api.cpp
  Response route(const Request&, Utc now);
  std::string stateJson(Utc now) const;
  Response lookup(const Request&, Utc now);
  Response addFlight(const Request&, Utc now);
  Response changeFlight(const Request&);
  Response undo();
  Response changeSettings(const Request&);
  Response joinWifi(const Request&);
  Response logo(const Request&) const;
  Response preview(const Request&, Utc now);

  // A plane from the radar whose route is not known, or not yet.
  struct Followed {
    bool on = false;
    OverheadPlane plane;  // as it was when it was picked
    TrackedFlight flight;
    PlaneSighting last;
    Utc since = 0;
  };

  FlightSource& source_;
  WebData web_;
  Keeper keeper_;
  State state_;  // everything that survives a power cut, apart from what each mode saves
  std::vector<Entry> removed_;  // the last one, for undo
  int nextId_ = 1;
  Display display_;
  Controls controls_;
  Ear ear_;
  double heard_ = 0;  // seconds until it counts as silent
  Modes modes_;
  Followed followed_;
  Random random_;

  Setup setup_ = Setup::Done;
  std::string wifiPassword_, setupPassword_;
  std::string wifiTried_, wifiBefore_;  // before: the one to go back to if that does not work
  bool wifiFailed_ = false;

  // Worked out from the rest.
  Utc now_ = 0;
  bool changed_ = true;  // so work it out again, without waiting for the next second
  DisplayInput in_;
  std::string homeZone_;
  int64_t local_ = 0;  // the clock at home, as seconds since 1970 there
  std::vector<ClockCity> cities_;
  SunTimes sun_;
  bool dimmed_ = false;
  double brightnessShown_ = 0;  // seconds left to show it
};
