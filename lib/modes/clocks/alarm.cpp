#include "clocks/alarm.h"

#include <sstream>

#include "art.h"

using namespace art;

namespace {
constexpr double kSettleSeconds = 5;
constexpr float kAfterSnooze = .55f;  // how bright it comes back, and then it takes a minute to the top
constexpr int64_t kJustWoken = 3 * 3600;
constexpr int64_t kClockIsSet = 1600000000;  // before this, the device has not been online to learn the time
}  // namespace

int Alarm::into(int64_t local, int64_t& morning) const {
  const int64_t since = local - (minute * 60 - kDawnSec);
  morning = since / 86400;
  return static_cast<int>(since % 86400);
}

void Alarm::change(int minuteOfDay, bool isOn) {
  minute = wrapInt(minuteOfDay, 1440);
  on = isOn;
  state_ = State::Waiting;
  snoozeUntil_ = 0;
  stopped_ = -1;
  settling_ = kSettleSeconds;
}

void Alarm::snooze(int64_t local) {
  if (state_ != State::Rising) return;
  snoozeUntil_ = local + kSnoozeSec;
  snoozeLeft_ = kSnoozeSec;
  state_ = State::Snoozing;
}

void Alarm::stop(int64_t local) {
  into(local, stopped_);
  stoppedAt_ = local;
  snoozeUntil_ = 0;
  state_ = State::Waiting;
}

void Alarm::step(double dt, int64_t local) {
  if (local < kClockIsSet) return;
  int64_t morning;
  const int since = into(local, morning);
  if (settling_ > 0) {
    // A time that has already gone by is meant for tomorrow. So is one set by
    // someone it has just woken, even if that dawn would be under way.
    if ((settling_ -= dt) <= 0 && (since >= kDawnSec || local - stoppedAt_ < kJustWoken)) stopped_ = morning;
    return;
  }
  state_ = State::Waiting;
  if (!on || stopped_ == morning || since >= kDawnSec + kGiveUpSec) return;
  if (local < snoozeUntil_) {
    state_ = State::Snoozing;
    snoozeLeft_ = static_cast<int>(snoozeUntil_ - local);
    return;
  }
  state_ = State::Rising;
  dawn_ = std::min(1.f, static_cast<float>(since) / kDawnSec);
  if (snoozeUntil_) dawn_ = std::min(dawn_, kAfterSnooze + (1 - kAfterSnooze) * static_cast<float>(local - snoozeUntil_) / 60);
}

void AlarmMode::turn(int by, const ModeContext&) {
  if (alarm_.state() == Alarm::State::Waiting) alarm_.change(alarm_.minute + by * 5, alarm_.on);
}

void AlarmMode::click(const ModeContext& in) {
  if (alarm_.state() == Alarm::State::Waiting) return alarm_.change(alarm_.minute, !alarm_.on);
  alarm_.stop(in.local);
  leaving_ = true;
}

bool AlarmMode::back(const ModeContext& in) {
  if (!calling()) return false;
  alarm_.snooze(in.local);
  return true;
}

void AlarmMode::background(double dt, const ModeContext& in) {
  t_ += dt;
  const bool was = calling();
  alarm_.step(dt, in.local);
  leaving_ = was && alarm_.state() == Alarm::State::Waiting;  // nobody answered
}

void AlarmMode::draw(Canvas& c, const ModeContext& in) const {
  switch (alarm_.state()) {
    case Alarm::State::Waiting: return drawAlarmSetting(c, alarm_.minute, alarm_.on);
    case Alarm::State::Rising: return drawDawn(c, alarm_.dawn(), in.minute(), static_cast<float>(t_));
    case Alarm::State::Snoozing: return drawSnoozing(c, alarm_.snoozeLeft());
  }
}

// The morning is kept too, so a power cut does not wake you twice.
std::string AlarmMode::saved() const {
  return std::to_string(alarm_.minute) + " " + std::to_string(alarm_.on) + " " + std::to_string(alarm_.stoppedFor());
}

void AlarmMode::restore(const std::string& text) {
  std::istringstream in(text);
  int minute = 0;
  bool on = false;
  int64_t stopped = -1;
  if (!(in >> minute >> on >> stopped) || minute < 0 || minute >= 1440) return;
  alarm_ = {};
  alarm_.minute = minute, alarm_.on = on;
  alarm_.stoppedFor(stopped);
}

void drawAlarmSetting(Canvas& c, int minute, bool on) {
  c.text(kLarge, clockText(minute), 64, -1, on ? kWhite : kGrey, Align::Center);
  c.text(kSmall, on ? "SUNRISE STARTS " + clockText(minute - 30) : "ALARM OFF", 64, 24, on ? kAmber : kGrey, Align::Center);
  const Rgb color = on ? kAmber : Rgb(0x3a4358);
  for (int a = 0; a <= 24; a++) c.px(12 + std::cos(a / 24.f * kPi) * 6, 18 - std::sin(a / 24.f * kPi) * 6, color);
  static const int rays[][2] = {{12, 8}, {3, 10}, {21, 10}};
  for (const auto& r : rays) c.px(r[0], r[1], color);
  c.rect(3, 18, 19, 1, color);
}

void drawDawn(Canvas& c, float k, int minuteNow, float t) {
  static const Color top[] = {{2, 3, 14}, {44, 26, 96}, {86, 96, 190}, {70, 150, 235}};
  static const Color horizon[] = {{8, 8, 26}, {214, 74, 52}, {255, 168, 72}, {255, 226, 150}};
  const float q = k * 2.999f;
  const int i = static_cast<int>(q);
  paintSky(c, {mix(top[i], top[i + 1], q - i), mix(horizon[i], horizon[i + 1], q - i)});
  stars(c, t, 1 - k * 2.4f);

  const int y = roundHalfUp(36 - k * 24);
  for (int r = 13; r > 6; r--) disc(c, 101, y, r, 0xffd070, .1f);
  disc(c, 101, y, 6, mix({255, 110, 50}, {255, 240, 180}, k));
  const Rgb ground = mix({3, 4, 8}, {26, 74, 40}, k);
  for (int x = 0; x < 128; x++) {
    const float h = 3 + std::sin(x * .05f) * 1.6f + std::sin(x * .13f + 2);
    bar(c, x, 32 - h, 1, h + 1, ground);
  }
  outlined(c, kLarge, clockText(minuteNow), 2, -1, kWhite);
  if (k >= 1 && wrap(t, 2.4f) < 1.7f) outlined(c, kSmall, "PRESS TO SNOOZE", 2, 20, kWhite);
}

void drawSnoozing(Canvas& c, int secondsLeft) {
  c.rect(0, 0, 128, 32, 0x07060f);
  c.text(kMedium, "SNOOZING", 64, 4, 0xa06a4a, Align::Center);
  c.text(kSmall, "BACK IN " + std::to_string((secondsLeft + 59) / 60) + " MIN", 64, 20, 0x6a4a40, Align::Center);
}
