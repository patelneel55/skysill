// The small board by the knob. It watches the knob and the button and tells the
// display about them over one wire. See lib/core/knob_link.h.
#include <Arduino.h>

#include <initializer_list>

#include "knob_link.h"

namespace {
// Each contact connects its pin to GND. The wiring is in README.md.
constexpr int kKnobA = D0, kKnobB = D1, kKnobPush = D2, kButton = D3;  // and D6 sends
constexpr bool kHalfRounds = false;  // true if it takes two clicks of the knob to go one step

KnobSteps steps(kHalfRounds);
PushSwitch knob, button;
KnobState state;
uint8_t sent = 0;
uint32_t sentAt = 0;
}  // namespace

void setup() {
  for (const int pin : {kKnobA, kKnobB, kKnobPush, kButton}) pinMode(pin, INPUT_PULLUP);
  Serial1.begin(115200);
}

void loop() {
  const auto closed = [](int pin) { return digitalRead(pin) == LOW; };
  const uint32_t ms = millis();
  state.turned = static_cast<uint8_t>((state.turned + steps.read(closed(kKnobA), closed(kKnobB))) & 15);
  state.knob = knob.read(closed(kKnobPush), ms);
  state.button = button.read(closed(kButton), ms);
  if (const uint8_t now = state.packed(); now != sent || ms - sentAt >= 100) {
    const uint8_t message[] = {now, static_cast<uint8_t>(~now)};
    Serial1.write(message, 2);
    sent = now, sentAt = ms;
  }
  delayMicroseconds(100);
}
