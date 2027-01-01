#include "sound.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kLowest = 60, kHighest = 7000;  // Hz
constexpr float kRange = 42;     // decibels from nothing to the top of the picture
constexpr float kQuietest = 40;  // a loudest note below this is only the room
constexpr float kPi = 3.14159265f;

// In place, for a power of two. Cosines come first in `turn`, one for each step.
template <size_t N>
void fourier(std::array<float, N>& re, std::array<float, N>& im) {
  static const auto turn = [] {
    std::array<std::array<float, N / 2>, 2> a{};
    for (size_t i = 0; i < N / 2; i++) a[0][i] = std::cos(2 * kPi * i / N), a[1][i] = -std::sin(2 * kPi * i / N);
    return a;
  }();
  for (size_t i = 1, j = 0; i < N; i++) {
    size_t bit = N >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) std::swap(re[i], re[j]), std::swap(im[i], im[j]);
  }
  for (size_t half = 1; half < N; half *= 2)
    for (size_t start = 0; start < N; start += half * 2)
      for (size_t k = 0; k < half; k++) {
        const float c = turn[0][k * (N / 2 / half)], s = turn[1][k * (N / 2 / half)];
        const size_t a = start + k, b = a + half;
        const float x = re[b] * c - im[b] * s, y = re[b] * s + im[b] * c;
        re[b] = re[a] - x, im[b] = im[a] - y;
        re[a] += x, im[a] += y;
      }
}
}  // namespace

float Sound::at(float k) const {
  const float x = std::clamp(k, 0.f, 1.f) * (kBands - 1);
  const int i = std::min(static_cast<int>(x), kBands - 2);
  return level[i] + (level[i + 1] - level[i]) * (x - static_cast<float>(i));
}

void Ear::hear(const int16_t* samples, size_t count) {
  for (size_t i = 0; i < count; i++) {
    window_[filled_++] = samples[i];
    if (filled_ == kSize) listen(), filled_ = 0;
  }
}

void Ear::listen() {
  static std::array<float, kSize> re, im;  // too big for the stack of a small chip
  float middle = 0;
  for (const float v : window_) middle += v / kSize;
  for (int i = 0; i < kSize; i++) re[i] = (window_[i] - middle) * (.5f - .5f * std::cos(2 * kPi * i / kSize)), im[i] = 0;
  fourier(re, im);
  std::array<float, kSize / 2> size;
  for (int i = 0; i < kSize / 2; i++) size[i] = std::sqrt(re[i] * re[i] + im[i] * im[i]) * 4 / kSize;  // the height of a pure tone

  const float perBin = static_cast<float>(kRate) / kSize, step = std::pow(kHighest / kLowest, 1.f / Sound::kBands);
  float from = kLowest, top = 0, low = 0;
  for (int b = 0; b < Sound::kBands; b++, from *= step) {
    // Low notes are closer together than what the sum can tell apart, so those share.
    const float first = from / perBin, last = from * step / perBin;
    float most = 0;
    for (int i = static_cast<int>(first); i <= static_cast<int>(last) + 1 && i < kSize / 2; i++) {
      const float near = std::clamp(1 - std::max(first - i, i - last), 0.f, 1.f);
      most = std::max(most, size[i] * near);
    }
    // High notes carry less, and look as strong to an ear.
    target_[b] = 20 * std::log10(most + 1e-3f) + 12.f * b / Sound::kBands;
    top = std::max(top, target_[b]);
    if (b < 6) low = std::max(low, target_[b]);
  }
  constexpr float kWindow = static_cast<float>(kSize) / kRate;
  // Turns itself up for quiet music and down for loud.
  loudest_ = std::max({top, loudest_ - 2.5f * kWindow, kQuietest});
  for (float& v : target_) v = std::clamp((v - loudest_ + kRange) / kRange, 0.f, 1.f);
  const float thump = std::max(low, loudest_ - kRange);
  if (thump > thump_ + 4 && thump > usualThump_ + 3 && thump > loudest_ - 24 && top > kQuietest) sound_.beat = 1;
  thump_ = thump;
  usualThump_ += (thump - usualThump_) * .06f;
}

void Ear::step(double dt) {
  const float t = static_cast<float>(dt);
  for (int b = 0; b < Sound::kBands; b++) {
    const float gap = target_[b] - sound_.level[b];
    sound_.level[b] += gap * std::min(1.f, t * (gap > 0 ? 30 : 9));
  }
  sound_.beat = std::max(0.f, sound_.beat * std::exp(-t * 9));
}
