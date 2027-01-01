// Free web services: addresses to ask, and what to make of the answers.
#pragma once
#include <memory>
#include <string>

#include "flight.h"
#include "sky.h"

// Driving time from OpenStreetMap data, through the public OSRM server. It does
// not know about traffic. Policy: light use only, and credit OSRM and OSM.
std::string driveUrl(double fromLat, double fromLon, double toLat, double toLon);
int driveMinutesFrom(const std::string& json);  // -1 if there is no route

// The weather by the hour, yesterday to tomorrow, from Open-Meteo. Free for
// non-commercial use with credit. The place is rounded to about 10 km first.
std::string forecastUrl(double lat, double lon);
bool readForecast(const std::string& json, Forecast&);

// Airline logos by two-letter code. Neither address is an official public API,
// so expect it to stop working one day. The colored tail is the fallback.
std::string logoUrl(const std::string& airline);
std::shared_ptr<const Logo> logoFromPng(const std::string& png);  // null if it cannot be used
std::shared_ptr<const Logo> logoFromPixels(const uint8_t* rgba, int width, int height);
