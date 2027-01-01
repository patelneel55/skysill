#include "art.h"
#include "scenes/scenes.h"

using namespace art;

void nightSky(Canvas& c, float t) {
  for (int y = 0; y < 32; y++) c.rect(0, y, 128, 1, Color(2 + y * .5f, 3 + y * .7f, 14 + y * 1.3f));
  stars(c, t, 1, 25, 60);
  const float x = wrap(t * 7, 150) - 10, y = 12 - x * .05f;
  c.px(x, y, kWhite);
  if (wrap(t, 1) < .15f) c.px(x - 2, y, 0xff3030);
  if (wrap(t, 1.3f) < .1f) c.px(x + 1, y, kGreen);
  for (int i = 0; i < 128; i++) c.rect(i, 29 - roundHalfUp(std::sin(i * .07f) * 1.5f + std::sin(i * .19f)), 1, 6, 0x03060c);
}
