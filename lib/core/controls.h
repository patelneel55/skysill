// The knob and the button on top of the case. Whatever reads the hardware (or
// the simulator's page) calls turn, knob and button; this works out what was
// meant: a click, a hold, or a turn while holding.
#pragma once
#include <vector>

enum class Gesture {
  Turn,         // one step, `by` is +1 or -1
  HeldTurn,     // the same with the knob pushed in
  Click,        // a short push of the knob
  LongHold,     // the knob held in for a while without turning it
  Press,        // a short push of the button
  ButtonHold,
};
struct Input {
  Gesture gesture;
  int by = 0;
};

class Controls {
 public:
  static constexpr double kClickSeconds = .42;     // longer than this is not a click
  static constexpr double kLongHoldSeconds = 1.2;
  static constexpr double kButtonHoldSeconds = .5;

  void turn(int steps) {
    if (knob_.down) knob_.spent = true;
    for (int i = 0; i < (steps < 0 ? -steps : steps) && i < 50; i++)
      out_.push_back({knob_.down ? Gesture::HeldTurn : Gesture::Turn, steps < 0 ? -1 : 1});
  }
  void knob(bool down) { change(knob_, down, kClickSeconds, Gesture::Click); }
  void button(bool down) { change(button_, down, kButtonHoldSeconds, Gesture::Press); }

  // Call once per frame. Returns what happened since the last call.
  std::vector<Input> update(double dt) {
    pass(knob_, dt, kLongHoldSeconds, Gesture::LongHold);
    pass(button_, dt, kButtonHoldSeconds, Gesture::ButtonHold);
    std::vector<Input> now;
    now.swap(out_);
    return now;
  }

  // How far a long hold has got, 0 to 1. Stays 0 for the length of a click, so
  // that clicks do not flash it on screen.
  double holding() const {
    constexpr double from = .25;
    if (!knob_.down || knob_.spent || knob_.seconds < from) return 0;
    return (knob_.seconds - from) / (kLongHoldSeconds - from);
  }

 private:
  struct Push {
    bool down = false, spent = false;  // spent: already meant something
    double seconds = 0;
  };
  void change(Push& p, bool down, double shortest, Gesture quick) {
    if (down == p.down) return;
    if (!down && !p.spent && p.seconds < shortest) out_.push_back({quick});
    p = {down, false, 0};
  }
  void pass(Push& p, double dt, double limit, Gesture held) {
    if (!p.down || p.spent) return;
    p.seconds += dt;
    if (p.seconds < limit) return;
    p.spent = true;
    out_.push_back({held});
  }

  Push knob_, button_;
  std::vector<Input> out_;
};
