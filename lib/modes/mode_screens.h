// Drawing for the modes. Each draws onto a cleared canvas. `t` is seconds and
// only drives animation.
#pragma once
#include "modes.h"

struct MenuItem {
  const char* name;
  Mode mode;
  int option;
};
struct MenuFolder {
  const char* name;
  std::vector<MenuItem> items;
};
const std::vector<MenuFolder>& menuFolders();

void drawMenu(Canvas&, const MenuState&, double t);
void drawChooser(Canvas&, const ModeInput&, size_t plane, double t);  // the radar in Follow a plane
void drawHolding(Canvas&, bool stop, double fraction);
void drawSaying(Canvas&, const std::string& above, const std::string& main, bool good, double seconds);
void drawTimer(Canvas&, const TimerState&);
void drawWorld(Canvas&, const WorldState&, const ClockCity&, double t);
void drawLand(Canvas&, const LandState&, double t);
void drawTails(Canvas&, const TailsState&);
constexpr int kScenes = 3;
void drawScene(Canvas&, int scene, double t);
void drawSceneClock(Canvas&, int minute);
void drawBrightness(Canvas&, int percent);

std::string clockText(int minuteOfDay);  // "4:22P"
