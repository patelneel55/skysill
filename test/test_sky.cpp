// Where things are in the sky, and what the microphone makes of a sound. The
// places are compared with what the ephem and sgp4 packages for Python say.
#include <algorithm>
#include <cmath>
#include <vector>

#include "check.h"
#include "heavens.h"
#include "orbit.h"
#include "sound.h"
#include "web_data.h"

namespace {
const HomeSpot kNewYork = {40.71, -74.01, true};
constexpr Utc kNewYear = 1798747200;  // the evening of 31 December 2026 in New York

double between(const Spot& a, const Spot& b) {
  constexpr double rad = 3.14159265358979 / 180;
  return std::acos(std::min(1.0, std::sin(a.dec * rad) * std::sin(b.dec * rad) + std::cos(a.dec * rad) * std::cos(b.dec * rad) * std::cos((a.ra - b.ra) * rad))) / rad;
}

void planetsAndMoon() {
  struct Known { Planet planet; Spot at, moon; Look look; double lit; };
  const Known known[] = {{Planet::Mercury, {280.618, -24.792}, {199.085, -12.953}, {11.99, 221.56}, 39.5},
                         {Planet::Venus, {241.200, -17.413}, {313.513, -18.387}, {-14.71, 259.50}, 3.5},
                         {Planet::Mars, {163.014, 11.425}, {64.196, 26.439}, {-37.82, 3.05}, 81.1},
                         {Planet::Jupiter, {146.541, 14.526}, {195.341, -11.395}, {-28.75, 31.84}, 66.5},
                         {Planet::Saturn, {10.745, 2.095}, {310.520, -19.451}, {51.00, 170.36}, .6}};
  for (int i = 0; i < kPlanetCount; i++) {
    const double t = kNewYear + i * 777777.0;
    CHECK(between(planetAt(known[i].planet, t), known[i].at) < .5);
    CHECK(between(moonAt(t), known[i].moon) < .5);
    CHECK(std::abs(moonLitPercent(moonPhase(t)) - known[i].lit) < 1.5);
    const Look l = lookFrom(kNewYork, known[i].at, t);
    CHECK(std::abs(l.up - known[i].look.up) < .5);
    CHECK(std::abs(std::remainder(l.toward - known[i].look.toward, 360)) < .7);
  }
}

void whenToLook() {
  const Viewing saturn = nextViewing(kNewYork, planetAt(Planet::Saturn, kNewYear), kNewYear, 6);
  CHECK(saturn.any && !saturn.now);  // the sun has to set first
  CHECK(saturn.from > kNewYear && saturn.from < kNewYear + 86400);
  CHECK(saturn.first.up > 45);
  CHECK(!nextViewing(kNewYork, planetAt(Planet::Mercury, kNewYear), kNewYear, 6).any);  // behind the sun
  const Viewing later = nextViewing(kNewYork, planetAt(Planet::Saturn, kNewYear), saturn.from, 6);
  CHECK(later.now && later.from == saturn.from);
  CHECK(!nextViewing({-80, 0, true}, {0, 85}, kNewYear, 6).any);  // never up there
  CHECK_EQ(std::string(compassName(359)), "N");
  CHECK_EQ(std::string(compassName(46)), "NE");
}

Orbit station() {
  Orbit o;
  o.epoch = kNewYear - 3000.5;
  o.turnsPerDay = 15.49539, o.oval = .0005123, o.tilt = 51.6335, o.node = 123.4567, o.nearest = 222.333, o.along = 137.7777, o.drag = .00031415;
  return o;
}

void spaceStation() {
  const Satellite s(station());
  const double known[][4] = {{0, -3751.775, 5670.776, 4.771}, {10, -5124.320, 2963.516, 3338.287}, {500, 284.350, -5789.887, 3539.164},
                             {1440, 3386.163, -5886.927, -210.129}, {-3000, 4399.278, 1185.820, -5045.279}, {10000, 3849.906, -2685.316, -4915.236}};
  for (const auto& k : known) {
    const auto p = s.at(station().epoch + k[0] * 60);
    CHECK(std::hypot(p.x - k[1], p.y - k[2], p.z - k[3]) < .01);  // km
  }
  PassFinder finder;
  CHECK(finder.done());
  finder.start(station(), kNewYork, kNewYear);
  int frames = 0;
  while (!finder.done() && frames < 10000) finder.work(2), frames++;
  CHECK(frames < 900);  // half a minute on the display
  const Utc from[] = {1798801080, 1798890370, 1798973940};
  CHECK_EQ(finder.passes().size(), size_t{3});
  for (size_t i = 0; i < finder.passes().size(); i++) {
    const Pass& p = finder.passes()[i];
    CHECK(std::abs(p.from - from[i]) <= 10 && p.to > p.from && p.top >= 10);
  }
  CHECK(station().fresh(kNewYear) && !station().fresh(kNewYear + 11 * 86400) && !Orbit().fresh(kNewYear));
}

// The shape of CelesTrak's answer, with made-up numbers.
void orbitFromTheWeb() {
  const std::string good = R"json([{"OBJECT_NAME":"ISS (ZARYA)","EPOCH":"2026-12-31T19:09:59.500000","MEAN_MOTION":15.49539,"ECCENTRICITY":0.0005123,"INCLINATION":51.6335,
    "RA_OF_ASC_NODE":123.4567,"ARG_OF_PERICENTER":222.333,"MEAN_ANOMALY":137.7777,"BSTAR":0.00031415}])json";
  Orbit o;
  CHECK(readOrbit(good, o));
  CHECK_EQ(o.epoch, station().epoch);
  CHECK(std::abs(o.along - 137.7777) < 1e-4);
  CHECK(std::abs(o.drag - .00031415) < 1e-9);
  for (const char* bad : {"", "No GP data found", "[]", "{}", R"([{"EPOCH":"2026-12-31T19:09:59"}])", R"([{"EPOCH":"","MEAN_MOTION":15.5,"ECCENTRICITY":0,"INCLINATION":51.6}])"}) {
    Orbit same = o;
    CHECK(!readOrbit(bad, same));
    CHECK_EQ(same.epoch, o.epoch);
  }
}

std::vector<int16_t> tone(double hz, double size, double seconds) {
  std::vector<int16_t> out;
  for (int i = 0; i < seconds * Ear::kRate; i++) out.push_back(static_cast<int16_t>(size * std::sin(i * 2 * 3.14159265 * hz / Ear::kRate)));
  return out;
}
void play(Ear& ear, const std::vector<int16_t>& sound) {  // the way the display does, a frame at a time
  const size_t frame = Ear::kRate / 30;
  for (size_t i = 0; i < sound.size(); i += frame) ear.hear(sound.data() + i, std::min(frame, sound.size() - i)), ear.step(1 / 30.0);
}
int loudest(const Sound& s) { return static_cast<int>(std::max_element(std::begin(s.level), std::end(s.level)) - std::begin(s.level)); }

void hearing() {
  int last = -1;
  for (const double hz : {90.0, 220.0, 440.0, 1000.0, 3000.0, 6000.0}) {
    Ear ear;
    play(ear, tone(hz, 3000, 1));
    const int band = static_cast<int>(std::log(hz / 60) / std::log(7000 / 60.0) * Sound::kBands), heard = loudest(ear.sound());
    CHECK(std::abs(heard - band) <= 1);
    CHECK(heard > last);
    CHECK(ear.sound().level[heard] > .9f);
    CHECK(ear.sound().level[(heard + 16) % Sound::kBands] < .3f);
    last = heard;
  }
  Ear quiet, loud, room;
  play(quiet, tone(440, 200, 1)), play(loud, tone(440, 20000, 1)), play(room, tone(440, 8, 1));
  CHECK(std::abs(quiet.sound().level[loudest(quiet.sound())] - loud.sound().level[loudest(loud.sound())]) < .05f);  // it turns itself up
  for (const float v : room.sound().level) CHECK(v < .6f);
  Ear nothing;
  play(nothing, std::vector<int16_t>(Ear::kRate, 120));  // some microphones are never quite at zero
  for (const float v : nothing.sound().level) CHECK_EQ(v, 0.f);

  // A drum twice a second, over a steady note.
  Ear drum;
  int beats = 0;
  float before = 0;
  for (int i = 0; i < 8; i++) {
    std::vector<int16_t> bar = tone(900, 1200, .5);
    for (size_t k = 0; k < 1600; k++) bar[k] = static_cast<int16_t>(bar[k] + 9000 * std::exp(-static_cast<double>(k) / 500) * std::sin(static_cast<double>(k) * .03));
    const size_t frame = Ear::kRate / 30;
    for (size_t k = 0; k < bar.size(); k += frame) {
      drum.hear(bar.data() + k, std::min(frame, bar.size() - k)), drum.step(1 / 30.0);
      beats += drum.sound().beat > .5f && before <= .5f;
      before = drum.sound().beat;
    }
  }
  CHECK(beats >= 6 && beats <= 9);
}
}  // namespace

int main() {
  planetsAndMoon();
  whenToLook();
  spaceStation();
  orbitFromTheWeb();
  hearing();
  std::cout << "sky: " << (failures ? "FAILED" : "all passed") << "\n";
  return failures != 0;
}
