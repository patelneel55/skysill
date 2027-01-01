#include "games/routes.h"

#include "art.h"
#include "route_maps.h"
#include "screens.h"

using namespace art;

const RouteQuestion kRoutes[] = {
    {"JFK", "LHR", {"BOS-MAD", "IAD-CDG"}}, {"LAX", "SYD", {"SFO-SCL", "LAX-HNL"}}, {"JFK", "LAX", {"BOS-SEA", "ATL-SFO"}},
    {"CDG", "JNB", {"LHR-CAI", "MAD-LOS"}}, {"SFO", "HND", {"SFO-SYD", "LAX-HNL"}}, {"MIA", "GRU", {"JFK-LIM", "MIA-SCL"}},
    {"LHR", "SIN", {"FRA-DEL", "CDG-DXB"}}, {"SEA", "ANC", {"SFO-SEA", "LAX-ANC"}}, {"DXB", "SYD", {"DXB-SIN", "BOM-HND"}},
    {"ORD", "MIA", {"DTW-MSY", "DEN-IAH"}}, {"DEN", "LAS", {"SLC-SEA", "PHX-DFW"}}, {"LAX", "HNL", {"SFO-HND", "SEA-ANC"}},
    {"BOS", "KEF", {"JFK-DUB", "YYZ-LIS"}}, {"FRA", "NBO", {"LHR-CAI", "CDG-DSS"}}, {"MAD", "EZE", {"MAD-BOG", "CDG-LOS"}},
    {"ICN", "JFK", {"HND-LAX", "PEK-YVR"}}, {"DEL", "LHR", {"DXB-FRA", "BOM-NBO"}}, {"PER", "SYD", {"MEL-BNE", "ADL-DRW"}},
    {"AKL", "SCL", {"SYD-LAX", "GRU-JNB"}}, {"HEL", "HND", {"CPH-PEK", "FRA-BKK"}}, {"ATL", "JFK", {"MIA-BOS", "ORD-DCA"}},
    {"SEA", "SAN", {"DEN-LAX", "SFO-SLC"}}, {"LIS", "GRU", {"MAD-BOG", "LIS-ACC"}}, {"IST", "JFK", {"FCO-ORD", "CAI-LHR"}},
    {"SIN", "HND", {"BKK-ICN", "HKG-SYD"}}, {"CPT", "GRU", {"JNB-LHR", "LOS-MIA"}}, {"YVR", "YYZ", {"SEA-ATL", "YYC-YUL"}},
    {"LHR", "FCO", {"CDG-ATH", "AMS-BCN"}}, {"OSL", "MAD", {"CPH-DUB", "ARN-VIE"}}, {"DFW", "MEX", {"IAH-CUN", "PHX-GDL"}},
    {"JFK", "SJU", {"MIA-PUJ", "ATL-MBJ"}}, {"BOM", "SIN", {"DEL-DXB", "BKK-HKG"}}};
const int kRouteCount = sizeof kRoutes / sizeof *kRoutes;

namespace {
constexpr double kAnswerSeconds = 2.4;
constexpr int kAnswersY = 23;  // the map stays above this

std::string city(const char* code) {
  Airport a;
  std::string name = findAirport(code, a) ? a.city : code;
  for (char& c : name) {
    if (c >= 'a' && c <= 'z') c -= 32;
    if (static_cast<unsigned char>(c) >= 127) return code;  // the display has no accents
  }
  return name;
}
}  // namespace

void RoutesState::ask(int q, int place) {
  const RouteQuestion& r = kRoutes[q];
  question = q;
  for (int i = 0, wrong = 0; i < 3; i++) options[i] = i == place ? r.answer() : r.wrong[wrong++];
  chosen = 0;
  answered = -1;
  flying = 0;
  map = makeRouteMap(r.from, r.to, {11, 56, 7, false});
}

void RoutesMode::next(Random& random) {
  if (deck_.empty()) for (int i = 0; i < kRouteCount; i++) deck_.push_back(static_cast<uint8_t>(i));
  const size_t at = static_cast<size_t>(random.below(static_cast<int>(deck_.size())));
  const int question = deck_[at];
  deck_[at] = deck_.back();
  deck_.pop_back();
  s_.ask(question, random.below(3));
}

void RoutesMode::turn(int by, const ModeContext&) {
  if (s_.answered < 0) s_.chosen = wrapInt(s_.chosen + by, 3);
}

void RoutesMode::click(const ModeContext&) {
  if (s_.answered >= 0) return;
  s_.answered = 0;
  s_.streak = s_.right() ? s_.streak + 1 : 0;
}

void RoutesMode::step(double dt, const ModeContext& in) {
  s_.flying += dt;
  if (s_.answered >= 0 && (s_.answered += dt) > kAnswerSeconds) next(in.random);
}

void drawRoutes(Canvas& c, const RoutesState& s) {
  if (!s.map) return;
  const RouteMap& map = *s.map;
  for (int y = 0; y < kAnswersY; y++) for (int x = 0; x < 128; x++) if (map.border(x, y)) c.px(x, y, 0x33507a);
  const float flown = wrap(static_cast<float>(s.flying) * .22f, 1.25f);  // waits a moment at the end
  for (int i = 0; i <= 60; i++) {
    const MapPoint p = map.at(i / 60.0);
    if (i / 60.f <= flown) c.px(p.x, p.y, kAmber);
    else if (i % 3 == 0) c.px(p.x, p.y, kGrey);
  }
  static const int around[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  for (const double end : {0.0, 1.0}) {
    const MapPoint p = map.at(end);
    c.px(p.x, p.y, kWhite);
    for (const auto& a : around) c.px(p.x + a[0], p.y + a[1], kAmber);
  }
  const MapPoint p = map.at(std::min(1.f, flown));
  smallPlane(c, roundHalfUp(p.x), roundHalfUp(p.y), kWhite);

  c.rect(0, kAnswersY, 128, 9, kBlack);
  if (s.answered >= 0) {
    const RouteQuestion& r = kRoutes[s.question];
    const std::string names = city(r.from) + " - " + city(r.to);
    c.text(kSmall, Canvas::textWidth(kSmall, names) > 126 ? r.answer() : names, 64, 24, s.right() ? kGreen : kRed, Align::Center);
  } else {
    int x = 2;
    for (int i = 0; i < 3; i++) x = choice(c, s.options[i], x, 24, i == s.chosen) + 3;
  }
  if (s.streak > 1) {
    const std::string text = "STREAK " + std::to_string(s.streak);
    c.rect(127 - Canvas::textWidth(kSmall, text), 0, Canvas::textWidth(kSmall, text) + 1, 8, kBlack);
    c.text(kSmall, text, 128, 0, kGreen, Align::Right);
  }
}
