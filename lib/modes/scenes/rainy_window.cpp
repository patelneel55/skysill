#include "art.h"
#include "scenes/scenes.h"

using namespace art;

void rainyWindow(Canvas& c, float t) {
  c.rect(0, 0, 128, 32, 0x05070f);
  static const struct { int x, y, r; Rgb color; } lights[] = {{12, 20, 5, 0xff9a3c}, {30, 24, 4, 0xff4d4d},  {47, 18, 6, 0xffc35c}, {66, 23, 4, 0x5aa9ff},
                                                              {83, 19, 5, 0xff9a3c}, {99, 24, 4, 0x3ee07f}, {116, 18, 6, 0xffc35c}};
  for (int i = 0; i < 7; i++) {
    const auto& l = lights[i];
    disc(c, l.x, l.y, static_cast<float>(l.r), l.color, .2f + .06f * std::sin(t * .7f + i));
    disc(c, l.x, l.y, static_cast<float>(l.r - 2), l.color, .3f);
  }
  for (int i = 0; i < 26; i++) {  // each drop runs down a little, waits, then lets go
    const float wait = scatter(i + 60) * 9, k = wrap(t * (3 + scatter(i + 31) * 9) * .6f + wait * 9, 60);
    const float y = std::min(k, 8 + wait * 2) + std::max(0.f, k - 26) * 1.6f - 3;
    if (y > 34) continue;
    const int x = roundHalfUp(scatter(i + 5) * 128 + std::sin(y * .5f + i) * .8f);
    if (k > 26) for (int q = 1; q < 7; q++) c.blend(x, roundHalfUp(y - q), 0x9fc0ff, .32f * (1 - q / 7.f));
    c.blend(x, roundHalfUp(y), 0xe6f0ff, .9f);
    c.blend(x, roundHalfUp(y - 1), 0xa9c4f5, .5f);
  }
}
