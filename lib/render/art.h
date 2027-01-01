// The drawing kit: colors, shapes, pictures and skies that the flight screens and
// the modes share. Anything drawn in two places belongs here.
#pragma once
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>

#include "canvas.h"

namespace art {
constexpr Rgb kWhite = 0xffffff, kBlue = 0x6db7ff, kGreen = 0x3ee07f, kAmber = 0xffb020, kGrey = 0x8a93a8;
constexpr Rgb kBlack = 0x000000, kFaint = 0x2c3448, kDim = 0x3a4560, kRed = 0xff4d4d;
constexpr float kTurn = 6.283f, kPi = 3.14159265f;

// The same scattered numbers every time, 0 to 1.
float scatter(int n);
inline float fraction(float v) { return v - std::floor(v); }
inline float wrap(float v, float n) { return v - n * std::floor(v / n); }
inline int wrapInt(int v, int n) { return (v % n + n) % n; }

struct Color {  // for mixing. Each part is 0 to 255.
  float r = 0, g = 0, b = 0;
  constexpr Color() = default;
  constexpr Color(float red, float green, float blue) : r(red), g(green), b(blue) {}
  constexpr Color(Rgb c) : r(c.r), g(c.g), b(c.b) {}
  operator Rgb() const;
};
inline Color mix(const Color& a, const Color& b, float k) { return {a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k}; }

void bar(Canvas&, float x, float y, float w, float h, Rgb, float alpha = 1);
void line(Canvas&, float x0, float y0, float x1, float y1, Rgb);
void disc(Canvas&, int x, int y, float r, Rgb, float alpha = 1);
void bigPlane(Canvas&, int x, int y, Rgb);               // 11 x 9, centered
enum class Heading { Right, Left, Up, Down };
void smallPlane(Canvas&, int x, int y, Rgb = kWhite, Heading = Heading::Right);  // 7 x 5, centered
void outlined(Canvas&, const Font&, const std::string&, int x, int y, Rgb, Align = Align::Left);
// An answer to choose from. Returns where the next one starts.
int choice(Canvas&, const std::string&, int x, int y, bool chosen, Rgb = kAmber);
void dots(Canvas&, int x, int y, int count, int at);  // one for each page, lit for this one
inline bool blink(float t) { return wrap(t, 1.2f) < .8f; }  // for "CLICK TO START"

struct Point { float x, y; };
// Filled, and made bigger by `scale` before it is moved to x, y. Up to 16 corners.
void polygon(Canvas&, std::initializer_list<Point>, Rgb, float scale = 1, int x = 0, int y = 0);

// Rows of letters, each a color in `palette`. Anything else is left alone.
struct Ink { char letter; Rgb color; };
template <size_t N, size_t M>
void picture(Canvas& c, const char* const (&rows)[N], int x, int y, const Ink (&palette)[M]) {
  for (size_t j = 0; j < N; j++)
    for (int i = 0; rows[j][i]; i++)
      for (const Ink& ink : palette) if (ink.letter == rows[j][i]) c.px(x + i, y + static_cast<int>(j), ink.color);
}
template <size_t N>
void picture(Canvas& c, const char* const (&rows)[N], int x, int y, Rgb color) { picture(c, rows, x, y, {Ink{'#', color}}); }

struct Sky { Color top, horizon; };
Sky skyAt(float minute);  // where the sun rises at 5:50A and sets at 7P
void paintSky(Canvas&, const Sky&, int height = Canvas::H);
void stars(Canvas&, float t, float brightness, int height = 22, int count = 46);
}  // namespace art

std::string clockText(int minuteOfDay);  // "4:22P"
std::string dateText(int64_t day);       // "MAR 9", for days since 1970
const char* weekdayText(int64_t day);    // "TUE"
