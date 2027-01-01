// A 128 x 32 RGB buffer and the few drawing operations the screens need.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <type_traits>

struct Rgb {
  uint8_t r = 0, g = 0, b = 0;
  constexpr Rgb() = default;
  constexpr Rgb(uint32_t hex) : r(hex >> 16 & 255), g(hex >> 8 & 255), b(hex & 255) {}
};

struct Font {
  int width, height;
  const uint16_t* rows;  // printable ASCII
};
extern const Font kSmall;   // 5x7
extern const Font kMedium;  // 6x13
extern const Font kLarge;   // 10x20

enum class Align { Left, Right, Center };

// Rounds halves up, like the simulator's JavaScript. std::round differs below
// zero. Works in the type it is given: the ESP32-S3 is slow with double.
template <class T>
int roundHalfUp(T v) {
  if constexpr (std::is_integral_v<T>) return static_cast<int>(v);
  else return static_cast<int>(std::floor(v + T(.5)));
}

class Canvas {
 public:
  static constexpr int W = 128, H = 32;

  void clear() { pixels_.fill(0); }
  template <class X, class Y>
  void px(X x, Y y, Rgb c) { set(roundHalfUp(x), roundHalfUp(y), c); }
  void rect(int x, int y, int w, int h, Rgb);
  void blend(int x, int y, Rgb, float alpha);
  // `y` is the top of the font cell. Right-aligned text ends just before `x`.
  void text(const Font&, const std::string&, int x, int y, Rgb, Align = Align::Left);
  static int textWidth(const Font& f, const std::string& s) { return f.width * static_cast<int>(s.size()); }

  const uint8_t* data() const { return pixels_.data(); }
  static constexpr size_t kBytes = W * H * 3;

 private:
  void set(int x, int y, Rgb c) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    uint8_t* p = &pixels_[(y * W + x) * 3];
    p[0] = c.r, p[1] = c.g, p[2] = c.b;
  }
  std::array<uint8_t, W * H * 3> pixels_{};
};
