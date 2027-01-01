#include "scenes/scenes.h"

#include "art.h"

using namespace art;

void drawScene(Canvas& c, int scene, float t) {
  static void (*const scenes[kSceneCount])(Canvas&, float) = {nightSky, sunsetClouds, runwayAtDusk, aurora, cityAtNight, rainyWindow};
  scenes[scene](c, t);
}

void SceneMode::turn(int by, const ModeContext&) { scene_ = wrapInt(scene_ + by, kSceneCount); }

void SceneMode::draw(Canvas& c, const ModeContext& in) const {
  drawScene(c, scene_, t_);
  if (!clock_ || !clockIsSet(in.local)) return;
  c.text(kSmall, clockText(in.minute()), 127, 1, kBlack, Align::Right);
  c.text(kSmall, clockText(in.minute()), 126, 0, kWhite, Align::Right);
}
