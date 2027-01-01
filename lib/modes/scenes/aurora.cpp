#include "art.h"
#include "scenes/scenes.h"

using namespace art;

void aurora(Canvas& c, float t) {
  c.rect(0, 0, 128, 32, 0x030617);
  stars(c, t, .7f, 18);
  const float drift = std::sin(t * .13f) * 2;
  for (int x = 0; x < 128; x++) {
    const float wave = std::sin(x * .045f + t * .22f) + std::sin(x * .11f - t * .31f) * .6f;
    const float bright = .5f + .5f * std::sin(x * .075f - t * .4f + drift);
    const float flicker = .8f + .2f * std::sin(x * .9f + t), base = 19 + wave * 2.6f, height = 9 + bright * 9;
    for (int y = 0; y < height; y++) {
      const float k = y / height, glow = std::pow(1 - k, 1.3f) * (.25f + .75f * bright) * (y < 1 ? .6f : 1);
      c.blend(x, roundHalfUp(base - y), mix({54, 255, 140}, {170, 70, 255}, k * 1.15f), std::clamp(glow * flicker, 0.f, 1.f));
    }
  }
  for (int x = 0; x < 128; x++) {
    const float h = 3 + std::abs(std::sin(x * .052f + 1) * 5) + std::abs(std::sin(x * .17f) * 2);
    bar(c, static_cast<float>(x), 32 - h, 1, h, 0x02040b);
  }
}
