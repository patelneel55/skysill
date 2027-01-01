// What the microphone hears, boiled down to what a picture needs. The samples
// themselves go no further than hear(), and nothing is kept.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

struct Sound {
  static constexpr int kBands = 32;
  float level[kBands] = {};  // from low notes to high, 0 to 1
  float beat = 0;            // jumps to 1 with each thump
  float at(float k) const;   // the level at k from 0, the lowest, to 1
};

class Ear {
 public:
  static constexpr int kRate = 16000;  // samples a second
  void hear(const int16_t* samples, size_t count);
  void step(double dt);  // once a frame
  const Sound& sound() const { return sound_; }

 private:
  static constexpr int kSize = 512;  // 32 ms
  void listen();  // to a full window

  std::array<float, kSize> window_{};
  int filled_ = 0;
  std::array<float, Sound::kBands> target_{};
  float loudest_ = 0, thump_ = 0, usualThump_ = 0;  // in decibels
  Sound sound_;
};
