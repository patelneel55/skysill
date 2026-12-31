// Writes a 128 x 32 RGB buffer as a PNG with each pixel drawn as a round LED.
#pragma once
#include <cstdint>
#include <string>

bool writePng(const std::string& path, const uint8_t* rgb, int scale);
