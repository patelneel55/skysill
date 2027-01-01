#include "games/tower.h"

#include "art.h"

using namespace art;

namespace {
const char* const kNames[] = {"DL42", "UA88", "B617", "AA9", "WN31", "FX5", "BA11", "AF6", "LH40", "EK2"};
constexpr float kReadResult = .8f;  // seconds
constexpr int kNameCount = sizeof kNames / sizeof *kNames;
float distance(float ax, float ay, float bx, float by) { return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }
}  // namespace

const TowerPlane* TowerState::choice() const {
  return chosen < planes.size() && planes[chosen].leg == TowerPlane::Leg::Circling ? &planes[chosen] : nullptr;
}

void Tower::place(float angle, bool outer, float& x, float& y) {
  x = 38 + std::cos(angle) * (outer ? 34 : 20);
  y = 15.5f + std::sin(angle) * (outer ? 13.5f : 7);
}

void Tower::arrive(Random& random, float angle, float fuel) {
  TowerPlane p;
  p.name = kNames[count_ % kNameCount];
  p.angle = angle;
  p.outer = random.below(2);
  p.fuel = fuel;
  p.range = std::max(rules_.leastFuel, rules_.fuel - time_ * rules_.thirstier);
  p.speed = count_ % 4 == 3 ? 9 : 13;  // a slow one now and then
  place(p.angle, p.outer, p.x, p.y);
  p.heading = angle + kPi / 2;
  s_.planes.push_back(p);
  count_++;
}

void Tower::start(Random& random) {
  if (s_.stage == TowerState::Stage::Over && over_ < kReadResult) return;  // still clearing planes when it ended
  *this = Tower(rules_);
  s_.stage = TowerState::Stage::Playing;
  next_ = 3;
  arrive(random, .4f, .75f + random.unit() * .25f);
  arrive(random, 3.4f, .75f + random.unit() * .25f);
}

void Tower::end(const char* reason, const std::string& who) {
  s_.stage = TowerState::Stage::Over;
  s_.reason = reason, s_.who = who;
}

void Tower::choose(int by) {
  const int n = static_cast<int>(s_.planes.size());
  for (int i = 1; i <= n && playing(); i++) {
    const int at = wrapInt(static_cast<int>(s_.chosen) + by * i, n);
    if (s_.planes[at].leg != TowerPlane::Leg::Circling) continue;
    s_.chosen = at;
    return;
  }
}

void Tower::clear() {
  if (!playing() || !s_.choice()) return;
  s_.planes[s_.chosen].leg = TowerPlane::Leg::Joining;
  choose(1);
}

void Tower::step(float dt, Random& random) {
  if (s_.stage == TowerState::Stage::Over) over_ += dt;
  if (!playing() || dt <= 0) return;
  time_ += dt;
  if ((next_ -= dt) <= 0 && s_.planes.size() < rules_.most) {
    arrive(random, random.unit() * kTurn, 1);
    next_ = std::max(rules_.least, rules_.every - time_ * rules_.faster);
  }
  for (auto& p : s_.planes) {
    if (p.leg == TowerPlane::Leg::Circling) {
      p.angle = wrap(p.angle + dt * p.speed / (p.outer ? 26 : 15), 2 * kPi);
      float x, y;
      place(p.angle, p.outer, x, y);
      p.heading = std::atan2(y - p.y, x - p.x);
      p.x = x, p.y = y;
      if ((p.fuel -= dt / p.range) <= 0) return end("OUT OF FUEL", p.name);
      continue;
    }
    const bool joining = p.leg == TowerPlane::Leg::Joining;
    const float toX = joining ? kJoinX : kRunwayEnd + 1;
    const float go = p.speed * (p.x > 104 ? .75f : 1) * dt, left = distance(p.x, p.y, toX, kRunwayY);
    p.heading = std::atan2(kRunwayY - p.y, toX - p.x);
    p.x += std::cos(p.heading) * std::min(go, left);
    p.y += std::sin(p.heading) * std::min(go, left);
    if (joining && left - go < 1) p.leg = TowerPlane::Leg::Final;
    if (p.x >= kRunwayEnd) p.down = true, s_.landed++;
  }
  for (size_t i = 0; i < s_.planes.size(); i++)
    for (size_t j = i + 1; j < s_.planes.size(); j++) {
      const TowerPlane &a = s_.planes[i], &b = s_.planes[j];
      if (a.leg == TowerPlane::Leg::Circling || b.leg == TowerPlane::Leg::Circling || a.down || b.down) continue;
      if (distance(a.x, a.y, b.x, b.y) < rules_.tooClose) return end("TOO CLOSE!", std::string(a.name) + " AND " + b.name);
    }
  for (size_t i = s_.planes.size(); i-- > 0;) {
    if (!s_.planes[i].down) continue;
    s_.planes.erase(s_.planes.begin() + static_cast<long>(i));
    if (s_.chosen > i) s_.chosen--;
  }
  if (s_.chosen >= s_.planes.size()) s_.chosen = 0;
  if (!s_.choice()) choose(1);
}

void TowerMode::click(const ModeContext& in) {
  if (game_.playing()) game_.clear();
  else game_.start(in.random);
}

void TowerMode::step(double dt, const ModeContext& in) {
  t_ += dt;
  game_.step(static_cast<float>(dt), in.random);
}

void drawTower(Canvas& c, const TowerState& s, float t) {
  if (s.stage == TowerState::Stage::Over) {
    c.text(kMedium, s.reason, 64, -1, kRed, Align::Center);
    c.text(kSmall, s.who, 64, 12, kWhite, Align::Center);
    c.text(kSmall, std::to_string(s.landed) + " LANDED", 64, 23, kGreen, Align::Center);
    return;
  }
  for (const bool outer : {false, true})
    for (int i = 0; i < 48; i++) {
      float x, y;
      Tower::place(i / 48.f * kTurn, outer, x, y);
      c.px(x, y, 0x16233f);
    }
  for (int x = 80; x < 98; x += 3) c.px(x, 16, static_cast<int>(std::floor(t * 10 - x / 3.f)) % 6 ? Rgb(0x5a4510) : kAmber);  // lights that run to the runway
  c.rect(98, 14, 30, 5, 0x2b3347);
  for (int x = 101; x < 127; x += 5) c.rect(x, 16, 3, 1, kWhite);

  for (size_t i = 0; i < s.planes.size(); i++) {
    const TowerPlane& p = s.planes[i];
    const bool circling = p.leg == TowerPlane::Leg::Circling;
    const Rgb color = !circling ? kGreen : p.fuel < .25f ? (wrap(t, .4f) < .2f ? kRed : Rgb(0x5a1a1a)) : p.fuel < .5f ? kAmber : kBlue;
    const float a = std::cos(p.heading), b = std::sin(p.heading);
    c.px(p.x - a, p.y - b, color);
    c.px(p.x - a * 2, p.y - b * 2, color);
    c.px(p.x - b * 1.4f, p.y + a * 1.4f, color);
    c.px(p.x + b * 1.4f, p.y - a * 1.4f, color);
    c.px(p.x, p.y, color);
    c.px(p.x + a, p.y + b, kWhite);
    if (i != s.chosen || !circling) continue;
    for (const int x : {-4, 4})
      for (const int y : {-4, 4}) {
        c.px(p.x + x, p.y + y, kWhite);
        c.px(p.x + x - (x < 0 ? -1 : 1), p.y + y, kWhite);
        c.px(p.x + x, p.y + y - (y < 0 ? -1 : 1), kWhite);
      }
  }
  if (s.stage == TowerState::Stage::Ready) {
    c.rect(4, 9, 82, 14, kBlack);
    c.text(kMedium, "CLICK TO PLAY", 6, 9, wrap(t, 1.2f) < .8f ? kWhite : kGrey);
    return;
  }
  c.text(kSmall, std::to_string(s.landed) + " DOWN", 128, 0, kGreen, Align::Right);
  if (!s.choice()) return;
  const TowerPlane& p = *s.choice();
  c.text(kSmall, p.name, 128, 22, kWhite, Align::Right);
  c.rect(108, 30, 20, 2, kFaint);
  bar(c, 108, 30, 20 * p.fuel, 2, p.fuel < .25f ? kRed : p.fuel < .5f ? kAmber : kGreen);
}
