#include "orbit.h"

#include <algorithm>
#include <cmath>

#include "geo.h"

namespace {
constexpr double kTurn = 2 * 3.14159265358979323846;
constexpr double kEarthKm = 6378.135, kXke = .0743669161331734, kJ2 = .001082616, kJ3 = -.00000253881, kJ4 = -.00000165597;
constexpr double kJ3J2 = kJ3 / kJ2;
constexpr double kLowest = 10, kDark = -6;  // degrees: above the roofs, and the sun when the first stars show

double cube(double v) { return v * v * v; }
double square(double v) { return v * v; }
}  // namespace

// The names are those of the paper, to make it possible to compare.
Satellite::Satellite(const Orbit& o)
    : epoch_(o.epoch), M_(o.along * kRad), w_(o.nearest * kRad), node_(o.node * kRad), e_(o.oval), i_(o.tilt * kRad), n_(std::max(o.turnsPerDay, 6.5) * kTurn / 1440), bstar_(o.drag) {
  cosI_ = std::cos(i_), sinI_ = std::sin(i_);
  const double c2 = square(cosI_), c4 = square(c2), omeosq = 1 - square(e_), rteosq = std::sqrt(omeosq);
  con41_ = 3 * c2 - 1, x1mth2_ = 1 - c2, x7thm1_ = 7 * c2 - 1;
  const double con42 = 1 - 5 * c2;

  const double ak = std::pow(kXke / n_, 2 / 3.0), d1 = .75 * kJ2 * con41_ / (rteosq * omeosq);
  double del = d1 / square(ak);
  const double adel = ak * (1 - square(del) - del * (1 / 3.0 + 134 * square(del) / 81));
  n_ /= 1 + d1 / square(adel);

  const double ao = std::pow(kXke / n_, 2 / 3.0), po = ao * omeosq, pinvsq = 1 / square(po), perigee = (ao * (1 - e_) - 1) * kEarthKm;
  double s = 78;
  if (perigee < 156) s = perigee < 98 ? 20 : perigee - 78;
  const double qzms24 = square(square((120 - s) / kEarthKm));
  s = s / kEarthKm + 1;
  const double tsi = 1 / (ao - s);
  eta_ = ao * e_ * tsi;
  const double etasq = square(eta_), eeta = e_ * eta_, psisq = std::abs(1 - etasq), coef = qzms24 * square(square(tsi)), coef1 = coef / std::pow(psisq, 3.5);
  const double cc2 = coef1 * n_ * (ao * (1 + 1.5 * etasq + eeta * (4 + etasq)) + .375 * kJ2 * tsi / psisq * con41_ * (8 + 3 * etasq * (8 + etasq)));
  cc1_ = bstar_ * cc2;
  const double cc3 = e_ > 1e-4 ? -2 * coef * tsi * kJ3J2 * n_ * sinI_ / e_ : 0;
  cc4_ = 2 * n_ * coef1 * ao * omeosq *
         (eta_ * (2 + .5 * etasq) + e_ * (.5 + 2 * etasq) -
          kJ2 * tsi / (ao * psisq) * (-3 * con41_ * (1 - 2 * eeta + etasq * (1.5 - .5 * eeta)) + .75 * x1mth2_ * (2 * etasq - eeta * (1 + etasq)) * std::cos(2 * w_)));
  cc5_ = 2 * coef1 * ao * omeosq * (1 + 2.75 * (etasq + eeta) + eeta * etasq);

  const double t1 = 1.5 * kJ2 * pinvsq * n_, t2 = .5 * t1 * kJ2 * pinvsq, t3 = -.46875 * kJ4 * square(pinvsq) * n_, xhdot1 = -t1 * cosI_;
  mdot_ = n_ + .5 * t1 * rteosq * con41_ + .0625 * t2 * rteosq * (13 - 78 * c2 + 137 * c4);
  wdot_ = -.5 * t1 * con42 + .0625 * t2 * (7 - 114 * c2 + 395 * c4) + t3 * (3 - 36 * c2 + 49 * c4);
  nodeDot_ = xhdot1 + (.5 * t2 * (4 - 19 * c2) + 2 * t3 * (3 - 7 * c2)) * cosI_;
  omgcof_ = bstar_ * cc3 * std::cos(w_);
  xmcof_ = e_ > 1e-4 ? -2 / 3.0 * coef * bstar_ / eeta : 0;
  nodecf_ = 3.5 * omeosq * xhdot1 * cc1_;
  xlcof_ = -.25 * kJ3J2 * sinI_ * (3 + 5 * cosI_) / (1 + cosI_);
  aycof_ = -.5 * kJ3J2 * sinI_;
  delmo_ = cube(1 + eta_ * std::cos(M_));
  sinM_ = std::sin(M_);

  const double c1sq = square(cc1_);
  d2_ = 4 * ao * tsi * c1sq;
  const double temp = d2_ * tsi * cc1_ / 3;
  d3_ = (17 * ao + s) * temp;
  d4_ = .5 * temp * ao * tsi * (221 * ao + 31 * s) * cc1_;
  t2_ = 1.5 * cc1_;
  t3_ = d2_ + 2 * c1sq;
  t4_ = .25 * (3 * d3_ + cc1_ * (12 * d2_ + 10 * c1sq));
  t5_ = .2 * (3 * d4_ + 12 * cc1_ * d3_ + 6 * square(d2_) + 15 * c1sq * (2 * d2_ + c1sq));
}

Satellite::Position Satellite::at(double utc) const {
  const double t = (utc - epoch_) / 60, tt = t * t;
  const double xmdf = M_ + mdot_ * t, wdf = w_ + wdot_ * t, node = node_ + nodeDot_ * t + nodecf_ * tt;
  const double shift = omgcof_ * t + xmcof_ * (cube(1 + eta_ * std::cos(xmdf)) - delmo_);
  const double mm = xmdf + shift, w = wdf - shift;
  const double tempa = 1 - cc1_ * t - d2_ * tt - d3_ * tt * t - d4_ * tt * tt;
  const double tempe = bstar_ * cc4_ * t + bstar_ * cc5_ * (std::sin(mm) - sinM_);
  const double templ = t2_ * tt + t3_ * tt * t + tt * tt * (t4_ + t * t5_);
  const double a = std::pow(kXke / n_, 2 / 3.0) * square(tempa), e = std::clamp(e_ - tempe, 1e-6, .99), M = mm + n_ * templ;

  const double axnl = e * std::cos(w), p = 1 / (a * (1 - e * e)), aynl = e * std::sin(w) + p * aycof_;
  const double u = std::fmod(M + w + p * xlcof_ * axnl, kTurn);
  double eo = u;
  for (int k = 0; k < 10; k++) {
    const double step = (u - aynl * std::cos(eo) + axnl * std::sin(eo) - eo) / (1 - std::cos(eo) * axnl - std::sin(eo) * aynl);
    eo += std::clamp(step, -.95, .95);
    if (std::abs(step) < 1e-9) break;
  }
  const double s = std::sin(eo), c = std::cos(eo), ecose = axnl * c + aynl * s, esine = axnl * s - aynl * c, el2 = axnl * axnl + aynl * aynl;
  const double pl = a * (1 - el2), rl = a * (1 - ecose), betal = std::sqrt(1 - el2), q = esine / (1 + betal);
  const double sinu = a / rl * (s - aynl - axnl * q), cosu = a / rl * (c - axnl + aynl * q), sin2u = 2 * sinu * cosu, cos2u = 1 - 2 * sinu * sinu;
  const double k1 = .5 * kJ2 / pl, k2 = k1 / pl;
  const double r = (rl * (1 - 1.5 * k2 * betal * con41_) + .5 * k1 * x1mth2_ * cos2u) * kEarthKm;
  const double su = std::atan2(sinu, cosu) - .25 * k2 * x7thm1_ * sin2u, xnode = node + 1.5 * k2 * cosI_ * sin2u, inc = i_ + 1.5 * k2 * cosI_ * sinI_ * cos2u;
  const double ss = std::sin(su), cs = std::cos(su), sn = std::sin(xnode), cn = std::cos(xnode), ci = std::cos(inc);
  return {r * (-sn * ci * ss + cn * cs), r * (cn * ci * ss + sn * cs), r * std::sin(inc) * ss};
}

Look Satellite::lookFrom(const HomeSpot& home, double utc) const {
  constexpr double kWide = 6378.137, kFlat = .00669438;  // the earth is a bit wider than it is high
  const double lat = home.lat * kRad, here = (siderealAngle(utc) + home.lon) * kRad, n = kWide / std::sqrt(1 - kFlat * square(std::sin(lat)));
  const Position p = at(utc);
  const double x = p.x - n * std::cos(lat) * std::cos(here), y = p.y - n * std::cos(lat) * std::sin(here), z = p.z - n * (1 - kFlat) * std::sin(lat);
  const double out = x * std::cos(here) + y * std::sin(here), east = -x * std::sin(here) + y * std::cos(here);
  const double north = -out * std::sin(lat) + z * std::cos(lat), up = out * std::cos(lat) + z * std::sin(lat);
  return {std::atan2(up, std::hypot(north, east)) / kRad, std::fmod(std::atan2(east, north) / kRad + 360, 360)};
}

bool Satellite::sunlit(double utc) const {
  const Position p = at(utc);
  const Spot sun = sunAt(utc);
  const double sx = std::cos(sun.dec * kRad) * std::cos(sun.ra * kRad), sy = std::cos(sun.dec * kRad) * std::sin(sun.ra * kRad), sz = std::sin(sun.dec * kRad);
  const double toward = p.x * sx + p.y * sy + p.z * sz;
  return toward > 0 || p.x * p.x + p.y * p.y + p.z * p.z - toward * toward > square(kEarthKm);
}

void PassFinder::start(const Orbit& o, const HomeSpot& home, Utc now) {
  craft_ = Satellite(o);
  home_ = home;
  passes_.clear();
  const double turns = std::max(o.turnsPerDay, 6.5);
  perSecond_ = static_cast<float>((turns + 1) * 360 / 86400);  // and the earth turns under it
  closeness_ = static_cast<float>(1 / std::pow(kXke / (turns * kTurn / 1440), 2 / 3.0));
  at_ = now - 600;  // it may be up there already
  until_ = now + kDays * 86400;
  done_ = !o.known() || !home.known;
}

bool PassFinder::visible(Utc t, Look& look) const {
  look = craft_.lookFrom(home_, static_cast<double>(t));
  return look.up >= kLowest && craft_.sunlit(static_cast<double>(t)) && ::lookFrom(home_, sunAt(static_cast<double>(t)), static_cast<double>(t)).up < kDark;
}

// The least it takes, in seconds, from this far below kLowest until it is that high.
// Seen from the middle of the earth, it goes around at a steady pace.
int PassFinder::secondsAway(double up) const {
  const auto apart = [this](double degrees) {  // between home and the spot below it
    const float e = static_cast<float>(degrees * kRad);
    return (std::acos(closeness_ * std::cos(e)) - e) / static_cast<float>(kRad);
  };
  constexpr float kToSpare = 2;
  return static_cast<int>((apart(up) - apart(kLowest) - kToSpare) / perSecond_);
}

void PassFinder::work(int positions) {
  constexpr int kFine = 10;
  while (!done_ && positions-- > 0) {
    if (at_ >= until_ || passes_.size() >= kMost) {
      done_ = true;
      return;
    }
    const double t = static_cast<double>(at_);
    if (const double sun = ::lookFrom(home_, sunAt(t), t).up; sun > kDark) {
      at_ += sun > 0 ? 1200 : 300;  // it takes the sun longer than that to get there
      continue;
    }
    Look look;
    if (!visible(at_, look)) {
      at_ += look.up < kLowest ? std::max(20, secondsAway(look.up)) : 45;
      continue;
    }
    Pass p;
    p.first = p.last = look, p.from = p.to = at_, p.top = look.up;
    for (Look l; visible(p.from - kFine, l); p.top = std::max(p.top, l.up)) p.first = l, p.from -= kFine;
    for (Look l; visible(p.to + kFine, l); p.top = std::max(p.top, l.up)) p.last = l, p.to += kFine;
    positions -= static_cast<int>((p.to - p.from) / kFine);
    if (p.to - p.from >= 60 && p.to > until_ - kDays * 86400) passes_.push_back(p);
    at_ = p.to + 2400;  // nearly half way around
  }
}
