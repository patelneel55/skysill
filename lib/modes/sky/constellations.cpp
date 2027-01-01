#include "sky/constellations.h"

#include <algorithm>

#include "art.h"
#include "geo.h"

using namespace art;

// Right ascension and declination of each star, in degrees.
const std::vector<Constellation> kConstellations = {
    {"ORION", {{88.79, 7.41}, {78.63, -8.2}, {81.28, 6.35}, {83, -0.3}, {84.05, -1.2}, {85.19, -1.94}, {86.94, -9.67}, {83.78, 9.93}}, {{0, 2}, {2, 3},
     {3, 4}, {4, 5}, {5, 0}, {3, 1}, {5, 6}, {7, 0}, {7, 2}, {1, 6}}},
    {"BIG DIPPER", {{165.93, 61.75}, {165.46, 56.38}, {178.46, 53.69}, {183.86, 57.03}, {193.51, 55.96}, {200.98, 54.93}, {206.89, 49.31}}, {{0, 1}, {1,
     2}, {2, 3}, {3, 0}, {3, 4}, {4, 5}, {5, 6}}},
    {"CASSIOPEIA", {{2.29, 59.15}, {10.13, 56.54}, {14.18, 60.72}, {21.45, 60.24}, {28.6, 63.67}}, {{0, 1}, {1, 2}, {2, 3}, {3, 4}}},
    {"GEMINI", {{113.65, 31.89}, {116.33, 28.03}, {100.98, 25.13}, {95.74, 22.51}, {99.43, 16.4}, {110.03, 21.98}, {106.03, 20.57}}, {{0, 2}, {2, 3}, {1,
     5}, {5, 6}, {6, 4}, {0, 1}}},
    {"TAURUS", {{68.98, 16.51}, {65.73, 17.54}, {64.95, 15.63}, {67.15, 19.18}, {81.57, 28.61}, {84.41, 21.14}, {60.17, 12.49}}, {{0, 2}, {2, 1}, {1, 3},
     {3, 4}, {0, 5}, {2, 6}}},
    {"LEO", {{152.09, 11.97}, {151.83, 16.76}, {154.99, 19.84}, {154.17, 23.42}, {148.19, 26.01}, {146.46, 23.77}, {168.53, 20.52}, {177.26, 14.57},
     {168.56, 15.43}}, {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}, {2, 6}, {6, 7}, {7, 8}, {8, 0}, {6, 8}}},
    {"CYGNUS", {{310.36, 45.28}, {305.56, 40.26}, {292.68, 27.96}, {311.55, 33.97}, {296.24, 45.13}, {299.08, 35.08}}, {{0, 1}, {1, 5}, {5, 2}, {3, 1},
     {1, 4}}},
    {"LYRA", {{279.23, 38.78}, {281.19, 37.61}, {283.63, 36.9}, {284.74, 32.69}, {282.52, 33.36}}, {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 1}}},
    {"SCORPIUS", {{247.35, -26.43}, {245.3, -25.59}, {240.08, -22.62}, {241.36, -19.81}, {239.71, -26.11}, {248.97, -28.22}, {252.54, -34.29}, {252.97,
     -38.05}, {253.65, -42.36}, {258.04, -43.24}, {264.33, -43}, {265.62, -39.03}, {263.4, -37.1}}, {{0, 1}, {1, 2}, {2, 3}, {2, 4}, {0, 5}, {5, 6}, {6,
     7}, {7, 8}, {8, 9}, {9, 10}, {10, 11}, {11, 12}}}};

namespace {
constexpr double kLowest = 15;  // degrees above the horizon
}

Spot middleOf(const Constellation& k) {
  double x = 0, y = 0, z = 0;
  for (const Spot& s : k.stars) {
    x += std::cos(s.dec * kRad) * std::cos(s.ra * kRad), y += std::cos(s.dec * kRad) * std::sin(s.ra * kRad), z += std::sin(s.dec * kRad);
  }
  return {std::fmod(std::atan2(y, x) / kRad + 360, 360), std::atan2(z, std::hypot(x, y)) / kRad};
}

size_t ConstellationsMode::at() const {
  for (size_t i = 0; i < found_.size(); i++) if (found_[i].which == which_) return i;
  return 0;
}

void ConstellationsMode::turn(int by, const ModeContext&) {
  if (found_.empty()) return;
  which_ = found_[wrapInt(static_cast<int>(at()) + by, static_cast<int>(found_.size()))].which;
  drawn_ = 0;
}

void ConstellationsMode::step(double dt, const ModeContext& in) {
  t_.step(dt);
  drawn_ += dt;
  if (foundAt_ && std::abs(in.now - foundAt_) < 300) return;
  foundAt_ = in.now;
  found_.clear();
  for (int i = 0; i < static_cast<int>(kConstellations.size()); i++)
    if (const Viewing v = nextViewing(in.home, middleOf(kConstellations[i]), in.now, kLowest); v.any) found_.push_back({i, v});
  std::stable_sort(found_.begin(), found_.end(), [](const Found& a, const Found& b) {
    return a.viewing.from != b.viewing.from ? a.viewing.from < b.viewing.from : a.viewing.first.up > b.viewing.first.up;
  });
  if (!found_.empty()) which_ = found_[at()].which;
}

void ConstellationsMode::draw(Canvas& c, const ModeContext& in) const {
  if (found_.empty()) {
    stars(c, t_, .7f, 31, 40);
    return outlined(c, kSmall, foundAt_ ? "NONE UP TONIGHT" : "ONE MOMENT", 64, 12, kGrey, Align::Center);
  }
  const Found& f = found_[at()];
  drawConstellation(c, f.which, f.viewing, in.minuteAt(f.viewing.from), lines_ ? static_cast<float>(drawn_) : -1, t_);
}

void drawConstellation(Canvas& c, int which, const Viewing& v, int minute, float drawn, float t) {
  const Constellation& k = kConstellations[which];
  const Spot m = middleOf(k);
  // Flat, as seen from inside: east is on the left.
  std::vector<Point> p;
  Point low = {1e9f, 1e9f}, high = {-1e9f, -1e9f};
  for (const Spot& s : k.stars) {
    const double across = std::fmod(m.ra - s.ra + 540, 360) - 180;
    p.push_back({static_cast<float>(across * std::cos(s.dec * kRad)), static_cast<float>(m.dec - s.dec)});
    low = {std::min(low.x, p.back().x), std::min(low.y, p.back().y)}, high = {std::max(high.x, p.back().x), std::max(high.y, p.back().y)};
  }
  const float size = std::min(50 / (high.x - low.x), 27 / (high.y - low.y));
  for (Point& q : p) q = {27 - (high.x + low.x) / 2 * size + q.x * size, 15.5f - (high.y + low.y) / 2 * size + q.y * size};

  for (int i = 0; i < 26; i++) c.px(scatter(i + which * 7) * 56, scatter(i + 44 + which) * 32, i % 3 ? 0x1a2238 : 0x2c3650);
  for (size_t i = 0; i < k.lines.size(); i++) {
    const Point &a = p[k.lines[i].first], &b = p[k.lines[i].second];
    const float part = std::min(1.f, drawn * 3 - static_cast<float>(i) * .45f);
    if (part > 0) line(c, a.x, a.y, a.x + (b.x - a.x) * part, a.y + (b.y - a.y) * part, 0x31558f);
  }
  for (size_t i = 0; i < p.size(); i++) {
    c.px(p[i].x, p[i].y, kWhite);
    if (std::sin(t * 3 + static_cast<float>(i) * 1.7f) <= -.6f) continue;
    for (const auto& d : {Point{1, 0}, Point{-1, 0}, Point{0, 1}, Point{0, -1}}) c.blend(roundHalfUp(p[i].x + d.x), roundHalfUp(p[i].y + d.y), 0xbcd0ff, .32f);
  }
  c.rect(58, 0, 70, 32, kBlack);
  c.text(kSmall, k.name, 60, 1, kWhite);
  c.text(kSmall, v.now ? "UP NOW" : "UP AT " + clockText(minute), 60, 13, v.now ? kGreen : kAmber);
  c.text(kSmall, std::string(compassName(v.first.toward)) + " " + heightName(v.first.up), 60, 24, kBlue);
}
