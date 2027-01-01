// Plays every screen in turn with the sample flights and writes raw RGB video
// to standard output. `make gif` turns it into docs/tour.gif for the README.
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "sample_source.h"
#include "screens.h"

namespace {
constexpr int kFps = 10, kSeconds = 6, kScale = 6;  // the size is repeated in the Makefile
constexpr double kStart = .7, kSpeed = 60;          // late enough in the flight for Pickup

// Each pixel as a round LED.
void writeFrame(const Canvas& c) {
  std::string out;
  for (int y = 0; y < Canvas::H * kScale; y++)
    for (int x = 0; x < Canvas::W * kScale; x++) {
      const double dx = (x % kScale + .5) / kScale - .5, dy = (y % kScale + .5) / kScale - .5;
      const uint8_t* p = c.data() + (y / kScale * Canvas::W + x / kScale) * 3;
      for (int i = 0; i < 3; i++) out += static_cast<char>(dx * dx + dy * dy < .43 * .43 ? std::max<int>(p[i], 10) : 10);
    }
  std::fwrite(out.data(), 1, out.size(), stdout);
}
}  // namespace

int main() {
  int frame = 0;
  Pilot pilot;
  SampleSource source;
  source.setKey("sample");
  source.lookup("UA2834", "2026-12-26", fixtures::timeAt(kStart));
  for (int s = 0; s < kScreenCount; s++) {
    const Screen screen = static_cast<Screen>(s);
    if (!infoFor(screen).optional) continue;
    for (int i = 0; i < kSeconds * kFps; i++, frame++) {
      const double t = static_cast<double>(i) / kFps;
      const double p = kStart + frame * kSpeed / kFps / (fixtures::kLeahMinutes * 60);
      const Utc now = fixtures::timeAt(p);
      std::vector<FlightView> v;
      for (const auto& f : fixtures::stories(p)) v.push_back(makeView(fixtures::observe(f, now), now));
      if ((v[0].day = source.day(v[0].registration, now))) v[0].dayPlace = placeIn(*v[0].day, now);
      pilot.fly(v[0], 1.0 / kFps);
      Canvas c;
      const auto planes = fixtures::planes();
      ScreenData d;
      d.flight = &v[0], d.instruments = &pilot.instruments();
      d.people = v.data(), d.peopleCount = static_cast<int>(v.size());
      d.planes = &planes, d.plane = static_cast<size_t>(t / 3);
      drawScreen(c, screen, d, t);
      if (t < kWipeSeconds) drawWipe(c, t / kWipeSeconds);
      writeFrame(c);
    }
  }
}
