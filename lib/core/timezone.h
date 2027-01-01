// Local time anywhere, from the short rules that time zone files end with, such
// as "EST5EDT,M3.2.0,M11.1.0". lib/maps has the rule for every airport.
#pragma once
#include <cstdint>

// Seconds to add to UTC. 0 for a rule that makes no sense.
int utcOffset(const char* rule, int64_t utc);
