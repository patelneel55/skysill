#include "scenes/window_seat.h"

#include "art.h"

using namespace art;

namespace {
constexpr int kRise = 350, kSet = 1140;  // on the day it is drawn for
constexpr double kLabelSeconds = 1.5;

struct Point { float x, y; };
template <size_t N>
void polygon(Canvas& c, const Point (&p)[N], Rgb color) {
  float low = p[0].y, high = p[0].y;
  for (const Point& q : p) low = std::min(low, q.y), high = std::max(high, q.y);
  for (int y = static_cast<int>(low); y <= static_cast<int>(high); y++) {
    float from = 1e9f, to = -1e9f;
    const float mid = y + .5f;
    for (size_t i = 0; i < N; i++) {
      const Point &a = p[i], &b = p[(i + 1) % N];
      if ((a.y <= mid) == (b.y <= mid)) continue;
      const float x = a.x + (mid - a.y) * (b.x - a.x) / (b.y - a.y);
      from = std::min(from, x), to = std::max(to, x);
    }
    if (from > to) continue;
    const int left = roundHalfUp(from);
    c.rect(left, y, std::max(1, roundHalfUp(to) - left), 1, color);
  }
}

void sunOrMoon(Canvas& c, float m) {
  if (m > kRise && m < kSet) {
    const float q = (m - kRise) / (kSet - kRise);
    const int x = roundHalfUp(8 + q * 88), y = roundHalfUp(19 - std::sin(q * kPi) * 14);
    for (int r = 8; r > 4; r--) disc(c, x, y, r, 0xffe0a0, .13f);
    return disc(c, x, y, 3, 0xfff2c8);
  }
  const float q = wrap(m - kSet, 1440) / 650;
  const int x = roundHalfUp(8 + q * 88), y = roundHalfUp(17 - std::sin(q * kPi) * 12);
  for (int a = -3; a <= 3; a++)
    for (int b = -3; b <= 3; b++)
      if (a * a + b * b < 12 && (a - 2) * (a - 2) + (b + 1) * (b + 1) > 6) c.px(x + a, y + b, 0xe6ecff);
}

void ground(Canvas& c, const Color& land, bool lit, float t) {
  for (int i = 0; i < 26; i++) {
    const float x = wrap(scatter(i + 7) * 150 - t * 3.2f, 150) - 10, y = 23 + scatter(i + 77) * 8;
    if (lit) c.px(x, y, i % 4 ? 0xffc35c : 0xffffff);
    else bar(c, x, y, 4 + scatter(i) * 6, 1, mix(land, {96, 150, 84}, scatter(i + 2) * .6f));
  }
}

void clouds(Canvas& c, const Color& horizon, bool dark, bool lightning, float day, float t) {
  const Color top = mix(dark ? Color(24, 27, 40) : Color(34, 38, 62), dark ? Color(104, 110, 128) : Color(238, 242, 250), day), low = mix(top, horizon, .35f);
  const bool flash = lightning && scatter(static_cast<int>(t * 6) % 9973) > .93f;
  const float where = flash ? scatter(static_cast<int>(t) % 9973) * 128 : 0;
  for (int layer = 0; layer < 3; layer++) {
    const Color color = mix(mix(top, low, 1 - layer * .4f), {}, layer * .07f);
    for (int x = 0; x < 128; x++) {
      const float u = x + t * (2 + layer * 2.4f);
      const float h = 3 + std::sin(u * .09f + layer * 2) * 1.6f + std::sin(u * .23f + layer) * 1.1f, y = 20 + layer * 3.4f - h * .6f;
      bar(c, static_cast<float>(x), y, 1, 32 - y, flash && std::abs(x - where) < 20 ? Color(225, 230, 255) : color);
    }
  }
}

void wing(Canvas& c, float day, float t) {
  static const Point upper[] = {{128, 24}, {128, 31}, {92, 22}, {88, 18}, {90, 18}}, under[] = {{128, 28}, {128, 32}, {98, 24.5f}}, tip[] = {{88, 18}, {91, 18}, {89, 12}, {87, 12}};
  polygon(c, upper, mix({28, 32, 46}, {196, 204, 218}, day));
  polygon(c, under, mix({18, 20, 30}, {140, 150, 170}, day));
  polygon(c, tip, mix({40, 44, 60}, {255, 90, 77}, .2f + day * .8f));
  c.px(87, 12, wrap(t, 1.4f) < .12f ? kWhite : kRed);
}

void frame(Canvas& c) {  // the rounded corners of the window
  for (int y = 0; y < 32; y++)
    for (int x = 0; x < 9; x++) {
      const int edge = std::max(0, 9 - std::min(y, 31 - y));
      if ((9 - x) * (9 - x) + edge * edge > 81) c.px(x, y, kBlack), c.px(127 - x, y, kBlack);
    }
}
}  // namespace

float windowMinute(float minute, const SunTimes& sun) {
  const float since = wrap(minute - sun.rise, 1440);
  if (since < sun.length) return kRise + since * (kSet - kRise) / sun.length;
  return wrap(kSet + (since - sun.length) * (1440 - kSet + kRise) / (1440 - sun.length), 1440);
}

void drawWindowSeat(Canvas& c, float m, Weather weather, float t) {
  const bool dark = weather == Weather::Rain || weather == Weather::Snow || weather == Weather::Storm;
  const float day = std::clamp(std::min(m - 330, 1170 - m) / 90, 0.f, 1.f);
  Sky sky = skyAt(m);
  if (dark) {
    const Color grey = {40 * (.35f + day), 44 * (.35f + day), 60 * (.35f + day)};
    sky = {mix(sky.top, grey, .7f), mix(sky.horizon, grey, .7f)};
  }
  paintSky(c, sky, 26);
  if (!dark) stars(c, t, 1 - day * 1.6f, 14), sunOrMoon(c, m);

  const Color land = mix({5, 8, 18}, {38, 92, 84}, day);
  c.rect(0, 22, 128, 10, land);
  if (weather == Weather::Clear) ground(c, land, day < .35f, t);
  else clouds(c, sky.horizon, dark, weather == Weather::Storm, day, t);

  if (weather == Weather::Snow) {
    for (int i = 0; i < 24; i++) c.blend(roundHalfUp(wrap(scatter(i) * 128 + t * (14 + scatter(i + 40) * 10), 140) - 6), roundHalfUp(wrap(scatter(i + 8) * 24 + t * 3, 24)), kWhite, .7f);
  } else if (dark) {
    for (int i = 0; i < 12; i++) bar(c, wrap(scatter(i) * 128 + t * 46, 140) - 6, scatter(i + 8) * 22, 4, 1, 0xb8c8ee, .5f);
  }
  wing(c, day, t);
  frame(c);
}

void WindowSeatMode::turn(int by, const ModeContext&) {
  ahead_ = std::clamp(ahead_ + by, -kFurthest, kFurthest);
  label_ = kLabelSeconds;
}

void WindowSeatMode::click(const ModeContext&) {
  ahead_ = 0;
  label_ = kLabelSeconds;
}

void WindowSeatMode::step(double dt, const ModeContext&) {
  t_ += dt;
  label_ -= dt;
  shown_ += (ahead_ - shown_) * std::min(1.f, static_cast<float>(dt) * 3);
}

void WindowSeatMode::draw(Canvas& c, const ModeContext& in) const {
  const float minute = static_cast<float>(in.local % 86400) / 60 + shown_ * 30;
  drawWindowSeat(c, windowMinute(minute, in.sun), in.forecast.at(in.now + static_cast<int64_t>(shown_ * 1800)), static_cast<float>(t_));
  if (label_ > 0) outlined(c, kSmall, ahead_ ? clockText(in.minute() + ahead_ * 30) : "NOW", 9, 3, kWhite);
}
