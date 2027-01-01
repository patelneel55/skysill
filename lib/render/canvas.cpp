#include "canvas.h"

#include "fonts.gen.h"

const Font kSmall = {5, 7, fontdata::k5x7};
const Font kMedium = {6, 13, fontdata::k6x13};
const Font kLarge = {10, 20, fontdata::k10x20};

void Canvas::rect(int x, int y, int w, int h, Rgb c) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) set(i, j, c);
}

void Canvas::blend(int x, int y, Rgb c, double alpha) {
  if (x < 0 || y < 0 || x >= W || y >= H) return;
  uint8_t* p = &pixels_[(y * W + x) * 3];
  const uint8_t top[3] = {c.r, c.g, c.b};
  for (int i = 0; i < 3; i++) p[i] = static_cast<uint8_t>(top[i] * alpha + p[i] * (1 - alpha) + 0.5);
}

void Canvas::text(const Font& f, const std::string& s, int x, int y, Rgb c, Align align) {
  if (align == Align::Right) x -= textWidth(f, s);
  if (align == Align::Center) x -= roundHalfUp(textWidth(f, s) / 2.0);
  for (const char raw : s) {
    const unsigned char ch = raw;
    const uint16_t* rows = f.rows + (ch >= 32 && ch < 127 ? ch - 32 : 0) * f.height;
    for (int j = 0; j < f.height; j++)
      for (int i = 0; i < f.width; i++)
        if (rows[j] >> (f.width - 1 - i) & 1) set(x + i, y + j, c);
    x += f.width;
  }
}
