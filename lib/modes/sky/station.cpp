#include "sky/station.h"

#include <algorithm>

#include "art.h"

using namespace art;

namespace {
constexpr int kPositionsPerFrame = 2;  // each takes the ESP32 about half a millisecond
constexpr double kPlaySeconds = 9;

Point onArc(const Pass& p, float along) {
  return {10 + along * 108, 28 - std::sin(along * kPi) * static_cast<float>(p.top) / 90 * 26};
}

void ground(Canvas& c, float t) {
  stars(c, t, .5f, 26, 34);
  for (int x = 0; x < Canvas::W; x++) c.rect(x, 29 - roundHalfUp(scatter(x >> 2) * 1.6f), 1, 4, 0x0b1020);
}

std::string countdown(Utc seconds) {
  const int m = static_cast<int>((seconds + 59) / 60), h = m / 60;
  if (h >= 48) return std::to_string(h / 24) + " DAYS";
  return h ? std::to_string(h) + "H" + (m % 60 < 10 ? "0" : "") + std::to_string(m % 60) : std::to_string(m) + "M";
}

bool isUp(const Pass& p, Utc now) { return now >= p.from && now <= p.to; }
}  // namespace

void StationMode::turn(int by, const ModeContext&) {
  which_ = std::clamp(which_ + by, 0, std::max(0, static_cast<int>(passes_.size()) - 1));
  playing_ = -1;
}

// A search takes the ESP32 half a minute, so the passes it knows stay up meanwhile.
void StationMode::look(const ModeContext& in) {
  const bool moved = home_.lat != in.home.lat || home_.lon != in.home.lon;
  if (moved) passes_.clear(), found_ = false;
  while (!passes_.empty() && passes_[0].to < in.now) {
    passes_.erase(passes_.begin());
    which_ = std::max(0, which_ - 1);
    searched_ = 0;
  }
  if (!in.station || !in.station->fresh(in.now) || !in.home.known) return;
  if (moved || epoch_ != in.station->epoch || std::abs(in.now - searched_) > 86400) {
    home_ = in.home, epoch_ = in.station->epoch, searched_ = in.now;
    finder_.start(*in.station, in.home, in.now);
  }
  if (finder_.done()) return;
  finder_.work(kPositionsPerFrame);
  if (!found_ || finder_.done()) passes_ = finder_.passes();  // the first time, each one as it turns up
  found_ = found_ || finder_.done();
  which_ = std::clamp(which_, 0, std::max(0, static_cast<int>(passes_.size()) - 1));
}

void StationMode::step(double dt, const ModeContext& in) {
  t_.step(dt);
  if (playing_ >= 0 && (playing_ += dt / kPlaySeconds) > 1.1) playing_ = -1;
  look(in);
}

void StationMode::draw(Canvas& c, const ModeContext& in) const {
  if (!passes_.empty()) {
    const Pass& p = passes_[which_];
    if (playing_ >= 0) return drawStationFlight(c, p, static_cast<float>(playing_), t_);
    if (isUp(p, in.now)) return drawStationFlight(c, p, static_cast<float>(in.now - p.from) / std::max<Utc>(1, p.to - p.from), t_);
    return drawStationPass(c, p, which_, static_cast<int>(passes_.size()), in.now, t_);
  }
  const bool old = in.station && !in.station->fresh(in.now);
  const auto say = [&](const char* first, const char* second) {
    ground(c, t_);
    c.text(kSmall, "SPACE STATION", 64, 0, kBlue, Align::Center);
    outlined(c, kSmall, first, 64, 10, kWhite, Align::Center);
    outlined(c, kSmall, second, 64, 19, kGrey, Align::Center);
  };
  if (!in.station) say("FINDING ITS ORBIT", "NEEDS THE INTERNET");
  else if (old) say("ITS ORBIT IS TOO OLD", "ASKING FOR A NEW ONE");
  else if (found_) say("NOT VISIBLE FROM HOME", "IN THE NEXT 10 DAYS");
  else say("LOOKING FOR A PASS", "ONE MOMENT");
}

void drawStationPass(Canvas& c, const Pass& p, int which, int count, Utc now, float t) {
  ground(c, t);
  for (int k = 0; k < 50; k++) {
    const Point at = onArc(p, k / 50.f);
    c.px(at.x, at.y, 0x2f4470);
  }
  c.rect(20, 0, 88, 23, kBlack);
  c.text(kSmall, "SPACE STATION", 64, 0, kBlue, Align::Center);
  c.text(kLarge, countdown(p.from - now), 64, 5, kWhite, Align::Center);
  c.text(kSmall, compassName(p.first.toward), 0, 21, kAmber);
  c.text(kSmall, compassName(p.last.toward), 128, 21, kAmber, Align::Right);
  dots(c, 65 - count * 2, 27, count, which);
}

void drawStationFlight(Canvas& c, const Pass& p, float along, float t) {
  ground(c, t);
  constexpr int kTrail = 22;
  for (int i = kTrail - 1; i >= 0; i--) {
    const float k = along - static_cast<float>(i) * .008f;
    if (k < 0 || k > 1) continue;
    const Point at = onArc(p, k);
    c.blend(roundHalfUp(at.x), roundHalfUp(at.y), i ? 0x8fb4ff : 0xffffff, 1 - static_cast<float>(i) / kTrail);
  }
  if (along <= 1 && wrap(t, .8f) < .6f) {
    const Point at = onArc(p, along);
    c.px(at.x - 1, at.y, 0xdfe8ff), c.px(at.x + 1, at.y, 0xdfe8ff);
  }
  c.text(kSmall, compassName(p.first.toward), 0, 21, kGrey);
  c.text(kSmall, compassName(p.last.toward), 128, 21, kGrey, Align::Right);
  if (along < .12f || along > .9f) c.text(kSmall, along < .5f ? "HERE IT COMES" : "THERE IT GOES", 64, 8, kAmber, Align::Center);
}
