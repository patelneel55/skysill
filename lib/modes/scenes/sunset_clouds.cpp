#include "art.h"
#include "scenes/scenes.h"

using namespace art;

void sunsetClouds(Canvas& c, float t) {
  for (int y = 0; y < 32; y++) c.rect(0, y, 128, 1, mix({60, 30, 110}, {255, 125, 60}, y / 31.f));
  static const Rgb colors[] = {0xffc9a8, 0xff9d8a, 0xe27a92};
  for (int i = 0; i < 7; i++) {
    const float w = 20 + scatter(i) * 22, x = wrap(scatter(i + 3) * 170 + t * (1.5f + i * .7f), 170) - 40, y = 5.f + i * 4;
    bar(c, x, y, w, 2, colors[i % 3], .85f);
    bar(c, x + 4, y - 1, w * .6f, 1, colors[i % 3], .85f);
    bar(c, x + 3, y + 2, w * .7f, 1, 0x8a4a80, .85f);
  }
}
