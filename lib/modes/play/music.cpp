#include "play/music.h"

#include <algorithm>
#include <cstdlib>

#include "art.h"

using namespace art;

namespace {
constexpr float kBeats = 112 / 60.f;  // a second, in the made-up song and for the rings
constexpr const char* kLookNames[] = {"BARS", "SKYLINE", "WAVE", "PULSE", "RUNWAY"};

struct Tint {
  Color low, high;
  Color at(float k, float light = 1) const {
    const Color c = mix(low, high, std::clamp(k, 0.f, 1.f));
    return {c.r * light, c.g * light, c.b * light};
  }
};
const Tint kTints[kMusicTints] = {{{255, 60, 90}, {255, 190, 40}}, {{70, 120, 255}, {80, 255, 200}}, {{190, 80, 255}, {255, 110, 180}}, {{62, 224, 127}, {210, 255, 90}}};

void bars(Canvas& c, const Tint& tint, const Sound& s, const Peaks& peaks) {
  for (int i = 0; i < Sound::kBands; i++) {
    const int h = roundHalfUp(s.level[i] * 30);
    for (int y = 0; y < h; y++) c.rect(i * 4, 31 - y, 3, 1, tint.at(y / 26.f));
    c.rect(i * 4, 31 - roundHalfUp(peaks[i] * 30), 3, 1, kWhite);
  }
}

void skyline(Canvas& c, const Tint& tint, const Sound& s) {
  for (int y = 0; y < 32; y++) c.rect(0, y, 128, 1, Color(4 + y * .5f, 5 + y * .3f, 18 + y * .9f));
  for (int i = 0; i < 16; i++) {
    const int h = 5 + roundHalfUp(s.at(i / 15.f) * 26);
    c.rect(i * 8, 32 - h, 7, h, 0x0c1024);
    for (int y = 33 - h; y < 31; y += 2)
      for (int x = 1; x < 6; x += 2) c.px(i * 8 + x, y, scatter(i * 9 + x + y * 5) > .2f ? Rgb(tint.at((32 - y) / 28.f)) : Rgb(0x1c2444));
    if (i % 5 != 2) continue;
    c.rect(i * 8 + 3, 30 - h, 1, 2, 0x56607c);
    c.px(i * 8 + 3, 29 - h, s.beat > .5f ? kRed : Rgb(0x4a1a22));
  }
}

void wave(Canvas& c, const Tint& tint, const Sound& s, float t) {
  const float ripple = 3 * s.at(.8f);
  for (int w = 2; w >= 0; w--) {
    const float swing = 3 + 11 * s.at(.12f + w * .28f);
    for (int x = 0; x < 128; x++) {
      const float k = x / 127.f, ends = std::sin(k * kPi);
      const int y = roundHalfUp(15.5f + std::sin(k * (9 + w * 4) + t * (5 + w)) * ends * swing + std::sin(k * 31 - t * 11) * ends * ripple);
      const Rgb edge = tint.at(k);
      c.blend(x, y, tint.at(k * .7f + w * .25f), 1 - w * .3f);
      c.blend(x, y + 1, edge, .35f - w * .08f), c.blend(x, y - 1, edge, .35f - w * .08f);
    }
  }
}

void pulse(Canvas& c, const Tint& tint, const Sound& s, float t) {
  constexpr int kAround = 110;
  struct Way { float x, y, band; };
  static const std::array<Way, kAround> around = [] {
    std::array<Way, kAround> a{};
    for (int n = 0; n < kAround; n++) {
      const float z = n / static_cast<float>(kAround) * kTurn;
      a[n] = {std::cos(z), std::sin(z), std::abs(std::sin(z * 1.5f))};
    }
    return a;
  }();
  for (int i = 0; i < 5; i++) {
    const float age = fraction(t * kBeats) + i;
    const Rgb color = tint.at(i / 4.f, std::max(0.f, 1 - age / 4.6f));
    for (const Way& w : around) {
      const float r = age * 15 + s.at(w.band) * 2;
      c.px(64 + w.x * r * 1.3f, 16 + w.y * r * .8f, color);
    }
  }
  disc(c, 64, 16, 2 + roundHalfUp(s.beat * 4), tint.at(1));
}

void runway(Canvas& c, const Tint& tint, const Sound& s, float t) {
  for (int y = 0; y < 12; y++) c.rect(0, y, 128, 1, Color(6 + y * 2, 6 + y, 26 + y * 2));
  c.rect(0, 12, 128, 20, 0x090b12);
  for (int i = 0; i < 12; i++) {
    const float k = fraction(i / 12.f + t * .35f), near = std::pow(k, 2.4f), y = 12 + near * 19, level = s.at(i / 11.f);
    for (const int side : {-1, 1}) bar(c, 64 + side * (3 + near * 60) - (near > .5f ? 1 : 0), y, near > .5f ? 3 : 1, near > .6f ? 2 : 1, tint.at(level * 1.2f, .25f + .75f * level));
    if (i % 2) bar(c, 64 - near * 3, y, 1 + near * 6, 1, Color(90 + 120 * s.beat, 90 + 120 * s.beat, 120 + 120 * s.beat));
  }
  bigPlane(c, 64, roundHalfUp(6 - s.beat * 2), s.beat > .6f ? kWhite : Rgb(0xaeb9d6));
}
}  // namespace

// 112 beats a minute, with a kick, a snare, a bass line and a tune.
Sound madeUpSong(float t) {
  static constexpr float tune[] = {.3f, .5f, .7f, .5f, .8f, .7f, .5f, .3f};
  const auto bump = [](float off, float narrow) { return std::exp(-off * off * narrow); };
  const float b = t * kBeats, half = fraction(b * 2);
  const int n = static_cast<int>(b * 2);
  const float kick = std::exp(-fraction(b) * 6), snare = std::exp(-wrap(b + 1, 2) * 7), hat = std::exp(-half * 6), lift = .75f + .25f * std::sin(b / 16 * kTurn);
  Sound s;
  for (int i = 0; i < Sound::kBands; i++) {
    const float k = i / (Sound::kBands - 1.f);
    const float v = kick * std::exp(-k * 9) * 1.05f + snare * .55f * bump(k - .45f, 22) + hat * .4f * bump(k - .95f, 40) + .62f * bump(k - tune[n % 8], 70) * (1 - half * .5f) +
                    .3f * bump(k - .18f - .05f * (n % 4), 90) + .1f + .07f * std::sin(k * 40 + t * 9);
    s.level[i] = std::clamp(v * lift, 0.f, 1.f);
  }
  s.beat = std::exp(-fraction(b) * 5);
  return s;
}

void MusicMode::turn(int by, const ModeContext&) {
  look_ = wrapInt(look_ + by, kMusicLooks);
  label_ = 1.1;
}

void MusicMode::restore(const std::string& text) {
  const int v = std::max(0, std::atoi(text.c_str()));
  look_ = v / 10 % kMusicLooks, tint_ = v % 10 % kMusicTints;
}

void MusicMode::step(double dt, const ModeContext& in) {
  t_.step(dt);
  label_ -= dt;
  now_ = in.sound ? *in.sound : madeUpSong(t_);
  for (int i = 0; i < Sound::kBands; i++) peaks_[i] = std::max(now_.level[i], peaks_[i] - static_cast<float>(dt) * .7f);
  const bool silent = std::all_of(std::begin(now_.level), std::end(now_.level), [](float v) { return v < .05f; });
  quiet_ = silent ? quiet_ + dt : 0;
}

void MusicMode::draw(Canvas& c, const ModeContext&) const {
  drawMusic(c, static_cast<MusicLook>(look_), tint_, now_, peaks_, t_);
  const char* says = label_ > 0 ? kLookNames[look_] : quiet_ > 4 ? "LISTENING" : nullptr;
  if (!says) return;
  c.rect(0, 0, Canvas::textWidth(kSmall, says) + 3, 9, kBlack);
  c.text(kSmall, says, 1, 1, label_ > 0 ? kWhite : kGrey);
}

void drawMusic(Canvas& c, MusicLook look, int tint, const Sound& s, const Peaks& peaks, float t) {
  const Tint& colors = kTints[tint];
  switch (look) {
    case MusicLook::Bars: return bars(c, colors, s, peaks);
    case MusicLook::Skyline: return skyline(c, colors, s);
    case MusicLook::Wave: return wave(c, colors, s, t);
    case MusicLook::Pulse: return pulse(c, colors, s, t);
    case MusicLook::Runway: return runway(c, colors, s, t);
  }
}
