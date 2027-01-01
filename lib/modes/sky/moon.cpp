#include "sky/moon.h"

#include <algorithm>

#include "art.h"

using namespace art;

namespace {
const char* phaseOf(double p) {
  return p < 7 || p > 353 ? "NEW MOON" : p < 83 ? "WAXING CRESCENT" : p < 97 ? "FIRST QUARTER" : p < 173 ? "WAXING GIBBOUS" : p < 187 ? "FULL MOON"
         : p < 263 ? "WANING GIBBOUS" : p < 277 ? "LAST QUARTER" : "WANING CRESCENT";
}

int nightsToFull(double utc) {
  int n = 0;
  while (n < 30 && std::abs(moonPhase(utc + n * 86400.0) - 180) > 6.2) n++;
  return n;
}

// The dark seas and the brightest craters, on a moon 26 dots wide.
constexpr float kSeas[][3] = {{-4, -5, 3.4f}, {2, -6, 2.6f}, {5, -3, 2.4f}, {-7, 0, 3}, {-3, 2, 2.2f}, {6, 2, 2}, {1, 0, 1.6f}};
constexpr float kCraters[][2] = {{2, 9}, {-5, 7}, {8, -8}, {-9, -6}, {4, 6}};

void bigMoon(Canvas& c, int cx, int cy, int r, double phase, bool upsideDown) {
  const float k = static_cast<float>(std::cos(phase * kPi / 180)), size = r / 13.f;
  const int way = upsideDown ? -1 : 1;
  for (int y = -r; y <= r; y++) {
    const float w = std::sqrt(r * r + r * .6f - y * y);
    for (int x = -static_cast<int>(w); x <= static_cast<int>(w); x++) {
      const float edge = w * k, lit = phase < 180 ? x - edge : -edge - x, a = std::clamp(lit / 2.2f + .5f, 0.f, 1.f);
      float ground = 1;
      for (const auto& s : kSeas) {
        const float dx = x - s[0] * size, dy = y - s[1] * size;
        if (dx * dx + dy * dy < s[2] * size * s[2] * size) ground = .68f;
      }
      for (const auto& s : kCraters) if (roundHalfUp(s[0] * size) == x && roundHalfUp(s[1] * size) == y) ground = .8f;
      const float light = (.13f + .87f * a) * ground * (1 - .18f * (x * x + y * y) / (r * r));
      c.px(cx + x * way, cy + y * way, Color(250 * light, 240 * light, (214 + 20 * (1 - a)) * light));
    }
  }
}
}  // namespace

void MoonMode::turn(int by, const ModeContext&) { ahead_ = std::clamp(ahead_ + by, 0, kFurthest); }

void MoonMode::step(double dt, const ModeContext& in) {
  t_.step(dt);
  shown_ += (ahead_ - shown_) * std::min(1.0, dt * 6);
  if (const int64_t night = in.day() + ahead_; night != counted_) counted_ = night, fullIn_ = nightsToFull(static_cast<double>(in.now) + ahead_ * 86400.0);
}

void MoonMode::draw(Canvas& c, const ModeContext& in) const {
  const int64_t day = in.day() + ahead_;
  drawMoon(c, {moonPhase(static_cast<double>(in.now) + shown_ * 86400), fullIn_, ahead_ ? std::string(weekdayText(day)) + " " + dateText(day) : "TONIGHT", in.home.lat < 0}, t_);
}

void drawMoon(Canvas& c, const MoonView& m, float t) {
  stars(c, t, .35f, 31, 22);
  c.rect(0, 0, 32, 32, kBlack);
  bigMoon(c, 16, 15, 14, m.phase, m.upsideDown);
  c.rect(35, 0, 93, 32, kBlack);
  c.text(kSmall, m.night, 36, 0, kAmber);
  c.text(kSmall, std::to_string(moonLitPercent(m.phase)) + "%", 128, 0, kGrey, Align::Right);
  c.text(kSmall, phaseOf(m.phase), 36, 12, kWhite);
  c.text(kSmall, !m.fullIn ? "FULL TONIGHT" : "FULL IN " + std::to_string(m.fullIn) + (m.fullIn > 1 ? " DAYS" : " DAY"), 36, 24, kGreen);
}
