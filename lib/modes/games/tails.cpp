#include "games/tails.h"

#include "art.h"

using namespace art;

const Airline kAirlines[] = {
    {"DELTA", 0xe0344a, 0x2447a8, 0xff8a94},     {"KLM", 0x2aa7ff, 0xffffff, 0x1466c8},
    {"SOUTHWEST", 0x2f55ff, 0xff3a3a, 0xffc020}, {"LUFTHANSA", 0x1f3aa0, 0xffb020, 0xffb020},
    {"FEDEX", 0x7a35e8, 0x7a35e8, 0xff7a1a},     {"UNITED", 0x1f4fd8, 0x6db7ff, 0xffffff},
    {"EMIRATES", 0xe8edf6, 0xe02020, 0x10a050},  {"QANTAS", 0xe02020, 0xe02020, 0xffffff},
    {"UPS", 0x7a4a20, 0x7a4a20, 0xffb020}};
const int kAirlineCount = sizeof kAirlines / sizeof *kAirlines;

namespace {
constexpr double kAnswerSeconds = 1.7;
constexpr int kSteps = 24;

struct Point { float x, y; };
using Curve = std::array<Point, kSteps + 1>;

Curve curve(Point a, Point b, Point d) {  // from a to d, and b only pulls it
  Curve out;
  for (int i = 0; i <= kSteps; i++) {
    const float f = static_cast<float>(i) / kSteps, g = 1 - f;
    out[i] = {g * g * a.x + 2 * g * f * b.x + f * f * d.x, g * g * a.y + 2 * g * f * b.y + f * f * d.y};
  }
  return out;
}
bool near(Point p, const Curve& line, float within) {
  for (const Point& q : line) if ((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y) < within * within) return true;
  return false;
}
}  // namespace

// 32 x 32, in a 40 x 40 design. Each pixel averages nine points for soft edges.
TailPicture paintTail(const Airline& a) {
  const Rgb body = a.body, wide = a.wide, narrow = a.narrow;
  static const Curve low = curve({4, 42}, {26, 38}, {42, 23}), high = curve({0, 33}, {22, 30}, {40, 12});
  TailPicture out{};
  for (int y = 0; y < 32; y++)
    for (int x = 0; x < 32; x++) {
      int sum[3] = {};
      for (int k = 0; k < 9; k++) {
        const Point p = {(x + (k % 3 + .5f) / 3) * 1.25f, (y + (k / 3 + .5f) / 3) * 1.25f};
        const float down = (p.y - 3) / 34;
        if (down < 0 || down > 1 || p.x < 20 - 17 * down || p.x > 34 + 3 * down) continue;
        const Rgb& hit = near(p, low, 2.5f) ? narrow : near(p, high, 4) ? wide : body;
        sum[0] += hit.r, sum[1] += hit.g, sum[2] += hit.b;
      }
      for (int i = 0; i < 3; i++) out[(y * 32 + x) * 3 + i] = static_cast<uint8_t>(sum[i] / 9.f + .5f);
    }
  return out;
}

void TailsMode::ask(Random& random) {
  int next = random.below(kAirlineCount);
  if (next == s_.question) next = (next + 1) % kAirlineCount;
  s_.question = next;
  s_.chosen = 0;
  s_.answered = -1;
  const int place = random.below(3);
  for (int i = 0; i < 3; i++) {
    int pick = next;
    while (i != place && (pick == next || (i > 0 && pick == s_.options[0]) || (i > 1 && pick == s_.options[1]))) pick = random.below(kAirlineCount);
    s_.options[i] = pick;
  }
  tail_ = paintTail(kAirlines[next]);
}

void TailsMode::turn(int by, const ModeContext&) {
  if (s_.answered < 0) s_.chosen = wrapInt(s_.chosen + by, 3);
}

void TailsMode::click(const ModeContext&) {
  if (s_.answered >= 0) return;
  s_.answered = 0;
  s_.streak = s_.right() ? s_.streak + 1 : 0;
}

void TailsMode::step(double dt, const ModeContext& in) {
  if (s_.answered >= 0 && (s_.answered += dt) > kAnswerSeconds) ask(in.random);
}

void drawTails(Canvas& c, const TailsState& s, const TailPicture& tail) {
  for (int i = 0; i < 32 * 32; i++) c.px(i % 32, i / 32, Rgb(tail[i * 3] << 16 | tail[i * 3 + 1] << 8 | tail[i * 3 + 2]));
  const bool over = s.answered >= 0;
  for (int i = 0; i < 3; i++) {
    const bool correct = s.options[i] == s.question;
    choice(c, kAirlines[s.options[i]].name, 42, 1 + i * 8, i == s.chosen || (over && correct), !over ? kAmber : correct ? kGreen : kRed);
  }
  c.text(kSmall, "STREAK " + std::to_string(s.streak), 128, 25, kBlue, Align::Right);
  if (over) c.text(kSmall, s.right() ? "YES!" : "NOPE", 42, 25, s.right() ? kGreen : kRed);
}
