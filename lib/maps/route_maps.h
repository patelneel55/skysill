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

// For utcOffset(). Null for a zone that no airport is in.
const char* zoneRule(const std::string& zone);
// The zone of the closest airport, which is close enough for a clock.
std::string zoneNear(double lat, double lon);

// Where on the display the route goes, in pixels, and what to work out.
struct MapFrame {
  float middleY = 16;
  float halfWidth = 56, halfHeight = 11;  // leaves room for the plane at both ends
  bool names = true;  // of what it flies over. Finding them takes most of the time
};
// Null when either airport is unknown.
std::shared_ptr<const RouteMap> makeRouteMap(const std::string& originIata, const std::string& destIata, const MapFrame& = {});
