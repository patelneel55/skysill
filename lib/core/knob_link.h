// The display's controller has only two spare pins, and the knob and button need
// four. So a small board reads them, and sends what it sees over one wire.
//
// Each message is two bytes: the whole state, and the same upside down as a
// check. The turn is a count that wraps at 16, so a message that got lost is
// made up for by the next. It is sent at every change, and ten times a second.
#pragma once
#include <cstdint>

struct KnobState {
  uint8_t turned = 0;  // steps clockwise since it started, wrapping at 16
  bool knob = false, button = false;  // pushed in

  uint8_t packed() const { return static_cast<uint8_t>(0x40 | (turned & 15) << 2 | (button ? 2 : 0) | (knob ? 1 : 0)); }
};

// The other end. Feed it every byte; true means that `state` is news from a
// whole message, and `steps` how far the knob went since the last one.
class KnobReceiver {
 public:
  bool feed(uint8_t byte) {
    const uint8_t first = first_;
    first_ = byte;
    if (static_cast<uint8_t>(~first) != byte || (first & 0xc0) != 0x40) return false;
    first_ = 0;
    KnobState next;
    next.turned = first >> 2 & 15, next.button = first & 2, next.knob = first & 1;
    const int by = (next.turned - state.turned) & 15;
    steps = known_ ? (by < 8 ? by : by - 16) : 0;  // wherever it starts is no turn
    known_ = true;
    state = next;
    return true;
  }
  void lost() { known_ = false, state.knob = state.button = false; }  // nothing heard for a while

  KnobState state;
  int steps = 0;

 private:
  uint8_t first_ = 0;
  bool known_ = false;
};

// Turns the two contacts of the knob into steps. A contact that bounces goes
// back and forth between two places next to each other, which adds up to nothing.
class KnobSteps {
 public:
  // Most knobs go through a whole round of their contacts from one click to the
  // next. `halfRounds` is for the kind that stops halfway too.
  explicit KnobSteps(bool halfRounds = false) : halfRounds_(halfRounds) {}

  // Call it often with the contacts as they are, true for closed. Returns -1, 0 or 1.
  int read(bool a, bool b) {
    const int now = a ? (b ? 2 : 1) : (b ? 3 : 0);  // the order they come by, clockwise
    const int by = (now - at_) & 3;
    at_ = now;
    if (by == 1) quarters_++;
    if (by == 3) quarters_--;
    if (now != 0 && !(halfRounds_ && now == 2)) return 0;  // between two clicks
    const int enough = halfRounds_ ? 1 : 2;  // one that went by too fast to see does not matter
    const int step = quarters_ >= enough ? 1 : quarters_ <= -enough ? -1 : 0;
    quarters_ = 0;
    return step;
  }

 private:
  const bool halfRounds_;
  int at_ = 0, quarters_ = 0;
};

// A push switch. It counts at once, and then not again until it has been still.
class PushSwitch {
 public:
  static constexpr uint32_t kSettleMs = 15;
  bool read(bool closed, uint32_t ms) {
    if (closed != down_ && ms - changed_ >= kSettleMs) down_ = closed, changed_ = ms;
    return down_;
  }

 private:
  bool down_ = false;
  uint32_t changed_ = 0;
};
