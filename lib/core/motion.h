// Turns what the motion sensor feels into a knock on the desk or a shake of the case.
#pragma once
#include <cmath>

class Motion {
 public:
  static constexpr float kKnock = .08f;       // g, apart from the steady pull of the earth
  static constexpr float kShake = .5f;
  static constexpr float kCalmSeconds = .3f;  // a knock comes out of nowhere
  static constexpr float kKnockSeconds = .2f; // and is over at once. Anything longer is somebody moving it
  static constexpr float kShakeSeconds = .35f;

  enum class Felt { Nothing, Knock, Shake };

  // One measurement, in g, `dt` seconds after the one before.
  Felt feel(float x, float y, float z, float dt) {
    if (!started_) gx_ = x, gy_ = y, gz_ = z, started_ = true;
    const float dx = x - gx_, dy = y - gy_, dz = z - gz_, force = std::sqrt(dx * dx + dy * dy + dz * dz), follow = dt / (kFollowSeconds + dt);
    gx_ += dx * follow, gy_ += dy * follow, gz_ += dz * follow;

    // Shaking passes through nothing twice per swing, so add up the strong moments.
    shaken_ = force > kShake ? shaken_ + dt : std::fmax(0.f, shaken_ - dt * .4f);
    Felt felt = Felt::Nothing;
    if (!shaking_ && shaken_ > kShakeSeconds) shaking_ = true, felt = Felt::Shake;

    if (force > kKnock) {
      if (calm_ >= kCalmSeconds) bump_ = 0, bumped_ = true;
      calm_ = 0;
    } else {
      calm_ += dt;
      if (bumped_ && calm_ > kSettleSeconds) {
        bumped_ = false;
        if (bump_ - calm_ < kKnockSeconds) felt = Felt::Knock;
      }
      if (calm_ > kCalmSeconds) shaking_ = false, shaken_ = 0;
    }
    bump_ += dt;
    return felt;
  }

 private:
  static constexpr float kFollowSeconds = .5f, kSettleSeconds = .06f;
  float gx_ = 0, gy_ = 0, gz_ = 0;  // which way is down
  float calm_ = 0, bump_ = 0, shaken_ = 0;
  bool started_ = false, bumped_ = false, shaking_ = false;
};
