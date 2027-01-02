// Stands in for FlightAware and ADS-B with made-up flights around 26 December
// 2026. It reveals events only as the simulator's clock reaches them.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "../test/fixtures/people.h"
#include "dates.h"
#include "geo.h"
#include "route_maps.h"
#include "source.h"
#include "timezone.h"

class SampleSource : public FlightSource {
 public:
  SampleSource() {
    base_ = fixtures::stories(.4);
    base_[1].gate = "B22";
    base_[2].gate = "7";
    const auto add = [&](const char* number, const char* callsign, const char* type, const char* reg, const char* from, const char* to,
                         int startMin, int minutes, int late, const char* gate) {
      base_.push_back(fixtures::story(0, "", number, callsign, type, reg, from, to, fixtures::kLeahDeparture + startMin * 60, minutes, late, 0));
      base_.back().gate = gate;
    };
    add("DL1187", "DAL1187", "A321", "N000DL", "ATL", "BOS", 60, 150, 0, "A18");
    add("SQ21", "SIA21", "A350-900", "9V-SMP", "EWR", "SIN", -180, 1110, 10, "T3 B4");
    add("LH411", "DLH411", "A350-900", "D-SAMP", "JFK", "MUC", 70, 455, -15, "L22");
    add("AF11", "AFR11", "777-300ER", "F-SAMP", "JFK", "CDG", 130, 430, 0, "K41");
    add("QF12", "QFA12", "787-9", "VH-SMP", "LAX", "SYD", 40, 915, 0, "56");
    add("WN1204", "SWA1204", "737-800", "N000WN", "DAL", "HOU", 45, 65, 0, "22");
    add("WN1204", "SWA1204", "737-800", "N000WN", "HOU", "MSY", 160, 65, 0, "B9");
  }

  void setKey(const std::string& key) override { hasKey_ = !key.empty(); }

  Overhead overhead(double, double, double miles, bool, Utc) override {
    Overhead up{!offline, {}};
    if (planes && !offline)
      for (const auto& p : fixtures::planes()) if (p.distanceMi <= miles) up.planes.push_back(p), up.planes.back().callsign = p.name, sayOn(up.planes.back());
    return up;
  }

  // The planes overhead fly on in a straight line once someone follows them.
  PlaneSighting sight(const std::string& callsign, Utc now) override {
    PlaneSighting out;
    if (offline) return out;
    for (const auto& p : fixtures::planes()) {
      if (p.name != callsign) continue;
      const Utc since = followedAt_.emplace(callsign, now).first->second;
      const std::string key = "overhead-" + callsign;
      if (!live_.count(key)) {
        live_[key] = fixtures::story(0, "", callsign.c_str(), callsign.c_str(), p.type.c_str(), "N000SK", p.origin.c_str(), p.dest.c_str(), since - 70 * 60, 130, 0, 0);
      }
      out.match.key = key, out.match.flightNo = out.match.callsign = callsign, out.match.type = p.type;
      out.match.origin = p.origin, out.match.dest = p.dest;
      out.match.originZone = zone(p.origin), out.match.destZone = zone(p.dest), out.match.date = "2026-12-26", out.match.registration = "N000SK";
      out.tookOff = since - 70 * 60, out.lands = since + 60 * 60;
      out.airborne = now < out.lands;
      out.at = std::min(now, out.lands);
      out.heading = p.bearing;
      const double miles = p.distanceMi + static_cast<double>(out.at - since) / 3600 * 420, b = p.bearing * 3.14159265 / 180;
      out.lat = 40.744 + miles * std::cos(b) / 69, out.lon = -74.032 + miles * std::sin(b) / 52.4;
      out.altFt = p.altFt, out.speedMph = 420;
    }
    return out;
  }

  LookupResult lookup(const std::string& number, const std::string& date, Utc now, bool = true) override {
    if (offline) return {LookupStatus::Failed, {}, ""};
    int y = 0, m = 0, d = 0;
    if (std::sscanf(date.c_str(), "%d-%d-%d", &y, &m, &d) != 3) return {};
    const int ahead = static_cast<int>(daysSince1970(y, m, d) - daysSince1970(2026, 12, 26));
    const double today = static_cast<double>(now - daysSince1970(2026, 12, 26) * 86400 - 5 * 3600) / 86400;
    LookupResult out;
    if (ahead < -1) return out;
    if (hasKey_ && ahead > today + 2) return {LookupStatus::TooEarly, {}, ""};
    for (size_t i = 0; i < base_.size(); i++) {
      if (base_[i].flightNo != number) continue;
      const std::string key = number + "-" + date + "-" + std::to_string(i);
      if (!live_.count(key)) {
        TrackedFlight f = base_[i];
        for (Utc* t : {&f.schedDep, &f.estDep, &f.actDep, &f.schedArr, &f.estArr, &f.actArr}) *t += ahead * 86400;
        live_[key] = f;
      }
      const TrackedFlight& f = live_[key];
      out.status = LookupStatus::Found;
      out.matches.push_back({key, number, f.callsign, f.type, f.registration, f.origin, f.dest, zone(f.origin), zone(f.dest), hasKey_ ? f.schedDep : 0, hasKey_ ? f.schedArr : 0, "", false, f.shape});
      if (!hasKey_) {  // the free route list has one route per number, and no aircraft
        out.matches.back().type = out.matches.back().registration = "";
        out.matches.back().shape = AircraftShape::Narrow;
        break;
      }
    }
    return out;
  }

  void refresh(const std::string& key, TrackedFlight& f, Utc now) override {
    const auto it = live_.find(key);
    if (it == live_.end() || offline) return;
    const TrackedFlight s = fixtures::observe(it->second, now);
    f.schedDep = s.schedDep, f.estDep = s.estDep, f.actDep = s.actDep;
    f.schedArr = s.schedArr, f.estArr = s.estArr, f.actArr = s.actArr;
    f.gate = s.gate, f.bags = s.bags, f.arrivalTemp = s.arrivalTemp, f.meetNote = s.meetNote;
    f.cancelled = s.cancelled, f.diverted = s.diverted, f.divertedTo = s.divertedTo;
    f.updatedAt = now;
    // What ADS-B adds once the plane is in the air.
    f.hasLive = f.actDep && !f.actArr;
    if (f.hasLive) {
      const double progress = static_cast<double>(now - f.actDep) / (f.estArr - f.actDep);
      f.liveAltFt = estimatedAltitude(progress);
      const double minutes = (f.estArr - f.actDep) / 60.0;
      f.liveClimbFpm = estimatedAltitude(progress + .5 / minutes) - estimatedAltitude(progress - .5 / minutes);
      f.liveHeading = f.map ? std::fmod(f.map->courseAt(progress) + 12 * std::sin(static_cast<double>(now) / 400) + 360, 360) : 90;
      f.liveAt = now;
      f.liveSpeedMph = 160 + 405 * std::min(1.0, f.liveAltFt / 33000);
      f.type = s.type, f.shape = s.shape, f.registration = s.registration;
    }
    if (!hasKey_) {
      f.schedDep = f.schedArr = f.estDep = 0;
      if (!f.actDep) f.estArr = 0;
      f.gate = f.bags = f.arrivalTemp = f.meetNote = "";
      f.cancelled = f.diverted = false;
    }
  }

  // Its own flight, with one before it and one after.
  std::shared_ptr<const PlaneDay> day(const std::string& registration, Utc now) override {
    if (!hasKey_ || offline) return nullptr;
    for (const auto& [key, f] : live_) {
      if (f.registration != registration || f.cancelled) continue;
      const auto leg = [&](const std::string& from, const std::string& to, Utc off, int minutes, int late) {
        PlaneLeg l;
        l.from = from, l.to = to, l.off = off, l.on = off + minutes * 60, l.lateMin = late;
        const auto minuteAt = [](const std::string& airport, Utc t) { return static_cast<int>((t + utcOffset(zoneRule(zone(airport)), t)) % 86400 / 60); };
        l.offMinute = minuteAt(from, l.off), l.onMinute = minuteAt(to, l.on);
        Airport a, b;
        if (findAirport(from, a) && findAirport(to, b)) l.miles = milesBetween(a.lat, a.lon, b.lat, b.lon);
        l.left = now >= l.off, l.landed = now >= l.on;
        return l;
      };
      auto d = std::make_shared<PlaneDay>();
      d->registration = registration;
      const int minutes = static_cast<int>((f.actArr - f.actDep) / 60), late = static_cast<int>((f.estArr - f.schedArr) / 60);
      if (minutes < 480) d->legs.push_back(leg("DEN", f.origin, f.actDep - 170 * 60, 115, 8));
      d->legs.push_back(leg(f.origin, f.dest, f.actDep, minutes, late));
      if (minutes < 480) d->legs.push_back(leg(f.dest, "ORD", f.actArr + 75 * 60, 150, 0));
      return d;
    }
    return nullptr;
  }

  TrackedFlight* story(const std::string& key) {
    const auto it = live_.find(key);
    return it == live_.end() ? nullptr : &it->second;
  }

  bool offline = false, planes = true;

 private:
  static void sayOn(OverheadPlane& p) {
    static const std::map<std::string, std::string> names = {{"DL", "DELTA"}, {"B6", "JETBLUE"}, {"LH", "LUFTHANSA"}, {"FX", "FEDEX"}};
    const auto it = names.find(p.name.substr(0, 2));
    if (it != names.end()) p.radio = it->second + " " + p.name.substr(2), p.heavy = p.type == "A350" || p.type == "767F";
  }

  static std::string zone(const std::string& code) {
    static const std::map<std::string, std::string> zones = {
        {"PHX", "America/Phoenix"}, {"SEA", "America/Los_Angeles"}, {"LAX", "America/Los_Angeles"}, {"LHR", "Europe/London"},
        {"SIN", "Asia/Singapore"}, {"MUC", "Europe/Berlin"}, {"CDG", "Europe/Paris"}, {"SYD", "Australia/Sydney"},
        {"DAL", "America/Chicago"}, {"HOU", "America/Chicago"}, {"MSY", "America/Chicago"}};
    const auto it = zones.find(code);
    return it == zones.end() ? "America/New_York" : it->second;
  }

  bool hasKey_ = true;
  std::vector<TrackedFlight> base_;
  std::map<std::string, TrackedFlight> live_;
  std::map<std::string, Utc> followedAt_;
};
