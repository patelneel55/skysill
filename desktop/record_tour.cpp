// Plays every screen in turn with the sample flights and writes raw RGB video
// to standard output. `make gif` turns it into docs/tour.gif for the README.
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "../test/fixtures/people.h"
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
  const Screen tour[] = {Screen::Flight, Screen::Map, Screen::Aircraft, Screen::Deck, Screen::Pickup, Screen::Everyone, Screen::Overhead};
  int frame = 0;
  for (const Screen screen : tour)
    for (int i = 0; i < kSeconds * kFps; i++, frame++) {
      const double t = static_cast<double>(i) / kFps;
      const double p = kStart + frame * kSpeed / kFps / (fixtures::kLeahMinutes * 60);
      const Utc now = fixtures::timeAt(p);
      std::vector<FlightView> v;
      for (const auto& f : fixtures::stories(p)) v.push_back(makeView(fixtures::observe(f, now), now));
      Canvas c;
      switch (screen) {
        case Screen::Flight: drawFlight(c, v[0], t); break;
        case Screen::Map: drawMap(c, v[0]); break;
        case Screen::Aircraft: drawAircraft(c, v[0], t); break;
        case Screen::Deck: drawDeck(c, v[0]); break;
        case Screen::Pickup: drawPickup(c, v[0], t); break;
        case Screen::Everyone: drawEveryone(c, v.data(), static_cast<int>(v.size())); break;
        default: drawOverhead(c, fixtures::planes(), static_cast<size_t>(t / 3), 10, t);
      }
      if (t < kWipeSeconds) drawWipe(c, t / kWipeSeconds);
      writeFrame(c);
    }
}
