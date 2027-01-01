#include "play/sketch.h"

#include <algorithm>
#include <cstdio>

#include "art.h"

using namespace art;

const Rgb kSketchInks[Sketch::kInks] = {0xffffff, 0xffb020, 0xff5a4d, 0x3ee07f, 0x5aa9ff, 0xff7ac0};

namespace {
constexpr int kWays[][2] = {{1, 0}, {1, 1}, {0, 1}, {1, -1}};
constexpr double kRestSeconds = 4;  // before it is written down, to spare the memory it goes to
constexpr int kDots = Canvas::W * Canvas::H;
constexpr char kZero = '0';  // the letters are the 64 from here: two dots each
}  // namespace

bool Sketch::empty() const {
  return std::all_of(dot_.begin(), dot_.end(), [](uint8_t d) { return !d; });
}

std::string Sketch::text() const {
  std::string out(kDots / 2, kZero);
  for (int i = 0; i < kDots; i += 2) out[i / 2] = static_cast<char>(kZero + dot_[i] * 8 + dot_[i + 1]);
  return out;
}

bool Sketch::read(const std::string& text) {
  if (text.size() != kDots / 2) return false;
  for (const char c : text) if (const int v = c - kZero; v < 0 || v > 63 || v / 8 > kInks || v % 8 > kInks) return false;
  for (int i = 0; i < kDots; i++) dot_[i] = static_cast<uint8_t>(i % 2 ? (text[i / 2] - kZero) % 8 : (text[i / 2] - kZero) / 8);
  return true;
}

void SketchMode::turn(int by, const ModeContext&) {
  if (tool_ >= 0) {
    tool_ = wrapInt(tool_ + by, kSketchTools);
    return;
  }
  if (shaking_ > 0) return;
  const auto put = [&] { if (!pen_.lifted) sketch_.put(pen_.x, pen_.y, pen_.ink + 1); };
  put();
  for (int i = 0; i < 2; i++) {
    const int x = pen_.x + kWays[pen_.way][0] * by, y = pen_.y + kWays[pen_.way][1] * by;
    if (x < 0 || x >= Canvas::W || y < 0 || y >= Canvas::H) break;
    pen_.x = x, pen_.y = y;
    put();
  }
  changed();
}

void SketchMode::click(const ModeContext& in) {
  if (tool_ < 0) {
    pen_.way = (pen_.way + 1) % 4;
  } else {
    if (tool_ < Sketch::kInks) pen_.ink = tool_, pen_.lifted = false;
    else if (tool_ == kLiftPen) pen_.lifted = !pen_.lifted;
    else shake(in);
    tool_ = -1;
  }
  changed();
}

void SketchMode::hold(const ModeContext&) {
  if (tool_ < 0) tool_ = pen_.lifted ? static_cast<int>(kLiftPen) : pen_.ink;
}

void SketchMode::shake(const ModeContext&) {
  tool_ = -1;
  if (!sketch_.empty()) shaking_ = 1;
}

bool SketchMode::back(const ModeContext&) {
  const bool was = tool_ >= 0;
  tool_ = -1;
  return was;
}

void SketchMode::step(double dt, const ModeContext&) {
  t_.step(dt);
  if (shaking_ <= 0 || (shaking_ -= dt) > 0) return;
  sketch_.clear();
  changed();
}

void SketchMode::background(double dt, const ModeContext&) {
  if (restedFor_ < 0 || (restedFor_ += dt) < kRestSeconds) return;
  restedFor_ = -1;
  char pen[40];
  std::snprintf(pen, sizeof pen, "%d %d %d %d %d ", pen_.x, pen_.y, pen_.way, pen_.ink, pen_.lifted);
  written_ = pen + (sketch_.empty() ? "-" : sketch_.text());
}

void SketchMode::restore(const std::string& text) {
  int x, y, way, ink, lifted, used = 0;
  if (std::sscanf(text.c_str(), "%d %d %d %d %d %n", &x, &y, &way, &ink, &lifted, &used) != 5 || !used) return;
  if (x < 0 || x >= Canvas::W || y < 0 || y >= Canvas::H || way < 0 || way > 3 || ink < 0 || ink >= Sketch::kInks) return;
  pen_ = {x, y, way, ink, lifted != 0};
  sketch_.read(text.substr(used));
  written_ = text;
}

void drawSketch(Canvas& c, const Sketch& s, const SketchPen& pen, int tool, float shaking, float holding, float t) {
  const bool falling = shaking > 0;
  const int aside = falling ? roundHalfUp(std::sin(shaking * 50) * 3) : 0, down = falling ? roundHalfUp((1 - shaking) * 6) : 0;
  bool any = false;
  for (int y = 0; y < Canvas::H; y++)
    for (int x = 0; x < Canvas::W; x++) {
      const int ink = s.at(x, y);
      if (!ink) continue;
      any = true;
      if (!falling || scatter((x * 3 + y * 71) % 200) <= shaking) c.px(x + aside, y + down, kSketchInks[ink - 1]);
    }
  if (falling) return;
  if (!any && tool < 0) c.text(kSmall, "TURN TO DRAW", 64, 2, kFaint, Align::Center);
  if (wrap(t, .5f) < .3f) c.px(pen.x, pen.y, pen.lifted ? kGrey : kSketchInks[pen.ink]);
  for (const int q : {-3, -2, 2, 3}) c.blend(pen.x + kWays[pen.way][0] * q, pen.y + kWays[pen.way][1] * q, 0x7f8cb0, .6f);

  if (tool < 0) {
    if (holding > 0) c.rect(0, 30, roundHalfUp(128 * std::min(1.f, holding)), 2, kAmber);
    return;
  }
  c.rect(0, 21, 128, 11, kBlack);
  c.rect(0, 21, 128, 1, kFaint);
  for (int i = 0; i < Sketch::kInks; i++) {
    if (i == tool) c.rect(2 + i * 9, 24, 7, 7, kWhite), c.rect(3 + i * 9, 25, 5, 5, kBlack);
    c.rect(3 + i * 9, 25, 5, 5, kSketchInks[i]);
  }
  if (tool == kLiftPen) c.rect(58, 23, 32, 9, kAmber);
  if (tool == kErase) c.rect(94, 23, 32, 9, kAmber);
  c.text(kSmall, pen.lifted ? "DRAW" : "LIFT", 64, 24, tool == kLiftPen ? kBlack : kGrey);
  c.text(kSmall, "ERASE", 98, 24, tool == kErase ? kBlack : kGrey);
}
