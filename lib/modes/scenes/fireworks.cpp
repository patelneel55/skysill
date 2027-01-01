#include "scenes/fireworks.h"

#include "art.h"

using namespace art;

namespace {
constexpr float kGlowSeconds = 2.1f;
constexpr size_t kMostShells = 12;
const struct { const char* name; Rgb color; } kColors[kShellColors] = {
    {"MIXED", 0xffffff}, {"GOLD", 0xffc84a}, {"RED", 0xff4538}, {"GREEN", 0x3ee07f}, {"BLUE", 0x5a9dff}, {"VIOLET", 0xc46bff}, {"WHITE", 0xffffff}};

void burst(Canvas& c, const Shell& s, float t) {
  if (s.age < .1f) return disc(c, roundHalfUp(s.x), roundHalfUp(s.y), 3, kWhite);
  const bool willow = s.kind == Shell::Kind::Willow, full = s.kind == Shell::Kind::Chrysanthemum;
  const int sparks = willow ? 18 : 26, trail = willow ? 5 : 3, flicker = static_cast<int>(t * 14) % 97;
  const float out = 1 - std::exp(-s.age * 3.2f), fall = (willow ? 6 : 3) * s.age * s.age;
  const float glow = std::pow(1 - s.age / kGlowSeconds, .6f);
  const Rgb pale = mix(s.color, kWhite, .55f);
  for (int i = 0; i < sparks; i++) {
    const float a = static_cast<float>(i) / sparks * kTurn + s.turn, dx = std::cos(a), dy = std::sin(a);
    const float reach = willow ? 14 : full ? 5 + scatter(i + static_cast<int>(s.turn * 20)) * 10 : i % 2 ? 13 : 7.5f;
    const float twinkle = s.age > 1.1f && scatter(i + flicker) > .6f ? .25f : 1;
    for (int q = 0; q < trail; q++) {
      const float h = std::max(0.f, out - q * .07f);
      const Rgb color = !q && s.age < .5f ? kWhite : full && i % 2 ? pale : s.color;
      c.blend(roundHalfUp(s.x + dx * reach * h), roundHalfUp(s.y + dy * reach * h * .8f + fall * (1 - q * .12f)), color, glow * (1 - q * .22f) * twinkle);
    }
  }
}
}  // namespace

void FireworksMode::open(int, const ModeContext&) {
  shells_.clear();
  t_ = label_ = 0;
  next_ = .3;
}

void FireworksMode::launch(Random& random) {
  if (shells_.size() >= kMostShells) return;
  Shell s;
  s.x = 16 + random.unit() * 96;
  s.top = 6 + random.unit() * 7;
  s.color = kColors[color_ ? color_ : 1 + random.below(kShellColors - 1)].color;
  s.kind = static_cast<Shell::Kind>(random.below(3));
  s.turn = random.unit() * 6;
  shells_.push_back(s);
}

void FireworksMode::turn(int by, const ModeContext&) {
  color_ = wrapInt(color_ + by, kShellColors);
  label_ = 1.3;
}

void FireworksMode::click(const ModeContext& in) {
  launch(in.random);
  next_ = 4;  // leave the sky to whoever is clicking
}

void FireworksMode::step(double dt, const ModeContext& in) {
  t_ += dt;
  label_ -= dt;
  if ((next_ -= dt) <= 0) launch(in.random), next_ = 1.6 + in.random.unit() * 2;
  for (auto& s : shells_) {
    s.age += static_cast<float>(dt);
    if (s.rising && (s.y -= static_cast<float>(dt) * 30) <= s.top) s.rising = false, s.age = 0;
  }
  shells_.erase(std::remove_if(shells_.begin(), shells_.end(), [](const Shell& s) { return !s.rising && s.age >= kGlowSeconds; }), shells_.end());
}

void FireworksMode::draw(Canvas& c, const ModeContext&) const {
  drawFireworks(c, shells_, static_cast<float>(t_));
  if (label_ > 0) drawShellColor(c, color_);
}

void drawShellColor(Canvas& c, int color) { outlined(c, kSmall, kColors[color].name, 1, 1, kColors[color].color); }

void drawFireworks(Canvas& c, const std::vector<Shell>& shells, float t) {
  for (int y = 0; y < 32; y++) c.rect(0, y, 128, 1, Color(2 + y * .35f, 2 + y * .3f, 10 + y * .9f));
  for (const Shell& s : shells) {
    if (!s.rising) {
      burst(c, s, t);
      continue;
    }
    c.px(s.x, s.y, kWhite);
    c.px(s.x, s.y + 1, 0xffc84a);
    c.px(s.x, s.y + 3, 0x7a4a1a);
  }
  for (int b = 0, left = 0; left < 128; b++) {  // rooftops
    const int w = 5 + roundHalfUp(scatter(b + 31) * 9), h = 2 + roundHalfUp(scatter(b + 90) * 4);
    c.rect(left, 32 - h, w, h, 0x05060c);
    if (scatter(b) > .5f) c.px(left + 2, 31, 0x6a4a1a);
    left += w;
  }
}
