// Dances to whatever is playing, through the microphones. They are only on while
// this is, and nothing is recorded. Without them it plays a made-up song.
#pragma once
#include <array>

#include "mode.h"

enum class MusicLook { Bars, Skyline, Wave, Pulse, Runway };
constexpr int kMusicLooks = 5, kMusicTints = 4;
using Peaks = std::array<float, Sound::kBands>;

void drawMusic(Canvas&, MusicLook, int tint, const Sound&, const Peaks&, float t);
Sound madeUpSong(float t);

class MusicMode : public Mode {
 public:
  void open(int, const ModeContext&) override { t_.restart(), quiet_ = 0, label_ = 0; }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override { tint_ = (tint_ + 1) % kMusicTints; }
  void step(double dt, const ModeContext&) override;
  void draw(Canvas&, const ModeContext&) const override;
  bool wantsSound() const override { return true; }
  std::string saved() const override { return look_ || tint_ ? std::to_string(look_ * 10 + tint_) : ""; }
  void restore(const std::string&) override;

 private:
  int look_ = 0, tint_ = 0;
  Sound now_;
  Peaks peaks_{};
  double label_ = 0, quiet_ = 0;  // seconds
  Ticker t_;
};
