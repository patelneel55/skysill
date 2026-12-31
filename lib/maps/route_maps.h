// Draws the map for any route, once, when a flight is added.
#pragma once
#include <memory>
#include <string>

#include "route_map.h"

struct Airport {
  std::string code, city, zone;  // zone is an IANA name, like America/New_York
  double lat = 0, lon = 0;
};
bool findAirport(const std::string& iata, Airport& out);

// Null when either airport is unknown.
std::shared_ptr<const RouteMap> makeRouteMap(const std::string& originIata, const std::string& destIata);
