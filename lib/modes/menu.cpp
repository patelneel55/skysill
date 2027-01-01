#include "menu.h"

#include "art.h"
#include "play/pet.h"
#include "registry.h"

using namespace art;

void flightsIcon(Canvas& c, float t) {
  for (int i = 0; i < 3; i++) c.px(3 + wrap(i * 11 - t * 9, 32), 4 + i * 6, 0x3a4a6e);
  bigPlane(c, 18, 10 + roundHalfUp(std::sin(t * 2) * .8f), kBlue);
}

void clocksIcon(Canvas& c, float t) {
  for (int k = 0; k < 60; k++) c.px(18 + std::cos(k / 60.f * kTurn) * 9, 10 + std::sin(k / 60.f * kTurn) * 9, kGreen);
  const float x = std::sin(t), y = std::cos(t);
  for (int q = 0; q < 7; q++) c.px(18 + x * q, 10 - y * q, kWhite);
  for (int q = 0; q < 5; q++) c.px(18 + q, 10, kWhite);
}

void gamesIcon(Canvas& c, float t) {
  static const char* const pad[] = {"...###.......###...", "..#################.", ".###################", ".###o############o##",
                                    "###ooo#########o####", "####o############o##", "####################", "######........######",
                                    "#####..........#####", ".###............###."};
  picture(c, pad, 8, 5, {Ink{'#', 0xff5a7d}, Ink{'o', fraction(t) < .5f ? kWhite : kAmber}});
}

void scenesIcon(Canvas& c, float t) {
  for (int y = -5; y <= 5; y++)
    for (int x = -5; x <= 5; x++)
      if (x * x + y * y < 28 && (x - 3) * (x - 3) + (y + 2) * (y + 2) >= 20) c.px(17 + x, 9 + y, 0xffe3a0);
  static const int stars[][2] = {{7, 4}, {27, 6}, {25, 15}, {9, 16}, {30, 12}};
  for (int i = 0; i < 5; i++) c.px(stars[i][0], stars[i][1], std::sin(t * 2 + i * 2) > -.2f ? kWhite : kDim);
}

void skyIcon(Canvas& c, float) {
  const auto ring = [&](bool front) {
    for (int a = 0; a < 60; a++) {
      const float q = a / 60.f * kTurn, s = std::sin(q);
      if ((s >= 0) == front) c.px(18 + std::cos(q) * 13, 10 + s * 4 - std::cos(q) * 3, front ? 0xffe3a0 : 0xd9c08a);
    }
  };
  ring(false);
  disc(c, 18, 10, 6, 0xffb878);
  c.rect(13, 9, 11, 1, 0xd98a50), c.rect(13, 12, 11, 1, 0xd98a50);
  ring(true);
}

void playIcon(Canvas& c, float t) { drawPet(c, 18, 10 + roundHalfUp(std::sin(t * 3)), 2, {}, t); }

void drawMenu(Canvas& c, const MenuState& m, float t) {
  const auto& folders = menuFolders();
  const MenuFolder& f = folders[m.folder];
  f.icon(c, t);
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

void drawBrightness(Canvas& c, int percent) {
  c.rect(0, 20, 128, 12, kBlack);
  c.text(kSmall, "BRIGHTNESS", 0, 23, kWhite);
  for (int i = 1; i <= 10; i++) c.rect(58 + i * 6, 24, 4, 5, i * 10 <= percent ? kAmber : kFaint);
}
