#include "play/pet.h"

#include <algorithm>
#include <cstdio>

#include "art.h"

using namespace art;

namespace {
constexpr float kLowest = .04f, kLow = .2f, kDirty = .35f;
constexpr float kHoursToLow[kCares] = {30, 60, 30, 40};  // from full
constexpr float kHelps = .55f, kFlightUses = .12f;
constexpr double kDoingSeconds = 2.4, kNapSeconds = 120, kHopSeconds = .9, kGrewSeconds = 2.6;
constexpr int kGrowthADay = 3;
constexpr const char* kCareNames[] = {"FUEL", "WASH", "FLY", "NAP"};
constexpr Rgb kInk = 0x10131f, kShade = 0x5b657b;

int stageAt(int growth) {
  int s = 0;
  while (s + 1 < kPetStageCount && growth >= kPetStages[s + 1].growth) s++;
  return s;
}
}  // namespace

float PetMode::level(int care, Utc now) const {
  float v = level_[care];
  if (at_ && now > at_) v -= static_cast<float>(now - at_) * (1 - kLow) / (kHoursToLow[care] * 3600);
  if (care == static_cast<int>(Care::Nap) && napFor_ >= 0) v += static_cast<float>(napFor_ / kNapSeconds);
  if (care == doing_) v += kHelps * static_cast<float>(doingFor_ / kDoingSeconds);
  return std::clamp(v, kLowest, 1.f);
}

void PetMode::settle(Utc now) {
  std::array<float, kCares> v;
  for (int i = 0; i < kCares; i++) v[i] = level(i, now);
  level_ = v;
  at_ = clockIsSet(now) ? now : 0;
}

// Only for what it needed, or an afternoon of clicking would raise a jumbo.
void PetMode::grow(const ModeContext& in, bool needed) {
  if (!needed || !clockIsSet(in.now)) return;
  if (in.day() != day_) day_ = in.day(), grownToday_ = 0;
  if (grownToday_ >= kGrowthADay || growth_ >= kPetStages[kPetStageCount - 1].growth) return;
  const int before = stageAt(growth_);
  growth_++, grownToday_++;
  if (stageAt(growth_) != before) grew_ = kGrewSeconds;
}

void PetMode::wake(const ModeContext& in) {
  settle(in.now);
  napFor_ = -1;
}

void PetMode::turn(int by, const ModeContext&) { choice_ = wrapInt(choice_ + by, kCares); }

void PetMode::click(const ModeContext& in) {
  if (doing_ >= 0) return;
  const bool wasAsleep = napFor_ >= 0;
  if (wasAsleep) wake(in);
  if (choice_ == static_cast<int>(Care::Nap)) {
    if (!wasAsleep) settle(in.now), napFor_ = 0;
    return;
  }
  settle(in.now);
  doing_ = choice_, doingFor_ = 0;
}

void PetMode::knock(const ModeContext& in) {
  if (napFor_ >= 0) wake(in);
  hop_ = kHopSeconds;
}

void PetMode::step(double dt, const ModeContext&) {
  t_.step(dt);
  hop_ = std::max(0.0, hop_ - dt), grew_ = std::max(0.0, grew_ - dt);
}

// Goes on when something else is on screen.
void PetMode::background(double dt, const ModeContext& in) {
  if (!at_ && clockIsSet(in.now)) at_ = in.now;
  if (at_ > in.now + 86400 && clockIsSet(in.now)) at_ = in.now;  // the clock was wrong before
  if (napFor_ >= 0 && level(static_cast<int>(Care::Nap), in.now) >= 1) {
    const bool needed = napFor_ > kNapSeconds / 4;
    wake(in);
    grow(in, needed);
  } else if (napFor_ >= 0) {
    napFor_ += dt;
  }
  if (doing_ < 0 || (doingFor_ += dt) < kDoingSeconds) return;
  doingFor_ = kDoingSeconds;
  const int did = doing_;
  const bool needed = level(did, in.now) - kHelps < .75f;
  settle(in.now);
  doing_ = -1, doingFor_ = 0;
  if (did == static_cast<int>(Care::Fly)) level_[0] = std::max(kLowest, level_[0] - kFlightUses);
  grow(in, needed);
}

PetView PetMode::view(Utc now) const {
  PetView v;
  for (int i = 0; i < kCares; i++) v.level[i] = level(i, now);
  v.stage = stageAt(growth_), v.choice = choice_;
  v.doing = doing_, v.doingFor = static_cast<float>(doingFor_);
  v.hop = static_cast<float>(hop_), v.grew = static_cast<float>(grew_);
  v.napping = napFor_ >= 0;
  return v;
}

std::string PetMode::saved() const {
  if (!at_) return "";
  char text[120];
  std::snprintf(text, sizeof text, "%d %d %d %d %lld %d %d %lld", static_cast<int>(level_[0] * 1000 + .5f), static_cast<int>(level_[1] * 1000 + .5f),
                static_cast<int>(level_[2] * 1000 + .5f), static_cast<int>(level_[3] * 1000 + .5f), static_cast<long long>(at_), growth_, grownToday_,
                static_cast<long long>(day_));
  return text;
}

void PetMode::restore(const std::string& text) {
  int v[kCares], growth, today;
  long long at, day;
  if (std::sscanf(text.c_str(), "%d %d %d %d %lld %d %d %lld", &v[0], &v[1], &v[2], &v[3], &at, &growth, &today, &day) != 8) return;
  for (int i = 0; i < kCares; i++) level_[i] = std::clamp(static_cast<float>(v[i]) / 1000, kLowest, 1.f);
  at_ = std::max(0LL, at), day_ = day;
  growth_ = std::clamp(growth, 0, kPetStages[kPetStageCount - 1].growth), grownToday_ = std::clamp(today, 0, kGrowthADay);
}

void drawPet(Canvas& c, float atX, float atY, int stage, const PetMood& m, float t) {
  static constexpr Rgb bodies[] = {0xf2f4ff, 0xffb020, 0x6db7ff, 0xff7aa8};
  static constexpr int length[] = {0, 7, 9, 12}, height[] = {0, 4, 4, 5}, wing[] = {0, 5, 6, 8}, eyes[][2] = {{3, -2}, {3, -1}, {5, -1}, {7, -1}};
  const Rgb body = bodies[stage], dark = mix(body, Color(20, 24, 44), .42f);
  const int x = roundHalfUp(atX), y = roundHalfUp(atY), L = length[stage], H = height[stage];
  if (!stage) {
    polygon(c, {{-10, -1}, {10, -4}, {-3, 5}}, body, 1, x, y);
    polygon(c, {{-10, -1}, {3, 0}, {-3, 6}}, dark, 1, x, y);
    c.px(x + 9, y - 3, body);
  } else {
    for (int j = -H; j <= H; j++) {
      const float k = j / (H + .6f), w = L * std::sqrt(1 - k * k);
      bar(c, x - w, y + j, w * 2 + 1, 1, body);
    }
    const float l = static_cast<float>(L), h = static_cast<float>(H);
    polygon(c, {{-l - 2, -h - 4}, {-l + 2, -h - 4}, {-l + 6, 0}, {-l, 0}}, stage == 3 ? Rgb(0xffd479) : dark, 1, x, y);
    c.rect(x - 3, y + 2, wing[stage], 2, dark);
    if (stage == 1) {
      const bool full = static_cast<int>(t * 14) % 2;
      c.rect(x + L + 1, y - (full ? 4 : 1), 1, full ? 9 : 3, m.still ? 0x6b7690 : 0xdfe6ff);
    } else {
      c.rect(x - 2, y + 4, 5, 2, kShade);
      c.px(x + 3, y + 4, 0xaeb6c8);
    }
    if (stage == 3) {
      for (int i = -6; i < 3; i += 2) c.px(x + i, y - 1, 0x8a3a5c);
      c.rect(x + 3, y - H - 1, 6, 1, body);
    }
    c.px(x - 3, y + H + 1, kShade), c.px(x + 4, y + H + 1, kShade);
  }

  const int ex = x + eyes[stage][0], ey = y + eyes[stage][1];
  if (m.asleep) for (const int i : {-1, 0, 2, 3}) c.px(ex + i, ey, kInk);
  else if (wrap(t, 3.1f) > .14f) for (const int i : {0, 3}) c.px(ex + i, ey, kInk), c.px(ex + i, ey - 1, kInk);
  if (stage) {
    for (int i = 0; i < 4; i++) c.px(ex + i, ey + ((i == 0 || i == 3) == m.sad ? 3 : 2), kInk);
    if (!m.sad) c.px(ex - 1, ey + 1, 0xff6a7a);
  }
  static constexpr int mud[][2] = {{-5, 0}, {-2, -2}, {1, 1}, {-7, 2}, {-1, 2}};
  if (m.dirty) for (const auto& d : mud) c.px(x + d[0], y + d[1], 0x7a5a34);
}

void drawPetRoom(Canvas& c, const PetView& v, float t) {
  constexpr int kWide = 88;
  const bool night = v.napping;
  const Color top = night ? Color(4, 6, 22) : Color(28, 70, 150), low = night ? Color(16, 18, 46) : Color(120, 176, 226);
  for (int y = 0; y < Canvas::H; y++) c.rect(0, y, kWide, 1, mix(top, low, y / 31.f));
  if (night) {
    for (int i = 0; i < 16; i++) c.px(scatter(i) * 86, scatter(i + 9) * 18, 0xaebce8);
  } else {
    for (int i = 0; i < 3; i++) {
      const float x = wrap(i * 37 - t * 2.2f, 112) - 18;
      bar(c, x, 3 + i * 5, 11, 2, 0xdcebfa);
      bar(c, x + 2, 2 + i * 5, 6, 1, 0xdcebfa);
    }
  }
  c.rect(0, 26, kWide, 6, night ? 0x151a28 : 0x3a4358);
  for (int x = 2; x < kWide; x += 9) c.rect(x, 29, 4, 1, night ? 0x3c465e : 0xe8edf6);

  constexpr float kHop = static_cast<float>(kHopSeconds);
  float x = 42, y = 19 - roundHalfUp(std::abs(std::sin(t * 2.4f)) * 1.4f) - std::sin(std::clamp(v.hop, 0.f, kHop) / kHop * kPi) * 8;
  if (night) y = 19;
  if (v.doing == static_cast<int>(Care::Fly)) {  // out to the right, and back in from the left
    const float k = v.doingFor / static_cast<float>(kDoingSeconds);
    x = k < .55f ? 42 + k * 110 : -20 + (k - .55f) * 138;
    y = 19 - std::sin(std::min(1.f, k < .55f ? k / .55f : (1 - k) / .45f) * kPi / 2) * 12;
  }
  if (v.grew > 0) {
    const float r = (static_cast<float>(kGrewSeconds) - v.grew) * 30;
    for (int i = 0; i < 26; i++) {
      const float q = i / 26.f * kTurn;
      c.px(42 + std::cos(q) * r, 17 + std::sin(q) * r * .5f, i % 2 ? kAmber : kWhite);
    }
  }
  const bool low3 = std::min({v.level[0], v.level[1], v.level[2]}) < kLow;
  drawPet(c, x, y, v.stage, {night, night, low3 && v.doing < 0, v.level[1] < kDirty && v.doing != static_cast<int>(Care::Wash)}, t);

  if (v.doing == static_cast<int>(Care::Fuel)) {
    c.rect(6, 22, 13, 5, 0xe0344a);
    c.rect(19, 24, 4, 3, kAmber);
    c.px(9, 27, kInk), c.px(19, 27, kInk);
    for (int i = 0; i < 4; i++) {
      const float k = fraction(v.doingFor * 1.3f + i / 4.f);
      c.px(22 + k * 10, 22 - std::sin(k * kPi) * 6, kAmber);
    }
  } else if (v.doing == static_cast<int>(Care::Wash)) {
    for (int i = 0; i < 16; i++) c.px(30 + scatter(i + 5) * 26, 24 - fraction(v.doingFor * .8f + scatter(i)) * 16, i % 3 ? 0xdff2ff : 0x8fd0ff);
  } else if (v.doing == static_cast<int>(Care::Fly)) {
    for (int i = 0; i < 3; i++) bar(c, x - 14 - i * 6 - scatter(i) * 3, y + i * 2 - 2, 4, 1, 0xeaf4ff);
  }
  if (night) {
    for (int i = 0; i < 3; i++) {
      const float k = fraction(t * .4f + i / 3.f);
      c.text(kSmall, "Z", 56 + roundHalfUp(k * 12), roundHalfUp(12 - k * 12), mix(Color(16, 18, 46), Color(0xaebce8), 1 - k));
    }
  }
  if (v.hop > 0) c.rect(1, 1, 20, 9, kBlack), c.text(kSmall, "HI!", 4, 2, kWhite);
  if (v.grew > 0) c.rect(0, 0, kWide, 9, kBlack), c.text(kSmall, std::string(kPetStages[v.stage].name) + "!", 44, 1, kAmber, Align::Center);

  c.rect(kWide, 0, 40, 32, kBlack);
  for (int i = 0; i < kCares; i++) {
    const int row = i * 8;
    if (i == v.choice) c.rect(89, row, 22, 8, kAmber);
    c.text(kSmall, kCareNames[i], 90, row + 1, i == v.choice ? kBlack : kGrey);
    c.rect(113, row + 3, 14, 2, kFaint);
    bar(c, 113, row + 3, std::max(1.f, 14 * v.level[i]), 2, v.level[i] < kLow ? kRed : v.level[i] < .45f ? kAmber : kGreen);
  }
}
