// Compares every screen with frames captured from simulator.html.
// Usage: test_golden <golden folder> <folder for mismatches>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>

#include "../desktop/png.h"
#include "check.h"
#include "fixtures/people.h"
#include "screens.h"

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  const std::string dir = argv[1], out = argv[2];
  std::ifstream index(dir + "/cases.txt");
  std::string line;
  int cases = 0, exact = 0, worst = 0;
  while (std::getline(index, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream in(line);
    std::string file, screen;
    double p, t;
    int who, count;
    CHECK(static_cast<bool>(in >> file >> screen >> p >> t >> who >> count));

    std::vector<FlightView> v;
    for (const auto& f : fixtures::stories(p)) v.push_back(makeView(fixtures::observe(f, fixtures::timeAt(p)), fixtures::timeAt(p)));
    v[0].shape = AircraftShape::Narrow;  // simulator.html has one drawing for every type
    Canvas c;
    if (screen == "flight") drawFlight(c, v[who], t);
    else if (screen == "everyone") drawEveryone(c, v.data(), count);
    else if (screen == "overhead") drawOverhead(c, fixtures::planes(), static_cast<size_t>(t / 4), 10, t);
    else if (screen == "map") drawMap(c, v[0]);
    else if (screen == "aircraft") drawAircraft(c, v[0], t);
    else if (screen == "deck") drawDeck(c, v[0]);
    else if (screen == "pickup") drawPickup(c, v[0], t);
    else CHECK(!"unknown screen");

    std::ifstream ppm(dir + "/" + file, std::ios::binary);
    const std::string raw((std::istreambuf_iterator<char>(ppm)), {});
    CHECK(raw.size() > Canvas::kBytes);
    if (raw.size() <= Canvas::kBytes) continue;
    const auto* want = reinterpret_cast<const uint8_t*>(raw.data() + raw.size() - Canvas::kBytes);
    int most = 0, wrong = 0;
    for (size_t i = 0; i < Canvas::kBytes; i++) {
      const int d = std::abs(want[i] - c.data()[i]);
      most = std::max(most, d);
      wrong += d > 0;
    }
    // The browser rounds each translucent layer differently: the radar sweep
    // stacks many of them, and the tail has soft edges. All else must be exact.
    const int allowed = screen == "overhead" ? 6 : screen == "flight" ? 2 : 0;
    cases++;
    exact += most == 0;
    worst = std::max(worst, most);
    if (most > allowed) {
      failures++;
      std::cerr << file << ": " << wrong << " values differ, by up to " << most << "\n";
      writePng(out + "/" + file + ".ours.png", c.data(), 8);
      writePng(out + "/" + file + ".simulator.png", want, 8);
    }
  }
  CHECK(cases > 0);
  std::cout << "golden: " << cases << " frames, " << exact << " identical, largest difference " << worst << " of 255, "
            << failures << " failed\n";
  return failures != 0;
}
