#include "art.h"
#include "scenes/scenes.h"

using namespace art;

void runwayAtDusk(Canvas& c, float t) {
  for (int y = 0; y < 17; y++) {
    const float k = y / 16.f;
    c.rect(0, y, 128, 1, Color(14 + 120 * k * k, 16 + 44 * k * k, 52 + 20 * k));
  }
  c.rect(0, 17, 128, 15, 0x07090f);
  for (int i = 0; i < 9; i++) {  // lights coming closer
    const float k = wrap(i / 9.f + t * .05f, 1), e = k * k * k, y = 17 + e * 15;
    for (const int side : {-1, 1}) c.px(64 + side * (2 + e * 50), y, kAmber);
    if (i % 2) bar(c, 64 - e * 2, y, 1 + e * 4, 1, 0xdfe6ff);
  }
  for (int i = 0; i < 14; i++) c.px(i * 9.7f + 2, 17, i % 3 ? kRed : kGreen);
  const float k = wrap(t, 9) / 9;
  if (k > .85f) return;
  c.px(64, 2 + k * 17, kWhite);  // someone landing ahead
  bar(c, 63 - k * 2, 2 + k * 17, 1, 1, kWhite);
  c.px(65 + k * 2, 2 + k * 17, kWhite);
}
