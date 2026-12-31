#include "png.h"

#include <algorithm>
#include <fstream>

namespace {
void be32(std::string& s, uint32_t v) {
  for (int shift = 24; shift >= 0; shift -= 8) s += static_cast<char>(v >> shift);
}

void chunk(std::string& out, const std::string& type, const std::string& body) {
  be32(out, body.size());
  uint32_t crc = ~0u;
  for (const unsigned char c : type + body) {
    crc ^= c;
    for (int k = 0; k < 8; k++) crc = crc >> 1 ^ (crc & 1 ? 0xedb88320u : 0);
  }
  out += type + body;
  be32(out, ~crc);
}
}  // namespace

bool writePng(const std::string& path, const uint8_t* rgb, int scale) {
  constexpr int W = 128, H = 32;
  std::string raw;
  for (int y = 0; y < H * scale; y++) {
    raw += '\0';
    for (int x = 0; x < W * scale; x++) {
      const double dx = (x % scale + .5) / scale - .5, dy = (y % scale + .5) / scale - .5;
      const bool lit = scale < 4 || dx * dx + dy * dy < .43 * .43;
      const uint8_t* p = rgb + (y / scale * W + x / scale) * 3;
      for (int i = 0; i < 3; i++) raw += static_cast<char>(lit ? p[i] : 10);
    }
  }
  // Stored, uncompressed deflate blocks: larger files, but no library needed.
  std::string z = "\x78\x01";
  uint32_t a = 1, b = 0;
  for (const unsigned char c : raw) {
    a = (a + c) % 65521;
    b = (b + a) % 65521;
  }
  for (size_t i = 0; i < raw.size(); i += 65535) {
    const size_t n = std::min<size_t>(65535, raw.size() - i);
    z += static_cast<char>(i + n == raw.size());
    for (const size_t v : {n, ~n}) {
      z += static_cast<char>(v & 255);
      z += static_cast<char>(v >> 8 & 255);
    }
    z.append(raw, i, n);
  }
  be32(z, b << 16 | a);

  std::string header, out = "\x89PNG\r\n\x1a\n";
  be32(header, W * scale);
  be32(header, H * scale);
  header += std::string("\x08\x02\x00\x00\x00", 5);
  chunk(out, "IHDR", header);
  chunk(out, "IDAT", z);
  chunk(out, "IEND", "");
  std::ofstream f(path, std::ios::binary);
  f << out;
  return f.good();
}
