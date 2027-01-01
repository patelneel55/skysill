#include "clocks/world_clock.h"

#include "art.h"

using namespace art;

void WorldClockMode::turn(int by, const ModeContext& in) {
  if (s_.planning) s_.shift = std::clamp(s_.shift + by, -12, 12);
  else if (!in.cities.empty()) s_.city = wrapInt(static_cast<int>(s_.city) + by, static_cast<int>(in.cities.size()));
}

void WorldClockMode::draw(Canvas& c, const ModeContext& in) const {
  if (!in.cities.empty()) drawWorldClock(c, s_, in.cities[s_.city % in.cities.size()], static_cast<float>(t_));
}

void drawWorldClock(Canvas& c, const WorldClockState& s, const ClockCity& city, float t) {
  const int m = wrapInt(city.minute + s.shift * 60, 1440);
  const bool day = m >= 390 && m < 1140;
  const float f = day ? (m - 390) / 750.f : wrapInt(m - 1140, 1440) / 690.f;
  const int x = roundHalfUp(84 + f * 40), y = roundHalfUp(20 - std::sin(f * kPi) * 7);
  c.rect(80, 9, 48, 15, day ? 0x0e2f66 : 0x070b1c);
  if (!day)
    for (int i = 0; i < 9; i++) c.px(81 + scatter(i) * 46, 10 + scatter(i + 40) * 11, scatter(i + roundHalfUp(t)) > .3f ? 0x7f8cb0 : 0x38425e);
  for (int a = -3; a <= 3; a++)
    for (int b = -3; b <= 3; b++) {
      const bool shadow = !day && (a - 2) * (a - 2) + (b + 1) * (b + 1) < 5;
      if (a * a + b * b < 10 && !shadow && y + b < 24 && y + b > 8) c.px(x + a, y + b, day ? 0xffc020 : 0xdfe6ff);
    }
  c.rect(80, 24, 48, 1, day ? kGreen : Rgb(0x1f5a3c));

  const size_t room = 24 - std::min<size_t>(12, city.who.size());
  c.text(kSmall, city.name.substr(0, room), 0, 0, kBlue);
  c.text(kSmall, city.who, 128, 0, kAmber, Align::Right);
  c.text(kLarge, clockText(m), 0, 6, kWhite);
  if (!s.planning) return c.text(kSmall, day ? "DAYTIME" : "NIGHT", 0, 25, kGrey);
  const bool awake = m >= 540 && m < 1290;
  const std::string when = !s.shift ? "NOW " : (s.shift > 0 ? "+" : "") + std::to_string(s.shift) + "H ";
  c.text(kSmall, when + (awake ? "GOOD TO CALL" : "PROBABLY ASLEEP"), 0, 25, awake ? kGreen : kAmber);
}
