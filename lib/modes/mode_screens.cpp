#include "mode_screens.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "screens.h"

namespace {
constexpr Rgb kWhite = 0xffffff, kBlue = 0x6db7ff, kGreen = 0x3ee07f, kAmber = 0xffb020, kGrey = 0x8a93a8;
constexpr Rgb kBlack = 0x000000, kFaint = 0x2c3448, kDim = 0x3a4560, kRed = 0xff4d4d;
constexpr double kTurn = 6.283, kPi = 3.14159265358979323846;

// The same scattered numbers every time, 0 to 1.
double scatter(double n) {
  const double v = std::sin(n * 127.1) * 43758.5453;
  return v - std::floor(v);
}
double wrap(double v, double n) { return std::fmod(std::fmod(v, n) + n, n); }

Rgb rgb(double r, double g, double b) {
  const auto c = [](double v) { return static_cast<uint32_t>(std::clamp(roundHalfUp(v), 0, 255)); };
  return Rgb(c(r) << 16 | c(g) << 8 | c(b));
}

void bar(Canvas& c, double x, double y, double w, double h, Rgb color, double alpha = 1) {
  const int left = roundHalfUp(x), top = roundHalfUp(y), wide = roundHalfUp(w), high = roundHalfUp(h);
  if (alpha >= 1) return c.rect(left, top, wide, high, color);
  for (int j = 0; j < high; j++) for (int i = 0; i < wide; i++) c.blend(left + i, top + j, color, alpha);
}

template <size_t N>
void sprite(Canvas& c, const char* const (&rows)[N], int x, int y, Rgb color) {
  for (size_t j = 0; j < N; j++)
    for (int i = 0; rows[j][i]; i++) if (rows[j][i] == '#') c.px(x + i, y + static_cast<int>(j), color);
}

// 11 x 9, centered
void bigPlane(Canvas& c, int x, int y, Rgb color) {
  static const char* const rows[] = {"...##......", "....##.....", "#....##....", "##...###...", "###########",
                                     "##...###...", "#....##....", "....##.....", "...##......"};
  sprite(c, rows, x - 5, y - 4, color);
}

/* ---- menu icons, in the left 36 columns ---- */

void flightsIcon(Canvas& c, double t) {
  for (int i = 0; i < 3; i++) c.px(3 + wrap(i * 11 - t * 9, 32), 4 + i * 6, 0x3a4a6e);
  bigPlane(c, 18, 10 + roundHalfUp(std::sin(t * 2) * .8), kBlue);
}

void clocksIcon(Canvas& c, double t) {
  for (int k = 0; k < 60; k++) c.px(18 + std::cos(k / 60.0 * kTurn) * 9, 10 + std::sin(k / 60.0 * kTurn) * 9, kGreen);
  for (int q = 0; q < 7; q++) c.px(18 + std::sin(t) * q, 10 - std::cos(t) * q, kWhite);
  for (int q = 0; q < 5; q++) c.px(18 + q, 10, kWhite);
}

void gamesIcon(Canvas& c, double t) {
  static const char* const pad[] = {"...###.......###...", "..#################.", ".###################", ".###.############ ##",
                                    "###...######### ####", "####.############ ##", "####################", "######........######",
                                    "#####..........#####", ".###............###."};
  sprite(c, pad, 8, 5, 0xff5a7d);
  for (int j = 3; j < 6; j++)
    for (int i = 0; pad[j][i]; i++) if (pad[j][i] == ' ') c.px(8 + i, 5 + j, std::fmod(t, 1) < .5 ? kWhite : kAmber);
}

void scenesIcon(Canvas& c, double t) {
  for (int y = -5; y <= 5; y++)
    for (int x = -5; x <= 5; x++)
      if (x * x + y * y < 28 && (x - 3) * (x - 3) + (y + 2) * (y + 2) >= 20) c.px(17 + x, 9 + y, 0xffe3a0);
  static const int stars[][2] = {{7, 4}, {27, 6}, {25, 15}, {9, 16}, {30, 12}};
  for (int i = 0; i < 5; i++) c.px(stars[i][0], stars[i][1], std::sin(t * 2 + i * 2) > -.2 ? kWhite : kDim);
}

// The height of the timer's plane, 0 to 9 rows off the runway.
double climb(double progress) { return std::min(1.0, std::min(progress, 1 - progress) * 5) * 9; }

/* ---- scenes ---- */

void nightSky(Canvas& c, double t) {
  for (int y = 0; y < 32; y++) c.rect(0, y, 128, 1, rgb(2 + y * .5, 3 + y * .7, 14 + y * 1.3));
  for (int i = 0; i < 60; i++) {
    const double glow = .35 + .65 * std::abs(std::sin(t * .6 * (.4 + scatter(i + 7)) + i));
    c.blend(roundHalfUp(scatter(i) * 128), roundHalfUp(scatter(i + 99) * 25), i % 7 ? 0xcfdcff : 0xffd9a0, glow);
  }
  const double x = std::fmod(t * 7, 150) - 10, y = 12 - x * .05;
  c.px(x, y, kWhite);
  if (std::fmod(t, 1) < .15) c.px(x - 2, y, 0xff3030);
  if (std::fmod(t, 1.3) < .1) c.px(x + 1, y, kGreen);
  for (int i = 0; i < 128; i++) c.rect(i, 29 - roundHalfUp(std::sin(i * .07) * 1.5 + std::sin(i * .19)), 1, 6, 0x03060c);
}

void sunsetClouds(Canvas& c, double t) {
  for (int y = 0; y < 32; y++) c.rect(0, y, 128, 1, rgb(60 + 195 * y / 31.0, 30 + 95 * y / 31.0, 110 - 50 * y / 31.0));
  static const Rgb colors[] = {0xffc9a8, 0xff9d8a, 0xe27a92};
  for (int i = 0; i < 7; i++) {
    const double w = 20 + scatter(i) * 22, x = wrap(scatter(i + 3) * 170 + t * (1.5 + i * .7), 170) - 40, y = 5 + i * 4;
    bar(c, x, y, w, 2, colors[i % 3], .85);
    bar(c, x + 4, y - 1, w * .6, 1, colors[i % 3], .85);
    bar(c, x + 3, y + 2, w * .7, 1, 0x8a4a80, .85);
  }
}

void runwayAtDusk(Canvas& c, double t) {
  for (int y = 0; y < 17; y++) {
    const double k = y / 16.0;
    c.rect(0, y, 128, 1, rgb(14 + 120 * k * k, 16 + 44 * k * k, 52 + 20 * k));
  }
  c.rect(0, 17, 128, 15, 0x07090f);
  for (int i = 0; i < 9; i++) {  // lights coming closer
    const double k = wrap(i / 9.0 + t * .05, 1), e = k * k * k, y = 17 + e * 15;
    for (const int side : {-1, 1}) c.px(64 + side * (2 + e * 50), y, kAmber);
    if (i % 2) bar(c, 64 - e * 2, y, 1 + e * 4, 1, 0xdfe6ff);
  }
  for (int i = 0; i < 14; i++) c.px(i * 9.7 + 2, 17, i % 3 ? kRed : kGreen);
  const double k = std::fmod(t, 9) / 9;
  if (k < .85) {  // someone landing ahead
    c.px(64, 2 + k * 17, kWhite);
    bar(c, 63 - k * 2, 2 + k * 17, 1, 1, kWhite);
    c.px(65 + k * 2, 2 + k * 17, kWhite);
  }
}

/* ---- airline tails ---- */

struct Point { double x, y; };

// How far a point is from a curve that runs a, b, c (b only pulls it).
double distanceTo(Point p, Point a, Point b, Point d) {
  double best = 1e9;
  for (int i = 0; i <= 24; i++) {
    const double f = i / 24.0, g = 1 - f;
    const double x = g * g * a.x + 2 * g * f * b.x + f * f * d.x, y = g * g * a.y + 2 * g * f * b.y + f * f * d.y;
    best = std::min(best, (x - p.x) * (x - p.x) + (y - p.y) * (y - p.y));
  }
  return std::sqrt(best);
}

// 32 x 32, in a 40 x 40 design. Each pixel averages nine points for soft edges.
void bigTail(Canvas& c, const Airline& a) {
  const Rgb body = a.body, wide = a.wide, narrow = a.narrow;
  for (int y = 0; y < 32; y++)
    for (int x = 0; x < 32; x++) {
      int r = 0, g = 0, b = 0;
      for (int k = 0; k < 9; k++) {
        const Point p = {(x + (k % 3 + .5) / 3) * 1.25, (y + (k / 3 + .5) / 3) * 1.25};
        const double down = (p.y - 3) / 34;
        if (down < 0 || down > 1 || p.x < 20 - 17 * down || p.x > 34 + 3 * down) continue;
        const Rgb& hit = distanceTo(p, {4, 42}, {26, 38}, {42, 23}) < 2.5 ? narrow : distanceTo(p, {0, 33}, {22, 30}, {40, 12}) < 4 ? wide : body;
        r += hit.r, g += hit.g, b += hit.b;
      }
      if (r | g | b) c.px(x, y, rgb(r / 9.0, g / 9.0, b / 9.0));
    }
}
}  // namespace

const Airline kAirlines[] = {
    {"DELTA", 0xe0344a, 0x2447a8, 0xff8a94},     {"KLM", 0x2aa7ff, 0xffffff, 0x1466c8},
    {"SOUTHWEST", 0x2f55ff, 0xff3a3a, 0xffc020}, {"LUFTHANSA", 0x1f3aa0, 0xffb020, 0xffb020},
    {"FEDEX", 0x7a35e8, 0x7a35e8, 0xff7a1a},     {"UNITED", 0x1f4fd8, 0x6db7ff, 0xffffff},
    {"EMIRATES", 0xe8edf6, 0xe02020, 0x10a050},  {"QANTAS", 0xe02020, 0xe02020, 0xffffff},
    {"UPS", 0x7a4a20, 0x7a4a20, 0xffb020}};
const int kAirlineCount = sizeof kAirlines / sizeof *kAirlines;

std::string clockText(int minute) {
  minute = ((minute % 1440) + 1440) % 1440;
  char buf[24];
  std::snprintf(buf, sizeof buf, "%d:%02d%c", (minute / 60 + 11) % 12 + 1, minute % 60, minute < 720 ? 'A' : 'P');
  return buf;
}

void drawMenu(Canvas& c, const MenuState& m, double t) {
  static void (*const icons[])(Canvas&, double) = {flightsIcon, clocksIcon, gamesIcon, scenesIcon};
  const auto& folders = menuFolders();
  const MenuFolder& f = folders[m.folder];
  icons[m.folder](c, t);
  c.text(kSmall, m.inside ? f.name : "MENU", 18, 24, m.inside ? kAmber : kGrey, Align::Center);

  const int count = static_cast<int>(m.inside ? f.items.size() : folders.size()), at = m.inside ? m.item : m.folder;
  for (int k = -1; k <= 1; k++) {
    if (at + k < 0 || at + k >= count) continue;
    const char* name = m.inside ? f.items[at + k].name : folders[at + k].name;
    if (k) {
      c.text(kSmall, name, 43, k < 0 ? 0 : 24, 0x5a6580);
      continue;
    }
    c.rect(40, 9, 88, 13, kAmber);
    c.text(kMedium, name, 43, 8, kBlack);
    if (!m.inside) for (int q = 0; q < 4; q++) c.rect(120 + q, 12 + q, 1, 7 - q * 2, kBlack);
  }
}

void drawChooser(Canvas& c, const ModeInput& in, size_t plane, double t) {
  drawOverhead(c, in.planes, plane, in.radiusMi, t, in.planesKnown);
  if (!in.planes.empty()) c.text(kSmall, std::to_string(plane + 1) + "/" + std::to_string(in.planes.size()), 128, 13, kGrey, Align::Right);
}

void drawHolding(Canvas& c, bool stop, double fraction) {
  const int x = stop ? 28 : 36;
  c.rect(x - 1, 22, 130 - x, 10, kBlack);
  c.text(kSmall, stop ? "HOLD TO STOP" : "HOLD TO FOLLOW", x, 22, kWhite);
  bar(c, x, 30, (128 - x) * std::min(1.0, fraction), 2, stop ? kRed : kGreen);
}

void drawSaying(Canvas& c, const std::string& above, const std::string& main, bool good, double t) {
  for (int i = 0; i < 30; i++) {
    const double a = i / 30.0 * kTurn, r = t * 60;
    c.px(64 + std::cos(a) * r, 15 + std::sin(a) * r * .4, good ? kGreen : kGrey);
  }
  const int half = std::max(34, std::max(Canvas::textWidth(kSmall, above), Canvas::textWidth(kMedium, main)) / 2 + 2);
  c.rect(64 - half, 2, half * 2, 24, kBlack);
  c.text(kSmall, above, 64, 3, good ? kGreen : kGrey, Align::Center);
  c.text(kMedium, main, 64, 12, kWhite, Align::Center);
}

void drawTimer(Canvas& c, const TimerState& s) {
  const bool done = s.done >= 0;
  const double p = 1 - s.left / (s.minutes * 60);
  if (done) {
    c.text(kMedium, "YOU'VE LANDED", 64, 3, kWhite, Align::Center);
    c.text(kSmall, std::to_string(s.minutes) + " MIN OF FOCUS", 64, 17, kGreen, Align::Center);
    const double r = std::fmod(s.done, 2) * 40;
    for (int i = 0; i < 40; i++) {
      const double a = 3.14 + i / 40.0 * 3.14, x = 118 + std::cos(a) * r, y = 30 + std::sin(a) * r * .5;
      if (y > 26 || x > 112) c.px(x, y, kGreen);
    }
  } else {
    char text[24];
    const int left = roundHalfUp(s.left);
    std::snprintf(text, sizeof text, "%02d:%02d", left / 60, left % 60);
    c.text(kLarge, text, 64, -2, kWhite, Align::Center);
    if (!s.running) c.text(kSmall, p > 0 ? "PAUSED" : "SET", 0, 1, kAmber);
  }
  c.rect(0, 31, 128, 1, kFaint);
  for (int x = 2; x < 128; x += 6) c.rect(x, 31, 3, 1, 0x5b657b);
  if (!done)
    for (int x = 4; x <= 124; x++) {
      const double q = (x - 4) / 120.0;
      if (q <= p) c.px(x, 29 - climb(q), kAmber);
      else if (x % 3 == 0) c.px(x, 29 - climb(q), kFaint);
    }
  const double x = std::clamp(4 + 120 * p, 3.0, 124.0), h = climb(p);
  if (!done) bar(c, x - 4, 27 - h, 9, 5, kBlack);
  drawSmallPlane(c, roundHalfUp(x), roundHalfUp(29 - h));
}

void drawWorld(Canvas& c, const WorldState& s, const ClockCity& city, double t) {
  const int m = ((city.minute + s.shift * 60) % 1440 + 1440) % 1440;
  const bool day = m >= 390 && m < 1140;
  const double f = day ? (m - 390) / 750.0 : wrap(m - 1140, 1440) / 690;
  const int x = roundHalfUp(84 + f * 40), y = roundHalfUp(20 - std::sin(f * kPi) * 7);
  c.rect(80, 9, 48, 15, day ? 0x0e2f66 : 0x070b1c);
  if (!day)
    for (int i = 0; i < 9; i++) c.px(81 + scatter(i) * 46, 10 + scatter(i + 40) * 11, scatter(i + roundHalfUp(t)) > .3 ? 0x7f8cb0 : 0x38425e);
  for (int a = -3; a <= 3; a++)
    for (int b = -3; b <= 3; b++) {
      const bool shadow = !day && (a - 2) * (a - 2) + (b + 1) * (b + 1) < 5;
      if (a * a + b * b < 10 && !shadow && y + b < 24 && y + b > 8) c.px(x + a, y + b, day ? 0xffc020 : 0xdfe6ff);
    }
  c.rect(80, 24, 48, 1, day ? kGreen : Rgb(0x1f5a3c));

  const size_t room = 24 - std::min<size_t>(12, city.who.size());
  c.text(kSmall, city.name.substr(0, room), 0, 0, kBlue);
  c.text(kSmall, city.who, 128, 0, kAmber, Align::Right);
  c.text(kLarge, clockText(m), 0, 6, kWhite);
  if (!s.planning) return c.text(kSmall, day ? "DAYTIME" : "NIGHT", 0, 25, kGrey);
  const bool awake = m >= 540 && m < 1290;
  const std::string when = !s.shift ? "NOW " : (s.shift > 0 ? "+" : "") + std::to_string(s.shift) + "H ";
  c.text(kSmall, when + (awake ? "GOOD TO CALL" : "PROBABLY ASLEEP"), 0, 25, awake ? kGreen : kAmber);
}

void drawLand(Canvas& c, const LandState& s, double t) {
  for (int i = 0; i < 16; i++) c.px(scatter(i) * 128, scatter(i + 20) * 20, kDim);
  for (int x = 0; x < 86; x++) c.rect(x, 30 - roundHalfUp(scatter(x >> 2) * 1.6), 1, 3, 0x17452d);
  c.rect(86, 29, 42, 3, 0x30384c);
  for (int x = 88; x < 128; x += 6) c.rect(x, 30, 3, 1, kWhite);
  for (int x = 86; x < 128; x += 5) c.px(x, 28, (roundHalfUp(t * 4) + x) % 3 ? Rgb(0x5a4510) : kAmber);
  if (s.stage == LandState::Stage::Over) {
    c.rect(12, 3, 104, 21, kBlack);
    c.text(kMedium, s.result, 64, 2, s.score ? kGreen : kAmber, Align::Center);
    c.text(kSmall, s.detail, 64, 15, kWhite, Align::Center);
    return;
  }
  for (int x = 14; x < 98; x += 4) c.px(x, LandState::path(x), kBlue);
  if (s.stage == LandState::Stage::Ready) c.text(kMedium, "CLICK TO FLY", 76, 1, std::fmod(t, 1.2) < .8 ? kWhite : kGrey, Align::Center);
  else c.text(kSmall, std::to_string(std::max(0, roundHalfUp((28 - s.y) * 40))) + "FT", 128, 0, kAmber, Align::Right);
  bigPlane(c, roundHalfUp(s.x) + 2, roundHalfUp(s.y), kWhite);
}

void drawTails(Canvas& c, const TailsState& s) {
  bigTail(c, kAirlines[s.question]);
  const bool over = s.answered >= 0, right = s.options[s.chosen] == s.question;
  for (int i = 0; i < 3; i++) {
    const std::string name = kAirlines[s.options[i]].name;
    const int y = 1 + i * 8;
    const bool correct = s.options[i] == s.question, lit = i == s.chosen || (over && correct);
    if (lit) c.rect(41, y - 1, Canvas::textWidth(kSmall, name) + 2, 9, !over ? kAmber : correct ? kGreen : kRed);
    c.text(kSmall, name, 42, y, lit ? kBlack : kGrey);
  }
  c.text(kSmall, "STREAK " + std::to_string(s.streak), 128, 25, kBlue, Align::Right);
  if (over) c.text(kSmall, right ? "YES!" : "NOPE", 42, 25, right ? kGreen : kRed);
}

void drawScene(Canvas& c, int scene, double t) {
  static void (*const scenes[kScenes])(Canvas&, double) = {nightSky, sunsetClouds, runwayAtDusk};
  scenes[scene](c, t);
}

void drawSceneClock(Canvas& c, int minute) {
  c.text(kSmall, clockText(minute), 127, 1, kBlack, Align::Right);
  c.text(kSmall, clockText(minute), 126, 0, kWhite, Align::Right);
}

void drawBrightness(Canvas& c, int percent) {
  c.rect(0, 20, 128, 12, kBlack);
  c.text(kSmall, "BRIGHTNESS", 0, 23, kWhite);
  for (int i = 1; i <= 10; i++) c.rect(58 + i * 6, 24, 4, 5, i * 10 <= percent ? kAmber : kFaint);
}
