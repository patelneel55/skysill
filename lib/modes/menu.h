// The menu on the display: folders, and what is in them.
#pragma once
#include "canvas.h"

struct MenuState {
  bool open = false;
  int folder = 0, item = 0;
  bool inside = false;  // a folder is open
};
void drawMenu(Canvas&, const MenuState&, float t);
void drawBrightness(Canvas&, int percent);

void flightsIcon(Canvas&, float t);
void clocksIcon(Canvas&, float t);
void gamesIcon(Canvas&, float t);
void scenesIcon(Canvas&, float t);
void skyIcon(Canvas&, float t);
void playIcon(Canvas&, float t);
