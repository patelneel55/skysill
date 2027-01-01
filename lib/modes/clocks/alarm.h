// Wakes you with light. The display fills with dawn over the half hour before
// the time you set, from whatever else it was showing. There is no sound.
#pragma once
#include "mode.h"

class Alarm {  // the rules, without the drawing
 public:
  static constexpr int kDawnSec = 30 * 60, kSnoozeSec = 9 * 60, kGiveUpSec = 60 * 60;
  enum class State { Waiting, Rising, Snoozing };

  int minute = 7 * 60;  // of the day, when the sun is fully up
  bool on = false;

  void change(int minuteOfDay, bool isOn);
  void snooze(int64_t local);
  void stop(int64_t local);
  void step(double dt, int64_t local);

  State state() const { return state_; }
  float dawn() const { return dawn_; }        // 0 is night and 1 is day
  int snoozeLeft() const { return snoozeLeft_; }  // seconds
  int64_t stoppedFor() const { return stopped_; }
  void stoppedFor(int64_t morning) { stopped_ = morning; }

 private:
  // Counts mornings, each from the start of its dawn. Returns the seconds since then.
  int into(int64_t local, int64_t& morning) const;

  State state_ = State::Waiting;
  float dawn_ = 0;
  int snoozeLeft_ = 0;
  int64_t stopped_ = -1;       // the morning that needs no more waking
  int64_t stoppedAt_ = 0, snoozeUntil_ = 0;
  double settling_ = 0;        // seconds until a change counts, so that it does not go off while you set it
};

void drawAlarmSetting(Canvas&, int minute, bool on);
void drawDawn(Canvas&, float dawn, int minuteNow, float t);
void drawSnoozing(Canvas&, int secondsLeft);

class AlarmMode : public Mode {
 public:
  const Alarm& alarm() const { return alarm_; }

  void open(int, const ModeContext&) override { leaving_ = false; }
  void turn(int by, const ModeContext&) override;
  void click(const ModeContext&) override;
  bool back(const ModeContext&) override;
  void background(double dt, const ModeContext&) override;
  void draw(Canvas&, const ModeContext&) const override;
  bool needsClock() const override { return true; }
  bool calling() const override { return alarm_.state() == Alarm::State::Rising; }
  bool leaving() const override { return leaving_; }
  float light() const override { return calling() ? alarm_.dawn() : 0; }
  std::string saved() const override;
  void restore(const std::string&) override;

 private:
  Alarm alarm_;
  Ticker t_;
  bool leaving_ = false;
};
