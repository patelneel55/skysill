// The board's two microphones, behind an ES7210. They are off, without a clock
// or power, unless something on the screen is listening.
#pragma once
#include <driver/i2s_std.h>

#include "app.h"

class Microphone {
 public:
  // Once per frame. Turns it on and off as the app wants, and passes on the sound.
  void step(App&);

 private:
  bool start();
  void stop();

  i2s_chan_handle_t sound_ = nullptr;
  bool broken_ = false;
};
