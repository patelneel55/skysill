#include "art.h"

#include <array>
#include <cstdio>

#include "dates.h"

namespace art {
namespace {
float scatterNow(int n) {
  const double v = std::sin(n * 127.1) * 43758.5453;  // needs the precision of double
  return static_cast<float>(v - std::floor(v));
}
}  // namespace

float scatter(int n) {
  constexpr int kKept = 200;  // scenes ask for the same few every frame
  static const std::array<float, kKept> kept = [] {
    std::array<float, kKept> a{};
    for (int i = 0; i < kKept; i++) a[i] = scatterNow(i);
    return a;
  }();
  return n >= 0 && n < kKept ? kept[n] : scatterNow(n);
}

Color::operator Rgb() const {
  const auto part = [](float v) { return static_cast<uint32_t>(std::clamp(static_cast<int>(v + .5f), 0, 255)); };
  return Rgb(part(r) << 16 | part(g) << 8 | part(b));
}

void bar(Canvas& c, float x, float y, float w, float h, Rgb color, float alpha) {
  const int left = roundHalfUp(x), top = roundHalfUp(y), wide = roundHalfUp(w), high = roundHalfUp(h);
  if (alpha >= 1) return c.rect(left, top, wide, high, color);
  for (int j = 0; j < high; j++) for (int i = 0; i < wide; i++) c.blend(left + i, top + j, color, alpha);
}

void line(Canvas& c, float x0, float y0, float x1, float y1, Rgb color) {
  const int n = std::max(1, static_cast<int>(std::ceil(std::max(std::abs(x1 - x0), std::abs(y1 - y0)))));
  for (int i = 0; i <= n; i++) c.px(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, color);
}

void disc(Canvas& c, int x, int y, float r, Rgb color, float alpha) {
  const int reach = static_cast<int>(std::ceil(r));
  const float limit = r * r + r * .8f;
  for (int b = -reach; b <= reach; b++)
    for (int a = -reach; a <= reach; a++) {
      if (static_cast<float>(a * a + b * b) > limit) continue;
      if (alpha >= 1) c.px(x + a, y + b, color);
      else c.blend(x + a, y + b, color, alpha);
    }
}

void bigPlane(Canvas& c, int x, int y, Rgb color) {
  static const char* const rows[] = {"...##......", "....##.....", "#....##....", "##...###...", "###########",
                                     "##...###...", "#....##....", "....##.....", "...##......"};
  picture(c, rows, x - 5, y - 4, color);
}

void smallPlane(Canvas& c, int x, int y, Rgb color, Heading to) {
  static const char* const rows[] = {"..##...", "#..##..", "#######", "#..##..", "..##..."};
  for (int j = 0; j < 5; j++)
    for (int i = 0; i < 7; i++) {
      if (rows[j][i] != '#') continue;
      const int ahead = i - 3, side = j - 2;
      switch (to) {
        case Heading::Right: c.px(x + ahead, y + side, color); break;
        case Heading::Left: c.px(x - ahead, y + side, color); break;
        case Heading::Up: c.px(x + side, y - ahead, color); break;
        case Heading::Down: c.px(x + side, y + ahead, color); break;
      }
    }
}

void outlined(Canvas& c, const Font& f, const std::string& s, int x, int y, Rgb color, Align align) {
  static const int around[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  for (const auto& a : around) c.text(f, s, x + a[0], y + a[1], kBlack, align);
  c.text(f, s, x, y, color, align);
}

int choice(Canvas& c, const std::string& s, int x, int y, bool chosen, Rgb color) {
  const int w = Canvas::textWidth(kSmall, s);
  if (chosen) c.rect(x - 1, y - 1, w + 2, 9, color);
  c.text(kSmall, s, x, y, chosen ? kBlack : kGrey);
  return x + w + 6;
}

void dots(Canvas& c, int x, int y, int count, int at) {
  for (int i = 0; i < count; i++) c.rect(x + i * 4, y, 2, 2, i == at ? kAmber : kFaint);
}

// Even-odd, sampled at the middle of each pixel.
void polygon(Canvas& c, std::initializer_list<Point> shape, Rgb color, float scale, int ox, int oy) {
  constexpr size_t kMost = 16;
  std::array<Point, kMost> p;
  std::array<float, kMost> hits;
  const size_t n = std::min(shape.size(), kMost);
  float top = 1e9f, bottom = -1e9f;
  for (size_t i = 0; i < n; i++) {
    p[i] = {shape.begin()[i].x * scale, shape.begin()[i].y * scale};
    top = std::min(top, p[i].y), bottom = std::max(bottom, p[i].y);
  }
  for (int y = static_cast<int>(std::floor(top)); y <= bottom; y++) {
    const float mid = y + .5f;
    size_t count = 0;
    for (size_t i = 0; i < n; i++) {
      const Point &a = p[i], &b = p[(i + 1) % n];
      if ((a.y <= mid) != (b.y <= mid)) hits[count++] = a.x + (mid - a.y) * (b.x - a.x) / (b.y - a.y);
    }
    std::sort(hits.begin(), hits.begin() + count);
    for (size_t i = 0; i + 1 < count; i += 2) {
      const int left = roundHalfUp(hits[i]);
      c.rect(ox + left, oy + y, std::max(1, roundHalfUp(hits[i + 1]) - left), 1, color);
    }
  }
}

Sky skyAt(float minute) {
  struct Moment { float minute; Color top, horizon; };
  static const Moment day[] = {
      {0, {2, 3, 14}, {8, 12, 34}},           {290, {4, 6, 24}, {24, 22, 56}},        {345, {24, 22, 78}, {190, 78, 64}},
      {385, {52, 86, 168}, {255, 172, 84}},   {450, {36, 104, 214}, {150, 198, 240}}, {1020, {32, 96, 206}, {150, 196, 236}},
      {1090, {60, 66, 150}, {255, 150, 66}},  {1135, {28, 20, 76}, {186, 60, 78}},    {1190, {5, 7, 26}, {26, 22, 58}},
      {1440, {2, 3, 14}, {8, 12, 34}}};
  minute = wrap(minute, 1440);
  int i = 0;
  while (minute >= day[i + 1].minute && i < 8) i++;
  const Moment &a = day[i], &b = day[i + 1];
  const float k = (minute - a.minute) / (b.minute - a.minute);
  return {mix(a.top, b.top, k), mix(a.horizon, b.horizon, k)};
}

void paintSky(Canvas& c, const Sky& s, int height) {
  for (int y = 0; y < height; y++) c.rect(0, y, Canvas::W, 1, mix(s.top, s.horizon, std::pow(static_cast<float>(y) / (height - 1), 1.3f)));
}

void stars(Canvas& c, float t, float brightness, int height, int count) {
  if (brightness <= 0) return;
  for (int i = 0; i < count; i++) {
    const float glow = .35f + .65f * std::abs(std::sin(t * .6f * (.4f + scatter(i + 7)) + i));
    c.blend(roundHalfUp(scatter(i) * 128), roundHalfUp(scatter(i + 99) * height), i % 7 ? 0xcfdcff : 0xffd9a0, std::min(1.f, brightness * glow));
  }
}
}  // namespace art

std::string clockText(int minute) {
  minute = art::wrapInt(minute, 1440);
  char buf[24];
  std::snprintf(buf, sizeof buf, "%d:%02d%c", (minute / 60 + 11) % 12 + 1, minute % 60, minute < 720 ? 'A' : 'P');
  return buf;
}

std::string dateText(int64_t day) {
  static const char* const months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  int y = 0, m = 1, d = 1;
  std::sscanf(writeTime(day * 86400).c_str(), "%d-%d-%d", &y, &m, &d);
  return std::string(months[m - 1]) + " " + std::to_string(d);
}

const char* weekdayText(int64_t day) {
  static const char* const days[] = {"THU", "FRI", "SAT", "SUN", "MON", "TUE", "WED"};  // 1 January 1970 was a Thursday
  return days[(day % 7 + 7) % 7];
}
