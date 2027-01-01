// Turns what aircraft broadcast into what people say, and back.
#pragma once
#include <string>

#include "flight.h"

// "UAL2834" -> "UA2834". Callsigns that are not a plain flight number, such as
// "EZY53RA" or "N509CQ", and airlines not in the table come back unchanged.
std::string flightNumberOf(const std::string& callsign);

// "UA2834" -> "UAL2834". Also takes a callsign as is. Empty if the airline is unknown.
std::string callsignOf(const std::string& flightNumber);

// "UA" for "UA2834" and for "UAL2834". Empty if there is no two-letter code.
std::string airlineOf(const std::string& flightNumber);

// What controllers call it: "SPEEDBIRD 117" for "BAW117". Empty if the airline is
// not in the table. Jets that can weigh 300,000 pounds or more add "HEAVY".
std::string radioName(const std::string& callsign);
bool isHeavy(const std::string& typeCode);

// "B39M" -> "737 MAX 9", 9 letters at most. Unknown codes come back unchanged.
std::string aircraftName(const std::string& typeCode);

// Which drawing looks most like it. Narrow for codes that are not listed.
AircraftShape aircraftShape(const std::string& typeCode);
