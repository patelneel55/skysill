#include "flights/follow.h"

#include "art.h"
#include "screens.h"

using namespace art;

namespace {
constexpr double kSayingSeconds = 1.3;

void drawHolding(Canvas& c, bool stop, double fraction) {
  const int x = stop ? 28 : 36;
  c.rect(x - 1, 22, 130 - x, 10, kBlack);
  c.text(kSmall, stop ? "HOLD TO STOP" : "HOLD TO FOLLOW", x, 22, kWhite);
  bar(c, x, 30, (128 - x) * std::min(1.f, static_cast<float>(fraction)), 2, stop ? kRed : kGreen);
}

void drawSaying(Canvas& c, const std::string& above, const std::string& main, bool good, float t) {
  for (int i = 0; i < 30; i++) {
    const float a = i / 30.f * kTurn, r = t * 60;
    c.px(64 + std::cos(a) * r, 15 + std::sin(a) * r * .4f, good ? kGreen : kGrey);
  }
  const int half = std::max(34, std::max(Canvas::textWidth(kSmall, above), Canvas::textWidth(kMedium, main)) / 2 + 2);
  c.rect(64 - half, 2, half * 2, 24, kBlack);
  c.text(kSmall, above, 64, 3, good ? kGreen : kGrey, Align::Center);
  c.text(kMedium, main, 64, 12, kWhite, Align::Center);
}
}  // namespace

void FollowMode::open(int, const ModeContext&) {
  t_.restart();
  saying_ = 0;
  fact_ = 0;
}

// Follows the plane, not its place in the list. When it leaves, the next takes over.
const OverheadPlane* FollowMode::chosen(const std::vector<OverheadPlane>& planes) const {
  if (planes.empty()) return nullptr;
  for (const auto& p : planes) if (p.name == plane_) return &p;
  return &planes[index_ % planes.size()];
}

void FollowMode::turn(int by, const ModeContext& in) {
  if (in.followed) {
    fact_ = wrapInt(static_cast<int>(fact_) + by, static_cast<int>(in.followed->facts().size()));
  } else if (const OverheadPlane* p = chosen(in.planes)) {
    index_ = wrapInt(static_cast<int>(p - in.planes.data()) + by, static_cast<int>(in.planes.size()));
    plane_ = in.planes[index_].name;
  }
}

void FollowMode::hold(const ModeContext& in) {
  if (in.followed) {
    in.host.stopFollowing();
    return say("STOPPED", "FOLLOWING", false);
  }
  const OverheadPlane* p = chosen(in.planes);
  if (!p) return;
  if (p->callsign.empty()) return say("NO CALLSIGN", "CAN'T FOLLOW", false);
  say("FOLLOWING", p->name, true);
  in.host.follow(*p);
}

void FollowMode::say(const std::string& above, const std::string& main, bool good) {
  above_ = above, main_ = main, good_ = good;
  saying_ = kSayingSeconds;
  fact_ = 0;
}

void FollowMode::step(double dt, const ModeContext& in) {
  t_.step(dt);
  saying_ -= dt;
  if (const OverheadPlane* p = chosen(in.planes)) index_ = p - in.planes.data();
}

void FollowMode::draw(Canvas& c, const ModeContext& in) const {
  if (saying_ > 0) return drawSaying(c, above_, main_, good_, static_cast<float>(kSayingSeconds - saying_));
  if (in.followed) {
    drawFollowing(c, *in.followed, fact_);
  } else {
    const OverheadPlane* p = chosen(in.planes);
    const size_t at = p ? p - in.planes.data() : 0;
    drawOverhead(c, in.planes, at, in.radiusMi, t_.seconds(), in.planesKnown);
    if (!p) return;
    c.text(kSmall, std::to_string(at + 1) + "/" + std::to_string(in.planes.size()), 128, 13, kGrey, Align::Right);
  }
  if (in.holding > 0) drawHolding(c, in.followed, in.holding);
}
