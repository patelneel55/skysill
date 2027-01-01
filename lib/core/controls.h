// The knob and the button on top of the case. Whatever reads the hardware (or
// the simulator's page) calls turn, knob and button; this works out what was
// meant: a click, a hold, or a turn while holding.
#pragma once
#include <algorithm>
#include <vector>

enum class Gesture {
  Down,         // the knob has just gone in. What it meant follows as a click or a hold
  Turn,         // one step, `by` is +1 or -1
  HeldTurn,     // the same with the knob pushed in
  Click,        // a short push of the knob
  LongHold,     // the knob held in for a while without turning it
  Press,        // a short push of the button
  ButtonHold,
  Knock,        // on the desk or the case
  Shake,        // the whole case
};
struct Input {
  Gesture gesture;
  int by = 0;
  double ago = 0;  // for Down: seconds before this frame
};

class Controls {
 public:
  static constexpr double kJustNow = 1e9;
  static constexpr double kClickSeconds = .42;     // longer than this is not a click
  static constexpr double kLongHoldSeconds = 1.2;
  static constexpr double kButtonHoldSeconds = .5;

  void turn(int steps) {
    if (knob_.down) knob_.spent = true;
    for (int i = 0; i < (steps < 0 ? -steps : steps) && i < 50; i++)
      out_.push_back({knob_.down ? Gesture::HeldTurn : Gesture::Turn, steps < 0 ? -1 : 1});
  }
  // `after` is when it happened, in seconds since the last update. Leave it out
  // for just now. Games that time people need it: a frame is 30 ms long.
  void knob(bool down, double after = kJustNow) {
    if (down && !knob_.down) out_.push_back({Gesture::Down, 0, after});
    change(knob_, down, kClickSeconds, Gesture::Click);
  }
  void button(bool down) { change(button_, down, kButtonHoldSeconds, Gesture::Press); }

  // From the motion sensor. Using the knob moves the case too, so a knock only
  // counts when nobody has touched it for a moment.
  void knock() { if (still_ > .6 && !knob_.down && !button_.down) out_.push_back({Gesture::Knock}); }
  void shake() { out_.push_back({Gesture::Shake}); }

  // Call once per frame. Returns what happened since the last call.
  std::vector<Input> update(double dt) {
    pass(knob_, dt, kLongHoldSeconds, Gesture::LongHold);
    pass(button_, dt, kButtonHoldSeconds, Gesture::ButtonHold);
    std::vector<Input> now;
    now.swap(out_);
    const auto byHand = [](const Input& i) { return i.gesture != Gesture::Knock && i.gesture != Gesture::Shake; };
    still_ = std::any_of(now.begin(), now.end(), byHand) ? 0 : still_ + dt;
    for (Input& i : now) if (i.gesture == Gesture::Down) i.ago = i.ago < dt ? dt - i.ago : 0;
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
  double still_ = 1;  // seconds since anyone used them
  std::vector<Input> out_;
};
