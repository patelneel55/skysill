#include "flights/follow.h"

#include "art.h"
#include "screens.h"

using namespace art;

namespace {
constexpr double kSayingSeconds = 1.3;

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
  going_ = false;
}

const OverheadPlane* FollowMode::chosen(const std::vector<OverheadPlane>& planes) const {
  return planes.empty() ? nullptr : &planes[picker_.find(planes)];
}

void FollowMode::hold(const ModeContext& in) {
  const OverheadPlane* p = chosen(in.planes);
  if (!p) return;
  if (p->callsign.empty()) return say("NO CALLSIGN", "CAN'T FOLLOW", false);
  const ModeHost::Tracked was = in.host.tracked(*p);
  if (was == ModeHost::Tracked::Picked) {
    in.host.stopFollowing(*p);
    return say("STOPPED", "FOLLOWING", false);
  }
  if (!in.host.follow(*p)) return say("TOO MANY FLIGHTS", "CAN'T FOLLOW", false);
  say(was == ModeHost::Tracked::Listed ? "ALREADY ADDED" : "FOLLOWING", p->name, true);
  going_ = true;
}

void FollowMode::say(const std::string& above, const std::string& main, bool good) {
  above_ = above, main_ = main, good_ = good;
  saying_ = kSayingSeconds;
}

void FollowMode::step(double dt, const ModeContext& in) {
  t_.step(dt);
  saying_ -= dt;
  picker_.settle(in.planes);
}

void FollowMode::draw(Canvas& c, const ModeContext& in) const {
  if (saying_ > 0) return drawSaying(c, above_, main_, good_, static_cast<float>(kSayingSeconds - saying_));
  const OverheadPlane* p = chosen(in.planes);
  const size_t at = p ? p - in.planes.data() : 0;
  drawOverhead(c, in.planes, at, in.radiusMi, t_.seconds(), in.planesKnown);
  if (!p) return;
  const ModeHost::Tracked tracked = in.host.tracked(*p);
  if (tracked != ModeHost::Tracked::No) c.text(kSmall, "ADDED", 128, 13, kGreen, Align::Right);
  else c.text(kSmall, std::to_string(at + 1) + "/" + std::to_string(in.planes.size()), 128, 13, kGrey, Align::Right);
  if (in.holding > 0) drawHoldToFollow(c, tracked == ModeHost::Tracked::Picked, in.holding);
}
