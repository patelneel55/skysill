// The tracked flights. The Display draws them; this is only their place in the menu.
#pragma once
#include "mode.h"

class LiveMode : public Mode {
 public:
  void draw(Canvas&, const ModeContext&) const override {}
};
