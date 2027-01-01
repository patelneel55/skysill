// Keeps the panels within what the power supply can give. All white at full
// brightness, they would take more than twice that.
#pragma once
#include <algorithm>

#include "canvas.h"

class PowerLimit {
 public:
  static constexpr double kAllWhiteAmps = 4.8;  // both panels: 12 W each at 5 V
  static constexpr double kLedAmps = 2.2;       // of a 3 A supply. The rest is for the controller, and to spare

  // `light` is the part of full power that is wanted, 0 to 1. Returns what is
  // safe for this picture. It drops at once and comes back slowly, so that
  // fireworks do not make the rest of the picture flicker.
  double step(const Canvas& c, double light, double dt) {
    const double safe = kLedAmps / std::max(ampsFor(c), .001);
    limit_ = std::min(safe, limit_ + dt * .5);
    return std::min(light, limit_);
  }

  // At full brightness. Light goes up faster than the number of a color, a bit
  // slower than its square, so this errs on the safe side.
  static double ampsFor(const Canvas& c) {
    uint64_t sum = 0;
    for (size_t i = 0; i < Canvas::kBytes; i++) sum += static_cast<uint32_t>(c.data()[i]) * c.data()[i];
    return static_cast<double>(sum) / (255.0 * 255 * Canvas::kBytes) * kAllWhiteAmps;
  }

 private:
  double limit_ = 1;
};
