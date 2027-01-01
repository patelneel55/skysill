#include "art.h"
#include "scenes/scenes.h"

using namespace art;

namespace {
// Like scatter, but quick for the thousand numbers each frame needs.
float shuffle(uint32_t n) {
  n = (n ^ n >> 15) * 0x2c1b3c6du;
  n = (n ^ n >> 12) * 0x297a2d39u;
  return static_cast<float>((n ^ n >> 15) & 0xffff) / 65536.f;
}
}  // namespace

void cityAtNight(Canvas& c, float t) {
  paintSky(c, {{5, 7, 26}, {40, 26, 66}});
  stars(c, t, .6f, 12, 26);
  disc(c, 20, 6, 3, 0xffe9b8);
  const float plane = wrap(t * 6, 170) - 20;
  c.px(plane, 5, kWhite);
  if (wrap(t, 1) < .15f) c.px(plane - 2, 5, kRed);

  for (int b = 0, left = 0; left < 128; b++) {
    const int w = 7 + roundHalfUp(scatter(b + 11) * 8), h = 9 + roundHalfUp(scatter(b + 70) * 16);
    c.rect(left, 32 - h, w, h, b % 2 ? 0x0b0f22 : 0x0f1429);
    for (int y = 34 - h; y < 31; y += 2)
      for (int x = left + 1; x < left + w - 1; x += 2) {  // people come home and go to bed
        const uint32_t window = static_cast<uint32_t>(x * 37 + y * 101);
        const uint32_t evening = static_cast<uint32_t>(t * .12f + shuffle(window) * 9);
        if (shuffle(window + evening * 7919) > .52f) c.px(x, y, shuffle(window + 3) > .8f ? 0x8fc4ff : 0xffc35c);
      }
    if (h > 21) {
      c.rect(left + w / 2, 29 - h, 1, 3, 0x26304e);
      if (wrap(t, 1.6f) < .8f) c.px(left + w / 2, 29 - h, kRed);
    }
    left += w;
  }
}
