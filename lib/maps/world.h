// Borders, seas and airports in flash. See tools/build_maps.mjs.
#pragma once
#include <cstdint>

namespace world {
constexpr float kUnit = 182;  // steps per degree
enum class Kind : uint8_t { Country, CountryWithStates, State, Water };

struct Region {
  const char* name;
  Kind kind;
  uint32_t refs;   // first entry in kRefs
  int16_t box[4];  // west, south, east, north
};
struct AirportRow {
  char code[4];
  int16_t lat, lon;
  const char* city;
  uint16_t zone;  // in kZones
};

extern const int16_t kPoints[];     // longitude, latitude pairs
extern const uint32_t kArcStart[];  // arc n (from 1) is points kArcStart[n-1] up to kArcStart[n]
extern const int kArcCount;
extern const int16_t kRefs[];       // rings of arcs: negative runs backwards, 0 ends a ring
extern const Region kRegions[];
extern const int kRegionCount;
extern const AirportRow kAirports[];  // sorted by code
extern const int kAirportCount;
extern const char* const kZones[];  // IANA time zone names
extern const char* const kZoneRules[];  // the rule for each, see core/timezone.h
extern const int kZoneCount;
}  // namespace world
