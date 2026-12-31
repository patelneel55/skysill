// Renders every screen to PNG from fixtures. Usage: render_png <folder>
#include <iostream>

#include "../test/fixtures/people.h"
#include "png.h"
#include "screens.h"

int main(int argc, char** argv) {
  const std::string dir = argc > 1 ? argv[1] : ".";
  const auto view = [](int who, double p) {
    return makeView(fixtures::observe(fixtures::stories(p)[who], fixtures::timeAt(p)), fixtures::timeAt(p));
  };
  bool ok = true;
  const auto save = [&](const char* name, auto draw) {
    Canvas c;
    draw(c);
    ok &= writePng(dir + "/" + name + ".png", c.data(), 10);
  };
  save("flight", [&](Canvas& c) { drawFlight(c, view(0, .4), 0); });
  save("flight_landed", [&](Canvas& c) { drawFlight(c, view(0, 1), .4); });
  save("map", [&](Canvas& c) { drawMap(c, view(0, .4)); });
  save("aircraft", [&](Canvas& c) { drawAircraft(c, view(0, .4), 2); });
  save("deck", [&](Canvas& c) { drawDeck(c, view(0, .4)); });
  save("pickup", [&](Canvas& c) { drawPickup(c, view(0, .8), 0); });
  save("everyone", [&](Canvas& c) {
    const FlightView all[] = {view(0, .4), view(1, .4), view(2, .4)};
    drawEveryone(c, all, 3);
  });
  save("overhead", [&](Canvas& c) { drawOverhead(c, fixtures::planes(), 0, 10, 1); });
  save("overhead_empty", [&](Canvas& c) { drawOverhead(c, {}, 0, 10, 1); });
  save("alert_cancelled", [&](Canvas& c) {
    auto f = fixtures::stories(0)[0];
    f.cancelled = true;
    drawAlert(c, makeView(f, fixtures::timeAt(0)));
  });
  save("alert_diverted", [&](Canvas& c) {
    auto f = fixtures::observe(fixtures::stories(.8)[0], fixtures::timeAt(.8));
    f.diverted = true;
    f.divertedTo = "PHL";
    drawAlert(c, makeView(f, fixtures::timeAt(.8)));
  });
  std::cout << (ok ? "Wrote screens to " : "Could not write to ") << dir << "\n";
  return !ok;
}
