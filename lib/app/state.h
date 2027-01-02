// What the display must still know after a power cut, all in one place. Anything
// else in App is worked out from this, the time and the web.
//
// To remember something new: add it here, and to the list of fields for its
// record in state.cpp. Each list both writes and reads. What was saved before a
// field existed still loads, and the field keeps the value it starts with here.
#pragma once
#include <string>
#include <vector>

#include "flight.h"
#include "keeper.h"
#include "settings.h"

struct Entry {
  TrackedFlight flight;
  std::string key;   // empty while waiting for the airline's schedule
  std::string date;  // as entered, YYYY-MM-DD at the origin
  std::string originZone, destZone;
  bool pickup = false;

  bool picked() const { return flight.person.empty(); }  // from the radar, so nobody we know is on it

  // Not saved.
  bool choose = false;  // the schedule is out, and the number is used twice that day
  std::string mapped;   // the route that flight.map shows
  // Where it is saved, and the two times that drift all through a flight as
  // they were then.
  int slot = -1;
  Utc savedArr = 0, savedUpdate = 0;
};

struct Place {
  std::string name;
  double lat = 0, lon = 0;
  bool known() const { return !name.empty(); }
};

constexpr size_t kMaxFlights = 12, kMaxPeople = 12, kMaxName = 12;

struct State {
  std::string wifi = "Home";  // only its name. The password stays with the Wi-Fi software
  std::string key;            // FlightAware, empty for none
  Place home;                 // choosing it is the last step of first-time setup
  Settings settings;
  std::vector<std::string> people;  // who has been on a flight before, latest first
  std::vector<Entry> entries;       // in the order of their ids, which is the order they were added
};

// What is missing, damaged or makes no sense is left as it starts.
State loadState(Keeper&);
void saveState(Keeper&, State&);
