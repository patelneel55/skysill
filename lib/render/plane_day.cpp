// Everywhere one aircraft goes in a day, as a line with its airports on it.
#include <algorithm>
#include <cmath>

#include "art.h"
#include "screens.h"

using namespace art;

namespace {
constexpr int kMostShown = 6;     // more do not fit
constexpr double kEachSeconds = 4;
constexpr int kLine = 20;

// Which leg is the one the person is on. -1 when it is not among them.
int legOf(const PlaneDay& day, const FlightView& v) {
  int best = -1;
  for (int i = 0; i < static_cast<int>(day.legs.size()); i++) {
    if (day.legs[i].from != v.origin || day.legs[i].to != v.dest) continue;
    // It may go the same way twice. Then it is the one nearest to where it is now.
    if (best < 0 || std::abs(v.dayPlace - i - .5) < std::abs(v.dayPlace - best - .5)) best = i;
  }
  return best;
}
}  // namespace

void drawDay(Canvas& c, const FlightView& v, double t) {
  if (!v.day || v.day->legs.empty()) return;
  const auto& legs = v.day->legs;
  const int all = static_cast<int>(legs.size()), count = std::min(all, kMostShown), mine = legOf(*v.day, v);
  const int current = std::min(all - 1, static_cast<int>(v.dayPlace));
  const bool flying = v.dayPlace < all && v.dayPlace > current;
  const int first = std::clamp(current - count / 2, 0, all - count);
  const int chosen = first + (current - first + static_cast<int>(t / kEachSeconds)) % count;

  double miles = 0;
  for (int i = 0; i < all; i++) miles += legs[i].miles * std::clamp(v.dayPlace - i, 0.0, 1.0);
  c.text(kSmall, v.day->registration, 0, 0, kWhite);
  c.text(kSmall, withCommas(miles) + " MI TODAY", 128, 0, kGrey, Align::Right);

  const auto at = [&](double place) { return 8 + static_cast<float>((place - first) * 112 / count); };
  for (int i = first; i < first + count; i++) {
    const float from = at(i), to = at(i + 1);
    for (float x = from + 3; x < to - 2; x++) {
      const bool on = i == chosen, flown = i + (x - from) / (to - from) < v.dayPlace;
      if (flown) c.px(x, kLine, on ? kAmber : Rgb(0xa8741a));
      else if (roundHalfUp(x - roundHalfUp(from)) % 3 == 0) c.px(x, kLine, on ? 0xaeb6c8 : 0x4a546e);
    }
  }
  for (int i = first; i <= first + count; i++) {
    const int x = roundHalfUp(at(i));
    const bool on = i == chosen || i == chosen + 1;
    disc(c, x, kLine, 1, i <= v.dayPlace ? (on ? kAmber : Rgb(0xa8741a)) : on ? kWhite : Rgb(0x4a546e));
    c.text(kSmall, i < all ? legs[i].from : legs[i - 1].to, std::clamp(x - 7, 0, 113), 11, on ? kWhite : Rgb(0x6b7690));
  }
  if (const double place = v.dayPlace; place >= first && place <= first + count) {
    const int x = roundHalfUp(at(place));
    c.rect(x - 4, kLine - 2, 9, 5, kBlack);
    smallPlane(c, x, kLine);
  }

  const PlaneLeg& l = legs[chosen];
  const bool isMine = chosen == mine;
  std::string says = l.landed ? "LANDED " + clockText(l.onMinute) : chosen == current && flying ? (chosen < mine ? "NOW FLYING TO " + l.to : "IN THE AIR NOW") : "LEAVES " + clockText(l.offMinute);
  if (isMine && std::fmod(t, kEachSeconds) > 2.4) says = v.person.empty() ? v.flightNo : v.person + "'S FLIGHT";
  c.text(kSmall, says, 0, 25, isMine ? kAmber : kBlue);
  const int late = std::abs(l.lateMin) <= 5 ? 0 : l.lateMin;
  c.text(kSmall, late > 0 ? std::to_string(late) + " LATE" : late < 0 ? std::to_string(-late) + " EARLY" : "ON TIME", 128, 25, late > 10 ? kAmber : kGreen, Align::Right);
}
