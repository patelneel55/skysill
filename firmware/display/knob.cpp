#include "knob.h"

#include <Arduino.h>

#include "board.h"

void Knob::begin() {
  Serial1.setRxFIFOFull(1);  // at once, because the reaction game times people
  Serial1.onReceive([this] { listen(); });
  Serial1.begin(115200, SERIAL_8N1, board::kFromKnob, -1);
}

void Knob::listen() {
  std::lock_guard<std::mutex> lock(mutex_);
  while (Serial1.available()) {
    const KnobState before = receiver_.state;
    if (!receiver_.feed(static_cast<uint8_t>(Serial1.read()))) continue;
    heard_ = esp_timer_get_time();
    if (receiver_.state.packed() != before.packed() && events_.size() < 100) events_.push_back({receiver_.state, receiver_.steps, heard_});
  }
}

void Knob::report(Controls& to) {
  std::vector<Event> events;
  const int64_t now = esp_timer_get_time();
  {
    std::lock_guard<std::mutex> lock(mutex_);
    events.swap(events_);
    if (heard_ && now - heard_ > 1000000) {  // it says something ten times a second, so a wire came loose
      receiver_.lost();
      heard_ = 0;
      events.push_back({receiver_.state, 0, now});
    }
  }
  for (const Event& e : events) {
    to.turn(e.steps);
    to.knob(e.state.knob, static_cast<double>(e.at - reported_) / 1e6);
    to.button(e.state.button);
    if (!e.state.knob || !e.state.button) bothSince_ = 0;
    else if (!bothSince_) bothSince_ = e.at;
  }
  reported_ = now;
}

double Knob::bothHeld() const { return bothSince_ ? static_cast<double>(esp_timer_get_time() - bothSince_) / 1e6 : 0; }
