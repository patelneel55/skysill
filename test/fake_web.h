// Stands in for the internet, and for what the real services answer.
#pragma once
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "http.h"

inline bool has(const std::string& body, const std::string& what) { return body.find(what) != std::string::npos; }

struct FakeWeb : HttpClient {
  struct Asked {
    std::string url;
    Done done;
    std::string key;
  };
  std::vector<Asked> open;
  std::map<std::string, std::pair<int, std::string>> answers;  // by part of the address
  std::vector<std::string> all;
  void get(const std::string& url, Done done, const std::string& key) override {
    open.push_back({url, std::move(done), key});
    all.push_back(url);
  }
  void deliver() {  // everything without a planned answer is "not found"
    auto now = std::move(open);
    open.clear();
    for (auto& a : now) {
      std::pair<int, std::string> r{404, ""};
      for (const auto& [part, answer] : answers) if (has(a.url, part)) r = answer;
      a.done(r.first, r.second);
    }
  }
  int count(const std::string& part) const {
    int n = 0;
    for (const auto& u : all) n += has(u, part);
    return n;
  }
};

inline std::string plane(const char* callsign, double lat, double lon, int alt, int knots, int track, int climb) {
  char s[300];
  std::snprintf(s, sizeof s, R"({"ac":[{"flight":"%-8s","r":"N12114","t":"B752","alt_baro":%d,"gs":%d,"track":%d,"baro_rate":%d,"lat":%f,"lon":%f,"seen_pos":0.4,"category":"A3"}]})",
                callsign, alt, knots, track, climb, lat, lon);
  return s;
}
inline std::string route(const char* from, const char* to) { return std::string(R"({"_airports":[{"iata":")") + from + R"("},{"iata":")" + to + R"("}]})"; }

// One flight the way FlightAware describes it, with `more` fields at the end.
inline std::string schedule(const std::string& more, const char* dest = "EWR") {
  return R"({"fa_flight_id":"UAL2834-1-airline-7","ident_icao":"UAL2834","atc_ident":null,"registration":"N47434","aircraft_type":"B39M","gate_destination":"C112","terminal_destination":"C","baggage_claim":"6",
    "origin":{"code_iata":"PHX","timezone":"America/Phoenix"},"destination":{"code_iata":")" + std::string(dest) + R"(","timezone":"America/New_York"},
    "scheduled_out":"2026-12-31T17:03:00Z","estimated_out":"2026-12-31T17:38:00Z","scheduled_off":"2026-12-31T17:20:00Z","estimated_off":"2026-12-31T17:55:00Z",
    "scheduled_on":"2026-12-31T21:20:00Z","estimated_on":"2026-12-31T21:50:00Z","scheduled_in":"2026-12-31T21:30:00Z","estimated_in":"2026-12-31T22:05:00Z")" + more + "}";
}
