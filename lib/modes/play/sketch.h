// Draw with the knob, like an Etch A Sketch. Click to change direction, hold for
// the colors, and shake the case to start again.
#pragma once
#include <array>

#include "mode.h"

// What is drawn. It can be written down in 2,048 letters, for saving, and one
// day for sending to another Skysill.
class Sketch {
 public:
  static constexpr int kInks = 6;
  int at(int x, int y) const { return dot_[y * Canvas::W + x]; }  // 0 is empty, then the inks from 1
  void put(int x, int y, int ink) { dot_[y * Canvas::W + x] = static_cast<uint8_t>(ink); }
  bool empty() const;
  void clear() { dot_.fill(0); }
  std::string text() const;
  bool read(const std::string&);  // false leaves it as it was

 private:
  std::array<uint8_t, Canvas::W * Canvas::H> dot_{};
};
extern const Rgb kSketchInks[Sketch::kInks];

struct SketchPen {
  int x = 30, y = 16;
  int way = 0;  // across, down and across, down, up and across
  int ink = 0;
  bool lifted = false;
};
enum SketchTool { kLiftPen = Sketch::kInks, kErase, kSketchTools };  // after the inks

// `tool` is the chosen one while the tools are open, or -1. `shaking` goes from 1 to 0.
void drawSketch(Canvas&, const Sketch&, const SketchPen&, int tool, float shaking, float holding, float t);

class SketchMode : public Mode {
 public:
  const Sketch& sketch() const { return sketch_; }
  const SketchPen& pen() const { return pen_; }

  void open(int, const ModeContext&) override { tool_ = -1, t_.restart(); }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override;
  void hold(const ModeContext&) override;
  void shake(const ModeContext&) override;
  bool back(const ModeContext&) override;
  void step(double dt, const ModeContext&) override;
  void background(double dt, const ModeContext&) override;
  void draw(Canvas& c, const ModeContext& in) const override {
    drawSketch(c, sketch_, pen_, tool_, static_cast<float>(shaking_), static_cast<float>(in.holding), t_);
  }
  std::string saved() const override { return written_; }
  void restore(const std::string&) override;

 private:
  void changed() { restedFor_ = 0; }

  Sketch sketch_;
  SketchPen pen_;
  int tool_ = -1;
  double shaking_ = 0;
  double restedFor_ = -1;  // since the last change, -1 once it is written
  std::string written_;
  Ticker t_;
};
