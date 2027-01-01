#include "flights/fame.h"

#include <algorithm>

#include "art.h"

using namespace art;

namespace {
constexpr Rgb kBody = 0xeef2fa, kWindow = 0x33415c, kEngine = 0x7f8aa3, kWing = 0xaab5c9, kStripe = 0x3f6fd0, kWheel = 0x5b657b, kBlade = 0xffcf6b;

void windows(Canvas& c, int from, int to, int y, int every = 2, int size = 1) {
  for (int x = from; x < to; x += every) c.rect(x, y, size, size, kWindow);
}
// A turning propeller, seen from the side: long, then short.
bool blade(float t, float speed) { return static_cast<int>(t * speed) % 2; }

void concorde(Canvas& c, int x, int y, float) {
  polygon(c, {{12, 0}, {30, -3}, {44, -1}, {44, 1}, {30, 3}, {12, 0}}, 0xb9c4da, 1, x, y);
  polygon(c, {{4, -10}, {12, -10}, {24, -4}, {44, -1.5f}, {44, 1.5f}, {24, 4}, {12, 10}, {4, 10}, {7, 0}}, 0xb9c4da, 1, x, y);
  polygon(c, {{0, -1}, {46, -1}, {58, 0}, {46, 1}, {0, 1}}, kBody, 1, x, y);
  polygon(c, {{0, -1.2f}, {46, -1.2f}, {59, .3f}, {46, 1.6f}, {0, 1.6f}}, kBody, 1, x, y);
  c.rect(x + 6, y - 6, 6, 2, 0x6b7690);
  c.rect(x + 6, y + 5, 6, 2, 0x6b7690);
  c.rect(x + 2, y, 9, 1, kStripe);
}

void jumbo(Canvas& c, int x, int y, float) {
  polygon(c, {{1, -12}, {7, -12}, {14, -3}, {4, -3}}, kStripe, 1, x, y);
  polygon(c, {{0, -3}, {36, -3}, {40, -7}, {52, -7}, {57, -3}, {60, 0}, {57, 3}, {50, 4}, {12, 4}}, kBody, 1, x, y);
  c.rect(x + 4, y, 53, 1, kStripe);
  windows(c, x + 14, x + 50, y - 2);
  windows(c, x + 42, x + 55, y - 5);
  polygon(c, {{30, 2}, {38, 2}, {22, 9}, {16, 9}}, kWing, 1, x, y);
  c.rect(x + 32, y + 5, 7, 3, kEngine);
  c.rect(x + 24, y + 7, 6, 3, kEngine);
}

void blackbird(Canvas& c, int x, int y, float) {
  polygon(c, {{6, -10}, {16, -10}, {30, -2}, {30, 2}, {16, 10}, {6, 10}, {8, 0}}, 0x3d465e, 1, x, y);
  polygon(c, {{2, -1.5f}, {30, -3}, {50, -2}, {60, 0}, {50, 2}, {30, 3}, {2, 1.5f}}, 0x56617c, 1, x, y);
  for (const int side : {-7, 6}) {
    c.rect(x + 6, y + side, 20, 2, 0x6d7994);
    c.px(x + 26, y + side, 0x9aa6bd);
    c.rect(x - 1, y + side, 7, 2, kAmber);
    c.rect(x - 4, y + side, 3, 2, 0xff7a3a);
  }
  c.rect(x + 46, y, 4, 1, 0x8fb4ff);
}

void dc3(Canvas& c, int x, int y, float t) {
  polygon(c, {{4, -9}, {9, -10}, {14, -2}, {6, -1}}, 0xcdd6e6, 1, x, y);
  polygon(c, {{2, 0}, {14, -4}, {40, -7}, {48, -6}, {54, -2}, {53, 2}, {44, 4}, {20, 3}}, 0xcdd6e6, 1, x, y);
  windows(c, x + 20, x + 42, y - 4, 4, 2);
  c.rect(x + 46, y - 5, 3, 2, kWindow);
  polygon(c, {{26, 1}, {42, 1}, {40, 4}, {28, 4}}, 0x97a3bb, 1, x, y);
  c.rect(x + 38, y - 1, 8, 4, kEngine);
  const bool full = blade(t, 16);
  c.rect(x + 46, y - (full ? 5 : 1), 1, full ? 12 : 5, kBlade);
  c.rect(x + 39, y + 4, 3, 4, kWheel);
  c.px(x + 5, y + 2, kWheel);
}

void flyer(Canvas& c, int x, int y, float t) {
  c.rect(x + 4, y - 8, 46, 2, 0xe8d6ac);
  c.rect(x + 4, y + 3, 46, 2, 0xe8d6ac);
  for (int i = 7; i < 50; i += 7) c.rect(x + i, y - 6, 1, 9, 0xa98550);
  for (int i = 0; i < 3; i++) line(c, x + 7 + i * 14, y + 2, x + 14 + i * 14, y - 6, 0x5b4a2c);
  const bool full = blade(t, 12);
  for (const int at : {14, 39}) c.rect(x + at, y - (full ? 6 : 2), 1, full ? 9 : 3, kAmber);
  c.rect(x + 22, y + 1, 9, 2, kWindow);
  c.px(x + 31, y, 0xf2c9a0);
  c.rect(x + 12, y + 7, 30, 1, 0xa98550);
}

void spirit(Canvas& c, int x, int y, float t) {
  polygon(c, {{4, -8}, {9, -8}, {14, -1}, {4, 0}}, 0xb8c2d4, 1, x, y);
  polygon(c, {{4, -1}, {22, -4}, {44, -5}, {50, -2}, {50, 3}, {40, 5}, {22, 4}}, 0xb8c2d4, 1, x, y);
  c.rect(x + 24, y - 8, 20, 2, 0xdfe6f2);
  line(c, x + 30, y + 3, x + 27, y - 6, kEngine);
  line(c, x + 38, y + 4, x + 41, y - 6, kEngine);
  c.rect(x + 30, y - 3, 4, 3, kWindow);
  disc(c, x + 49, y, 2, 0x8a7a5a);
  const bool full = blade(t, 16);
  c.rect(x + 52, y - (full ? 7 : 1), 1, full ? 14 : 3, kBlade);
  disc(c, x + 38, y + 9, 2, kWheel);
  line(c, x + 38, y + 5, x + 38, y + 8, kEngine);
}

void superjumbo(Canvas& c, int x, int y, float) {
  polygon(c, {{1, -13}, {7, -13}, {15, -4}, {4, -4}}, 0xff5a4d, 1, x, y);
  polygon(c, {{0, -2}, {10, -6}, {46, -7}, {54, -5}, {59, 0}, {56, 4}, {48, 5}, {12, 5}}, kBody, 1, x, y);
  windows(c, x + 14, x + 52, y - 4);
  windows(c, x + 14, x + 52, y);
  c.rect(x + 54, y - 2, 2, 1, kWindow);
  polygon(c, {{28, 3}, {38, 3}, {20, 9}, {14, 9}}, kWing, 1, x, y);
  c.rect(x + 31, y + 6, 7, 3, kEngine);
  c.rect(x + 22, y + 8, 6, 3, kEngine);
}

void mriya(Canvas& c, int x, int y, float) {
  polygon(c, {{0, -2}, {12, -5}, {48, -6}, {56, -3}, {60, 0}, {56, 4}, {10, 4}}, kBody, 1, x, y);
  c.rect(x + 2, y - 3, 10, 2, 0xc4cee0);
  polygon(c, {{0, -12}, {7, -12}, {9, -2}, {2, -2}}, 0xc4cee0, 1, x, y);
  c.rect(x + 6, y - 1, 50, 1, 0xffc917);
  c.rect(x + 6, y, 50, 1, 0x3f78e0);
  polygon(c, {{28, -6}, {42, -6}, {26, -2}, {18, -2}}, kWing, 1, x, y);
  for (const int at : {20, 27, 34}) c.rect(x + at, y - 1, 5, 3, kEngine);
  c.rect(x + 54, y - 3, 2, 1, kWindow);
  for (int i = 24; i < 40; i += 2) c.px(x + i, y + 5, kWheel);
}
}  // namespace

// Checked against British Airways, the Smithsonian and Wikipedia in January 2027.
const std::vector<Legend> kLegends = {
    {"CONCORDE", "", "1969", {"NEW YORK-LONDON: 2H 53M", "TWICE THE SPEED OF SOUND", "GREW 6+ INCHES IN FLIGHT"}, concorde},
    {"BOEING 747", "", "1969", {"QUEEN OF THE SKIES", "SIX MILLION PARTS", "FLYING FOR OVER 50 YEARS"}, jumbo},
    {"SR-71", "", "1964", {"LA TO DC IN 64 MINUTES", "NONE WAS EVER SHOT DOWN", "ABOVE 85,000 FEET"}, blackbird},
    {"DC-3", "", "1935", {"STILL FLYING 90 YEARS ON", "MADE AIRLINES PROFITABLE", "OVER 10,000 WERE BUILT"}, dc3},
    {"WRIGHT", "FLYER", "1903", {"FIRST FLIGHT: 12 SECONDS", "IT WENT 120 FEET", "THE PILOT LAY DOWN"}, flyer},
    {"SPIRIT OF", "ST LOUIS", "1927", {"NEW YORK TO PARIS, ALONE", "33 AND A HALF HOURS", "NO WINDOW AT THE FRONT"}, spirit},
    {"AIRBUS", "A380", "2005", {"ROOM FOR 853 PEOPLE", "TWO FULL DECKS", "HALF THE NOISE OF A 747"}, superjumbo},
    {"ANTONOV", "AN-225", "1988", {"SIX ENGINES, 32 WHEELS", "ONLY ONE EVER FLEW", "CARRIED THE BURAN SHUTTLE"}, mriya}};

void FameMode::turn(int by, const ModeContext&) {
  which_ = wrapInt(which_ + by, static_cast<int>(kLegends.size()));
  fact_ = 0, arrived_ = 0;
}

void drawLegend(Canvas& c, const Legend& l, int fact, float arrived, float t) {
  const float away = 1 - std::min(1.f, arrived * 2.2f);
  for (int i = 0; i < 5; i++) bar(c, wrap(i * 29 - t * (9 + i * 3), 90) - 14, 4 + i * 4, 6, 1, 0x1b2438);
  l.draw(c, roundHalfUp(-away * away * 70) + 3, 13 + roundHalfUp(std::sin(t * 1.3f) * .7f), t);
  c.rect(67, 0, 61, 24, kBlack);
  if (*l.second) {
    c.text(kSmall, l.name, 128, 1, kWhite, Align::Right);
    c.text(kSmall, l.second, 128, 9, kWhite, Align::Right);
    c.text(kSmall, l.year, 128, 17, kBlue, Align::Right);
  } else {
    c.text(kMedium, l.name, 128, -1, kWhite, Align::Right);
    c.text(kSmall, l.year, 128, 13, kBlue, Align::Right);
  }
  c.rect(0, 24, 128, 8, kBlack);
  c.text(kSmall, l.facts[fact], 0, 25, kAmber);
}
