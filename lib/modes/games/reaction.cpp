#include "games/reaction.h"

#include "art.h"

using namespace art;

namespace {
const Rgb kColors[] = {0xffb020, 0x6db7ff, 0x3ee07f, 0xff6fa0};
constexpr double kLeastWait = 2.9, kMoreWait = 2.6;  // seconds before green
constexpr double kReadResult = .35;                  // a second push this soon was a slip
}  // namespace

void Reaction::players(int by) {
  if (s_.stage == Stage::Setup) s_.count = std::clamp(s_.count + by, 1, ReactionState::kMostPlayers);
}

void Reaction::arm(Random& random) {
  s_.stage = Stage::Wait;
  s_.time = 0;
  wait_ = kLeastWait + random.unit() * kMoreWait;
}

void Reaction::push(double ago, Random& random) {
  switch (s_.stage) {
    case Stage::Setup:
      s_.player = 0;
      return arm(random);
    case Stage::Go:
    case Stage::Wait: {
      // A push from just before it turned green arrives once it is green.
      const double after = s_.time - ago;
      s_.ms[s_.player] = s_.stage == Stage::Wait || after <= 0 ? ReactionState::kTooSoon : std::min(ReactionState::kTooSoon - 1, roundHalfUp(after * 1000));
      s_.stage = Stage::Result;
      s_.time = 0;
      return;
    }
    case Stage::Result:
      if (s_.time < kReadResult) return;
      if (s_.player + 1 < s_.count) return s_.player++, arm(random);
      s_.stage = Stage::Ranking;
      s_.time = 0;
      return;
    case Stage::Ranking:
      if (s_.time < kReadResult) return;
      s_.player = 0;
      return arm(random);
  }
}

void Reaction::step(double dt) {
  s_.time += dt;
  // The lights turn green in the frame drawn now, so count from here.
  if (s_.stage == Stage::Wait && s_.time > wait_) s_.stage = Stage::Go, s_.time = 0;
}

std::vector<int> ReactionState::ranking() const {
  std::vector<int> order;
  for (int i = 0; i < count; i++) order.push_back(i);
  std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return ms[a] < ms[b]; });
  return order;
}

void drawReaction(Canvas& c, const ReactionState& s, float t) {
  const auto time = [](int ms) { return std::to_string(ms) + " MS"; };
  const Rgb color = kColors[s.player];
  const float k = static_cast<float>(s.time);
  if (s.stage == ReactionState::Stage::Ranking) {
    const auto order = s.ranking();
    const int best = s.ms[order[0]];
    const bool anyone = best < ReactionState::kTooSoon;
    const std::string title = !anyone ? "TOO SOON" : s.count > 1 ? "PLAYER " + std::to_string(order[0] + 1) + " WINS" : time(best);
    c.text(kMedium, title, 64, -1, anyone ? kColors[order[0]] : kRed, Align::Center);
    if (s.count == 1) {
      c.text(kSmall, best < 220 ? "QUICK HANDS!" : best < 320 ? "CLEAN TAKEOFF" : anyone ? "STILL BOARDING?" : "WAIT FOR GREEN", 64, 16, kWhite, Align::Center);
      return;
    }
    for (size_t i = 0; i < order.size(); i++) {
      const int x = i % 2 ? 68 : 4, y = 13 + static_cast<int>(i / 2) * 10, ms = s.ms[order[i]];
      c.text(kSmall, "P" + std::to_string(order[i] + 1), x, y, kColors[order[i]]);
      c.text(kSmall, ms < ReactionState::kTooSoon ? time(ms) : "EARLY", x + 15, y, kWhite);
    }
    return;
  }
  if (s.stage == ReactionState::Stage::Setup) {
    c.text(kMedium, s.count == 1 ? "1 PLAYER" : std::to_string(s.count) + " PLAYERS", 64, -1, kWhite, Align::Center);
    for (int i = 0; i < ReactionState::kMostPlayers; i++) disc(c, 43 + i * 14, 16, 3, i < s.count ? kColors[i] : Rgb(0x232b3d));
    c.text(kSmall, "CLICK TO START", 64, 24, wrap(t, 1.2f) < .8f ? kAmber : kGrey, Align::Center);
    return;
  }
  c.rect(0, 26, 128, 6, 0x1d2332);
  for (int x = 2; x < 128; x += 8) c.rect(x, 29, 4, 1, 0x8f9ab5);
  if (s.stage == ReactionState::Stage::Result) {
    const int ms = s.ms[s.player];
    const bool fair = ms < ReactionState::kTooSoon;
    c.text(kLarge, fair ? time(ms) : "TOO SOON", 64, -1, fair ? kWhite : kRed, Align::Center);
    const float x = 10 + k * k * 70;
    if (!fair) smallPlane(c, 10, 25, color);
    else if (x < 140) smallPlane(c, roundHalfUp(x), roundHalfUp(25 - std::max(0.f, k - .4f) * 14), color);
    return;
  }
  const bool go = s.stage == ReactionState::Stage::Go;
  const int lit = std::min(5, static_cast<int>(k / .45f));
  for (int i = 0; i < 5; i++) disc(c, 32 + i * 16, 12, 5, go ? kGreen : i < lit ? Rgb(0xff3b30) : Rgb(0x1c2233));
  smallPlane(c, 10, 25, color);
  if (s.count > 1) c.text(kSmall, "P" + std::to_string(s.player + 1), 0, 0, color);
  if (go) c.text(kSmall, "GO!", 128, 0, kGreen, Align::Right);
}
