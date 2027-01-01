#include "panel.h"

#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "board.h"

bool Panel::begin() {
  HUB75_I2S_CFG config(64, 32, 2, {board::R1, board::G1, board::B1, board::R2, board::G2, board::B2, board::A, board::B, board::C, board::D, board::E, board::LAT, board::OE, board::CLK});
  config.driver = HUB75_I2S_CFG::FM6126A;  // this and the next as in Waveshare's examples for their panels
  config.clkphase = false;
  config.double_buff = true;      // never shows half a picture
  config.min_refresh_rate = 100;  // times a second, so that it does not flicker in the corner of an eye
  matrix_ = new MatrixPanel_I2S_DMA(config);
  if (!matrix_->begin()) return false;
  matrix_->setBrightness8(0);
  matrix_->clearScreen();
  matrix_->flipDMABuffer();
  matrix_->clearScreen();
  return true;
}

void Panel::show(const Canvas& picture, double brightness, double dt) {
  // Half the light looks a good deal brighter than half as bright.
  const double light = power_.step(picture, brightness * brightness, dt);
  const int level = brightness > 0 ? std::clamp(static_cast<int>(std::lround(light * 255)), 1, 255) : 0;
  const bool same = level_ >= 0 && !std::memcmp(picture.data(), shown_.data(), Canvas::kBytes);
  const auto setLevel = [&] {
    if (level != level_) matrix_->setBrightness8(static_cast<uint8_t>(level_ = level));
  };
  if (level < level_) setLevel();  // before a brighter picture, not after
  if (!same) {
    const uint8_t* p = picture.data();
    for (int y = 0; y < Canvas::H; y++)
      for (int x = 0; x < Canvas::W; x++, p += 3) matrix_->drawPixelRGB888(x, y, p[0], p[1], p[2]);
    matrix_->flipDMABuffer();
    shown_ = picture;
  }
  setLevel();
}
