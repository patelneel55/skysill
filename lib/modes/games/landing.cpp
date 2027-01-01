#include "games/landing.h"

#include "art.h"

using namespace art;

float Landing::path(float x) { return 4 + std::clamp((x - 14) / 82, 0.f, 1.f) * 24; }

void Landing::steer(int by) { wantY = std::clamp(wantY - by * 1.6f, 0.f, 29.f); }

void Landing::step(float dt) {
  if (stage != Stage::Flying || dt <= 0) return;
  x += dt * 11;
  const float was = y;
  y += (wantY - y) * std::min(1.f, dt * 7);
  // How fast it is coming down, in rows a second, averaged over about 0.3 s.
  sink += ((y - was) / dt - sink) * std::min(1.f, dt * 3.3f);
  off += std::abs(y - path(x));
  samples++;
  if (y >= 27.4f) {
    stage = Stage::Over;
    if (x < 88) {
      result = "TOO LOW", detail = "SHORT OF THE RUNWAY";
      return;
    }
    score = std::clamp(roundHalfUp(100 - off / samples * 14 - std::max(0.f, sink - 3) * 4), 5, 100);
    result = score > 88 ? "BUTTER!" : score > 65 ? "NICE LANDING" : "FIRM LANDING";
    detail = "SCORE " + std::to_string(score);
  } else if (x > 124) {
    stage = Stage::Over;
    result = "GO AROUND", detail = "MISSED THE RUNWAY";
  }
}

void LandingMode::click(const ModeContext&) {
  if (game_.stage == Landing::Stage::Flying) return;
  game_ = {};
  game_.stage = Landing::Stage::Flying;
}

void LandingMode::step(double dt, const ModeContext&) {
  t_ += dt;
  game_.step(static_cast<float>(dt));
}

void drawLanding(Canvas& c, const Landing& s, float t) {
  for (int i = 0; i < 16; i++) c.px(scatter(i) * 128, scatter(i + 20) * 20, kDim);
  for (int x = 0; x < 86; x++) c.rect(x, 30 - roundHalfUp(scatter(x >> 2) * 1.6f), 1, 3, 0x17452d);
  c.rect(86, 29, 42, 3, 0x30384c);
  for (int x = 88; x < 128; x += 6) c.rect(x, 30, 3, 1, kWhite);
  for (int x = 86; x < 128; x += 5) c.px(x, 28, (roundHalfUp(t * 4) + x) % 3 ? Rgb(0x5a4510) : kAmber);
  if (s.stage == Landing::Stage::Over) {
    c.rect(12, 3, 104, 21, kBlack);
    c.text(kMedium, s.result, 64, 2, s.score ? kGreen : kAmber, Align::Center);
    c.text(kSmall, s.detail, 64, 15, kWhite, Align::Center);
    return;
  }
  for (int x = 14; x < 98; x += 4) c.px(x, Landing::path(static_cast<float>(x)), kBlue);
  if (s.stage == Landing::Stage::Ready) c.text(kMedium, "CLICK TO FLY", 76, 1, wrap(t, 1.2f) < .8f ? kWhite : kGrey, Align::Center);
  else c.text(kSmall, std::to_string(std::max(0, roundHalfUp((28 - s.y) * 40))) + "FT", 128, 0, kAmber, Align::Right);
  bigPlane(c, roundHalfUp(s.x) + 2, roundHalfUp(s.y), kWhite);
}
