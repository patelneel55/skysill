// The two wires that the board's small chips share (I2C).
#pragma once
#include <Wire.h>

#include <cstdint>

#include "board.h"

namespace chip_bus {
inline bool begin() {
  static const bool ok = Wire.begin(board::SDA_CHIPS, board::SCL_CHIPS, 400000);
  return ok;
}

inline bool write(uint8_t chip, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(chip);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

inline bool read(uint8_t chip, uint8_t reg, uint8_t* out, size_t size) {
  Wire.beginTransmission(chip);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(chip, size) != size) return false;
  return Wire.readBytes(out, size) == size;
}
}  // namespace chip_bus
