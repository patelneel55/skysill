// Reads, compares and keeps the pictures the tests hold the drawings to.
#pragma once
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

#include "../desktop/png.h"
#include "canvas.h"

// A binary PPM file's pixels. Empty if it is missing or too short.
inline std::string readPicture(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  const std::string raw((std::istreambuf_iterator<char>(file)), {});
  return raw.size() > Canvas::kBytes ? raw.substr(raw.size() - Canvas::kBytes) : "";
}
inline const uint8_t* pixelsOf(const std::string& picture) { return reinterpret_cast<const uint8_t*>(picture.data()); }

inline void writePicture(const std::string& path, const Canvas& c) {
  std::ofstream(path, std::ios::binary) << "P6\n128 32\n255\n" << std::string(reinterpret_cast<const char*>(c.data()), Canvas::kBytes);
}

// Both versions, big enough to look at.
inline void writeMismatch(const std::string& path, const Canvas& ours, const std::string& wanted, const std::string& from) {
  writePng(path + ".ours.png", ours.data(), 8);
  writePng(path + "." + from + ".png", pixelsOf(wanted), 8);
}
