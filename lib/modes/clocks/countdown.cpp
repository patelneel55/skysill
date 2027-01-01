#include "clocks/countdown.h"

#include <cstdio>
#include <sstream>

#include "art.h"
#include "dates.h"

using namespace art;

namespace {
struct Label {
  const char* name;
  const char* rows[6];
  Ink inks[5];
};
// Saved countdowns keep the place in this table, so add new ones at the end.
const Label kLabels[kCountdownKinds] = {
    {"NEW YEAR", {".y..r..b.", "..y.r.b..", "...yrb...", ".ggg.ggg.", "...brp...", "..b.r.p.."},
     {{'y', 0xffc020}, {'r', 0xff4d4d}, {'b', 0x6db7ff}, {'g', 0x3ee07f}, {'p', 0xc07aff}}},
    {"TRIP", {".gg.gg...", "g.ggg.g..", "..gbg....", "...b.....", "...b.....", "..yyyyy.."}, {{'g', 0x3ee07f}, {'b', 0xb8763a}, {'y', 0xffd479}}},
    {"BIRTHDAY", {"...y.y.y.", "...w.w.w.", "..ppppppp", "..wpwpwpw", "..ppppppp", "..ppppppp"}, {{'y', 0xffc020}, {'w', 0xffffff}, {'p', 0xff6fa0}}},
    {"VISIT", {"....a....", "...aaa...", "..aaaaa..", ".aaaaaaa.", "..wwbww..", "..wwbww.."}, {{'a', 0xff6a4d}, {'w', 0xe8edf6}, {'b', 0x8a5a2a}}},
    {"HOLIDAY", {"....y....", "....g....", "...ggg...", "..ggrgg..", ".grggggg.", "....b...."},
     {{'y', 0xffc020}, {'g', 0x2fbf6a}, {'r', 0xff4d4d}, {'b', 0xb8763a}}},
    {"BIG DAY", {"....y....", "...yyy...", "yyyyyyyyy", "..yyyyy..", "..yy.yy..", ".y.....y."}, {{'y', 0xffc020}}}};

int64_t nextNewYear(int64_t today) {
  int y = 1970, m = 1, d = 1;
  std::sscanf(writeTime(today * 86400).c_str(), "%d-%d-%d", &y, &m, &d);
  return m == 1 && d == 1 ? today : daysSince1970(y + 1, 1, 1);
}
int daysUntil(const Countdown& c, int64_t today) { return static_cast<int>(c.day - today); }
}  // namespace

const char* countdownLabel(int kind) { return kLabels[kind].name; }

std::vector<Countdown> CountdownMode::list(int64_t today) const {
  std::vector<Countdown> all = own_;
  all.push_back({0, nextNewYear(today), 30});
  std::stable_sort(all.begin(), all.end(), [](const Countdown& a, const Countdown& b) { return a.day < b.day; });
  return all;
}
Countdown CountdownMode::shown(int64_t today) const {
  const auto all = list(today);
  return all[static_cast<size_t>(index_) % all.size()];
}

void CountdownMode::open(int, const ModeContext&) {
  index_ = 0;
  stage_ = Stage::Looking;
  t_ = 0;
}

void CountdownMode::turn(int by, const ModeContext& in) {
  switch (stage_) {
    case Stage::Looking: index_ = wrapInt(index_ + by, static_cast<int>(own_.size()) + 1); break;
    case Stage::PickDay: day_ = std::clamp(day_ + by, in.day() + 1, in.day() + kFurthest); break;
    case Stage::PickLabel: kind_ = 1 + wrapInt(kind_ - 1 + by, kCountdownKinds - 1); break;
    case Stage::Removing: remove_ = !remove_; break;
  }
}

void CountdownMode::hold(const ModeContext& in) {
  if (stage_ != Stage::Looking || own_.size() >= kMost) return;
  stage_ = Stage::PickDay;
  day_ = in.day() + 7;
  kind_ = 1;
}

void CountdownMode::click(const ModeContext& in) {
  const Countdown now = shown(in.day());
  switch (stage_) {
    case Stage::Looking:
      if (now.kind) stage_ = Stage::Removing, remove_ = false;
      break;
    case Stage::PickDay: stage_ = Stage::PickLabel; break;
    case Stage::PickLabel: {
      const Countdown added = {kind_, day_, std::max(30, static_cast<int>(day_ - in.day()))};
      own_.push_back(added);
      const auto all = list(in.day());
      for (size_t i = 0; i < all.size(); i++) if (all[i].day == added.day && all[i].kind == added.kind) index_ = static_cast<int>(i);
      stage_ = Stage::Looking;
      break;
    }
    case Stage::Removing:
      stage_ = Stage::Looking;
      if (!remove_) break;
      for (auto it = own_.begin(); it != own_.end(); ++it)
        if (it->day == now.day && it->kind == now.kind) {
          own_.erase(it);
          break;
        }
      index_ = 0;
      break;
  }
}

bool CountdownMode::back(const ModeContext&) {
  if (stage_ == Stage::Looking) return false;
  stage_ = Stage::Looking;
  return true;
}

void CountdownMode::background(double, const ModeContext& in) {
  if (in.now <= 0) return;
  own_.erase(std::remove_if(own_.begin(), own_.end(), [&](const Countdown& c) { return c.day < in.day(); }), own_.end());
}

std::string CountdownMode::saved() const {
  std::ostringstream o;
  for (const auto& c : own_) o << c.kind << ' ' << c.day << ' ' << c.span << '\n';
  return o.str();
}

void CountdownMode::restore(const std::string& text) {
  std::istringstream in(text);
  own_.clear();
  for (Countdown c; own_.size() < kMost && in >> c.kind >> c.day >> c.span;)
    if (c.kind > 0 && c.kind < kCountdownKinds && c.span > 0) own_.push_back(c);
}

void CountdownMode::draw(Canvas& c, const ModeContext& in) const {
  if (stage_ == Stage::PickDay) return drawPickDay(c, day_, static_cast<int>(day_ - in.day()));
  if (stage_ == Stage::PickLabel) return drawPickLabel(c, kind_, day_);
  const Countdown now = shown(in.day());
  if (stage_ == Stage::Removing) {
    c.text(kSmall, countdownLabel(now.kind), 0, 0, kAmber);
    c.text(kSmall, dateText(now.day), 128, 0, kGrey, Align::Right);
    c.text(kSmall, "REMOVE THIS ONE?", 0, 12, kWhite);
    choice(c, "REMOVE", choice(c, "KEEP", 2, 24, !remove_), 24, remove_, kRed);
    return;
  }
  drawCountdown(c, now, in.local, index_, static_cast<int>(own_.size()) + 1, static_cast<float>(t_));
  if (in.holding > 0) {
    c.rect(0, 22, 128, 10, kBlack);
    const bool full = own_.size() >= kMost;
    c.text(kSmall, full ? "REMOVE ONE FIRST" : "HOLD TO ADD ONE", 0, 22, kWhite);
    bar(c, 0, 30, full ? 0 : 128 * std::min(1.f, static_cast<float>(in.holding)), 2, kGreen);
  }
}

void drawPickDay(Canvas& c, int64_t day, int daysFromNow) {
  c.text(kSmall, "WHEN?", 0, 0, kAmber);
  c.text(kSmall, "CLICK", 128, 0, kGrey, Align::Right);
  c.text(kLarge, dateText(day), 0, 6, kWhite);
  c.text(kSmall, weekdayText(day), 128, 13, kBlue, Align::Right);
  c.text(kSmall, daysFromNow == 1 ? "TOMORROW" : std::to_string(daysFromNow) + " DAYS FROM NOW", 0, 25, kGreen);
}

void drawPickLabel(Canvas& c, int kind, int64_t day) {
  c.text(kSmall, "WHAT IS IT?", 0, 0, kAmber);
  c.text(kSmall, "CLICK TO SAVE", 128, 0, kGrey, Align::Right);
  c.text(kLarge, kLabels[kind].name, 0, 6, kWhite);
  picture(c, kLabels[kind].rows, 114, 11, kLabels[kind].inks);
  c.text(kSmall, dateText(day), 0, 25, kGreen);
}

void drawCountdown(Canvas& c, const Countdown& it, int64_t local, int index, int count, float t) {
  const Label& label = kLabels[it.kind];
  const int days = daysUntil(it, local / 86400);
  if (days <= 0) {
    static const Rgb colors[] = {kAmber, kGreen, kBlue, 0xff6fa0};
    for (int i = 0; i < 34; i++) {
      const float y = wrap(scatter(i) * 40 + t * (5 + scatter(i + 9) * 7), 38) - 3;
      c.px(scatter(i + 50) * 128 + std::sin(t * 2 + i) * 2, y, colors[i % 4]);
    }
    const int w = Canvas::textWidth(kMedium, label.name) + 4;
    c.rect(64 - w / 2, 2, w, 12, kBlack);
    c.text(kMedium, label.name, 64, 1, kWhite, Align::Center);
    c.rect(43, 16, 42, 10, kBlack);
    c.text(kSmall, "IT'S TODAY", 64, 17, kAmber, Align::Center);
    return;
  }
  c.text(kSmall, label.name, 0, 0, kAmber);
  c.text(kSmall, dateText(it.day), 128, 0, kGrey, Align::Right);

  std::string number = std::to_string(days);
  const char* unit = "DAYS";
  if (days == 1) {  // the last day goes by the clock
    const int left = static_cast<int>(it.day * 86400 - local), minutes = (left + 59) / 60;
    unit = left < 60 ? "SEC" : minutes >= 60 ? "HRS" : "MIN";
    number = std::to_string(left < 60 ? left : minutes);
    if (minutes >= 60) {
      char text[24];
      std::snprintf(text, sizeof text, "%d:%02d", minutes / 60, minutes % 60);
      number = text;
    }
  }
  c.text(kLarge, number, 0, 7, kWhite);
  const int w = Canvas::textWidth(kLarge, number) + 3;
  c.text(kSmall, unit, w, 17, kGreen);

  const int from = std::max(62, w + 24), to = 112;
  const float flown = std::clamp(1 - static_cast<float>(days) / it.span, .04f, .9f);
  const auto height = [](float q) { return 24 - std::sin(q * kPi) * 10; };
  for (int x = from; x < to; x++) {
    const float q = static_cast<float>(x - from) / (to - from);
    if (q <= flown) c.px(x, height(q), kAmber);
    else if ((x - from) % 3 == 0) c.px(x, height(q), kGrey);
  }
  const float x = from + (to - from) * flown, y = height(flown) + std::sin(t * 2) * .6f;
  bar(c, x - 4, y - 3, 9, 6, kBlack);
  smallPlane(c, roundHalfUp(x), roundHalfUp(y), kWhite);
  picture(c, label.rows, 116, 20, label.inks);
  if (count > 1) for (int i = 0; i < count; i++) c.rect(i * 4, 29, 2, 2, i == index ? kAmber : kFaint);
}
