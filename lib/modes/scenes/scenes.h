// Pictures to leave on. Turn for the next one, and click to show the time. Each
// is a function in its own file. To add one: write it, add it to the list here
// and in scenes.cpp, and give it a line in registry.cpp.
#pragma once
#include "mode.h"

enum SceneId { kNightSky, kSunsetClouds, kRunwayAtDusk, kAurora, kCityAtNight, kRainyWindow, kSceneCount };

void nightSky(Canvas&, float t);
void sunsetClouds(Canvas&, float t);
void runwayAtDusk(Canvas&, float t);
void aurora(Canvas&, float t);
void cityAtNight(Canvas&, float t);
void rainyWindow(Canvas&, float t);

void drawScene(Canvas&, int scene, float t);

class SceneMode : public Mode {
 public:
  void open(int option, const ModeContext&) override { scene_ = option, t_.restart(); }
  int option() const override { return scene_; }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override { clock_ = !clock_; }
  void step(double dt, const ModeContext&) override { t_.step(dt); }
  void draw(Canvas&, const ModeContext&) const override;
  std::string saved() const override { return clock_ ? "clock" : ""; }
  void restore(const std::string& text) override { clock_ = text == "clock"; }

 private:
  int scene_ = 0;
  bool clock_ = false;
  Ticker t_;
};
