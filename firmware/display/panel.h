// The two panels, side by side as one picture of 128 x 32.
#pragma once
#include "canvas.h"
#include "power.h"

class MatrixPanel_I2S_DMA;

class Panel {
 public:
  bool begin();
  // `brightness` is how bright it should look, 0 to 1.
  void show(const Canvas&, double brightness, double dt);

 private:
  MatrixPanel_I2S_DMA* matrix_ = nullptr;
  PowerLimit power_;
  Canvas shown_;
  int level_ = -1;
};
