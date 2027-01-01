#include "cockpit.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "art.h"

using namespace art;

namespace {
constexpr float kDegree = kPi / 180;
constexpr float kMostTurn = 1.5f;   // degrees a second. Airliners turn at half of that when fast
constexpr float kMostBank = 25;

float towards(float from, float to, float seconds, float dt) { return from + (to - from) * std::min(1.f, dt / seconds); }

// A tape that runs past a window with the number in it.
void tape(Canvas& c, int x, int w, float value, int step, bool left, const std::string& now) {
  constexpr float kGap = 11;
  c.rect(x, 0, w, 32, 0x10141f);
  const int near = static_cast<int>(std::floor(value / step));
  for (int n = near - 2; n <= near + 3; n++) {
    const int y = roundHalfUp(15.5f - (n * step - value) / step * kGap);
    if (n < 0 || y < -4 || y > 36 || std::abs(y - 15.5f) < 9) continue;
    c.rect(left ? x + w - 3 : x, y, 3, 1, 0x7f8cb0);
    c.text(kSmall, std::to_string(n * step), left ? x + w - 4 : x + w, y - 3, 0x8f9ab8, Align::Right);
  }
  c.rect(x, 11, w, 10, kAmber);
  c.rect(x + 1, 12, w - 2, 8, kBlack);
  c.text(kSmall, now, x + w - 1, 13, kWhite, Align::Right);
}
}  // namespace

void Pilot::fly(const FlightView& v, double elapsed) {
  const float dt = static_cast<float>(elapsed), knots = static_cast<float>(v.speedMph / 1.15078), feet = static_cast<float>(v.altFt);
  const float fpm = static_cast<float>(v.climbFpm), heading = static_cast<float>(v.heading);
  const bool isNew = !flying_ || v.id != flightId_ || std::abs(feet - now_.feet) > 6000;
  if (isNew) {
    flying_ = true, flightId_ = v.id;
    now_.knots = knots, now_.feet = feet, now_.heading = heading, climbFpm_ = fpm, turning_ = 0, now_.bank = 0;
  } else {
    now_.knots = towards(now_.knots, knots, 5, dt);
    now_.feet = towards(now_.feet, feet, 4, dt);
    climbFpm_ = towards(climbFpm_, fpm, 3, dt);
    const float off = std::remainder(heading - now_.heading, 360.f);
    turning_ = towards(turning_, std::clamp(off / 6, -kMostTurn, kMostTurn), 2, dt);
    now_.heading = wrap(now_.heading + turning_ * dt, 360);
  }
  // In a level turn the bank follows from the speed and how fast it turns.
  now_.bank = std::clamp(std::atan(now_.knots * .5144f * turning_ * kDegree / 9.81f) / kDegree, -kMostBank, kMostBank);
  // The nose points a little above the way it flies, more so when slow.
  const float path = std::atan2(climbFpm_, std::max(80.f, now_.knots) * 101.27f) / kDegree;
  now_.pitch = std::clamp(path + 2 + std::clamp((250 - now_.knots) / 40, 0.f, 3.f), -10.f, 18.f);
  now_.climb = std::clamp(climbFpm_ / 2500, -1.f, 1.f);
}

void drawCockpit(Canvas& c, const Instruments& f) {
  constexpr int kLeft = 27, kRight = 93, kMiddle = 60, kCenter = 12;
  constexpr float kPerDegree = .85f;
  const float slope = -std::tan(f.bank * kDegree);  // leaning right lifts the horizon on the right
  for (int x = kLeft; x <= kRight; x++) {
    const float h = kCenter + f.pitch * kPerDegree + (x - kMiddle) * slope, sky = std::max(1.f, h);
    for (int y = 0; y < 25; y++) {
      Rgb color = kWhite;
      if (y < h - .5f) color = mix(Color(26, 92, 190), Color(74, 150, 232), std::clamp(y / sky, 0.f, 1.f));
      else if (y >= h + .5f) color = mix(Color(134, 84, 38), Color(78, 46, 20), std::clamp((y - h) / 14, 0.f, 1.f));
      c.px(x, y, color);
    }
  }
  for (const int p : {-10, -5, 5, 10, 15, 20}) {
    const float at = kCenter + (f.pitch - p) * kPerDegree;
    if (at < 1 || at > 23) continue;
    const int w = p % 10 ? 3 : 6;
    for (int q = -w; q <= w; q++) if (const float y = at + q * slope; y >= 0 && y < 24) c.px(kMiddle + q, y, 0xdfe8f6);
  }
  for (const int side : {-1, 1}) {
    const int x = kMiddle + (side < 0 ? -14 : 8);
    c.rect(x, kCenter, 7, 1, kBlack);
    c.rect(x, kCenter - 1, 7, 1, kAmber);
    c.px(kMiddle + side * 8, kCenter, kAmber);
  }
  c.rect(kMiddle - 1, kCenter - 1, 2, 2, kAmber);

  c.rect(kLeft, 25, 67, 7, 0x0c0f18);
  const int nearest = roundHalfUp(f.heading / 5) * 5;
  for (int h = nearest - 40; h <= nearest + 40; h += 5) {
    const float x = kMiddle + (h - f.heading) * 1.1f;
    if (x < kLeft + 1 || x > kRight - 1) continue;
    const int n = wrapInt(h, 360);
    if (n % 30 == 0) {
      char s[4] = {"NESW"[n / 90], 0};
      if (n % 90) std::snprintf(s, sizeof s, "%02d", n / 10);
      const float half = Canvas::textWidth(kSmall, s) / 2.f;
      if (x - half > kLeft && x + half < kRight + 1) c.text(kSmall, s, roundHalfUp(x - half) + 1, 26, n % 90 ? Rgb(0xcfd8ea) : kAmber);
    } else if (n % 10 == 0) {
      c.px(x, 31, 0x56607c);
    }
  }
  c.px(kMiddle, 25, kAmber);
  c.rect(kMiddle - 1, 24, 3, 1, kAmber);

  tape(c, 0, 26, f.knots, 20, true, std::to_string(roundHalfUp(f.knots)));
  tape(c, 95, 33, f.feet, 1000, false, withCommas(roundHalfUp(f.feet / 20) * 20));
  if (std::abs(f.climb) > .12f)
    for (int i = 0; i < 3; i++) c.rect(99 - i, f.climb > 0 ? 7 + i : 24 - i, 1 + i * 2, 1, kGreen);
}
