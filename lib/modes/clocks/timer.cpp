#include "clocks/timer.h"

#include <cstdio>
#include <cstdlib>

#include "art.h"

using namespace art;

namespace {
constexpr double kDoneSeconds = 60;  // the finished timer stays up this long
constexpr int kLeast = 5, kMost = 95;

// The height of the plane, 0 to 9 rows off the runway.
float climb(float progress) { return std::min(1.f, std::min(progress, 1 - progress) * 5) * 9; }
}  // namespace

void TimerMode::reset() {
  s_.done = -1;
  s_.left = s_.minutes * 60;
}

void TimerMode::restore(const std::string& text) {
  s_.minutes = std::clamp(std::atoi(text.c_str()) / 5 * 5, kLeast, kMost);
  reset();
}

void TimerMode::turn(int by, const ModeContext&) {
  if (s_.running) return;
  s_.minutes = std::clamp(s_.minutes + by * 5, kLeast, kMost);
  reset();
}

void TimerMode::click(const ModeContext&) {
  if (s_.done >= 0) reset();
  else s_.running = !s_.running;
}

bool TimerMode::back(const ModeContext&) {
  if (s_.done >= 0) reset();
  return false;
}

void TimerMode::background(double dt, const ModeContext&) {
  leaving_ = false;
  if (s_.running && (s_.left -= dt) <= 0) {
    s_.left = 0;
    s_.running = false;
    s_.done = 0;
  } else if (s_.done >= 0 && (s_.done += dt) > kDoneSeconds) {
    reset();
    leaving_ = true;
  }
}

void drawTimer(Canvas& c, const TimerState& s) {
  const bool done = s.done >= 0;
  const float p = static_cast<float>(1 - s.left / (s.minutes * 60));
  if (done) {
    c.text(kMedium, "YOU'VE LANDED", 64, 3, kWhite, Align::Center);
    c.text(kSmall, std::to_string(s.minutes) + " MIN OF FOCUS", 64, 17, kGreen, Align::Center);
    const float r = wrap(static_cast<float>(s.done), 2) * 40;
    for (int i = 0; i < 40; i++) {
      const float a = 3.14f + i / 40.f * 3.14f, x = 118 + std::cos(a) * r, y = 30 + std::sin(a) * r * .5f;
      if (y > 26 || x > 112) c.px(x, y, kGreen);
    }
  } else {
    char text[24];
    const int left = roundHalfUp(s.left);
    std::snprintf(text, sizeof text, "%02d:%02d", left / 60, left % 60);
    c.text(kLarge, text, 64, -2, kWhite, Align::Center);
    if (!s.running) c.text(kSmall, p > 0 ? "PAUSED" : "SET", 0, 1, kAmber);
  }
  c.rect(0, 31, 128, 1, kFaint);
  for (int x = 2; x < 128; x += 6) c.rect(x, 31, 3, 1, 0x5b657b);
  if (!done)
    for (int x = 4; x <= 124; x++) {
      const float q = (x - 4) / 120.f;
      if (q <= p) c.px(x, 29 - climb(q), kAmber);
      else if (x % 3 == 0) c.px(x, 29 - climb(q), kFaint);
    }
  const float x = std::clamp(4 + 120 * p, 3.f, 124.f), h = climb(p);
  if (!done) bar(c, x - 4, 27 - h, 9, 5, kBlack);
  smallPlane(c, roundHalfUp(x), roundHalfUp(29 - h));
}
