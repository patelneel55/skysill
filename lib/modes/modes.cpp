#include "modes.h"

#include <algorithm>
#include <cmath>

#include "mode_screens.h"
#include "screens.h"

namespace {
constexpr double kSayingSeconds = 1.3, kAnswerSeconds = 1.7;
constexpr double kDoneSeconds = 60;  // the finished timer stays up this long
int wrap(int v, int n) { return (v % n + n) % n; }
}  // namespace

const std::vector<MenuFolder>& menuFolders() {
  static const std::vector<MenuFolder> folders = {
      {"FLIGHTS", {{"LIVE FLIGHTS", Mode::Live, 0}, {"FOLLOW A PLANE", Mode::Follow, 0}}},
      {"CLOCKS", {{"DESK TIMER", Mode::Timer, 0}, {"WORLD CLOCK", Mode::World, 0}}},
      {"GAMES", {{"LAND THE PLANE", Mode::Land, 0}, {"GUESS THE TAIL", Mode::Tails, 0}}},
      {"SCENES", {{"NIGHT SKY", Mode::Scenes, 0}, {"SUNSET CLOUDS", Mode::Scenes, 1}, {"RUNWAY AT DUSK", Mode::Scenes, 2}}}};
  return folders;
}

const char* Modes::name() const {
  for (const auto& f : menuFolders())
    for (const auto& i : f.items) if (i.mode == mode_ && (mode_ != Mode::Scenes || i.option == scene_)) return i.name;
  return "";
}

// The timer keeps running wherever you go. Everything else starts afresh.
void Modes::open(Mode mode, int option) {
  menu_ = {};
  mode_ = mode;
  t_ = saying_ = 0;
  fact_ = 0;
  if (mode == Mode::World) world_ = {};
  if (mode == Mode::Land) land_ = {};
  if (mode == Mode::Tails) ask();
  if (mode == Mode::Scenes) scene_ = option, sceneClock_ = false;
}

void Modes::openFollow(const std::string& plane, const std::vector<OverheadPlane>& planes) {
  open(Mode::Follow);
  plane_ = plane;
  planeIndex_ = 0;
  for (size_t i = 0; i < planes.size(); i++) if (planes[i].name == plane) planeIndex_ = i;
}

// Follows the plane, not its place in the list. When it leaves, the next takes over.
const OverheadPlane* Modes::chosen(const std::vector<OverheadPlane>& planes) const {
  if (planes.empty()) return nullptr;
  for (const auto& p : planes) if (p.name == plane_) return &p;
  return &planes[planeIndex_ % planes.size()];
}

void Modes::press() {
  if (!menu_.open) {
    menu_ = {};
    menu_.open = true;
    menuTime_ = 0;
    const auto& all = menuFolders();
    for (size_t f = 0; f < all.size(); f++)
      for (const auto& i : all[f].items) if (i.mode == mode_) menu_.folder = static_cast<int>(f);
  } else if (menu_.inside) {
    menu_.inside = false;
  } else {
    menu_.open = false;
  }
}

void Modes::turn(int by, const ModeInput& in) {
  if (menu_.open) {
    const auto& all = menuFolders();
    int& at = menu_.inside ? menu_.item : menu_.folder;
    at = std::clamp(at + by, 0, static_cast<int>(menu_.inside ? all[menu_.folder].items.size() : all.size()) - 1);
    return;
  }
  switch (mode_) {
    case Mode::Live: break;
    case Mode::Follow:
      if (in.followed) fact_ = wrap(static_cast<int>(fact_) + by, static_cast<int>(in.followed->facts().size()));
      else if (const OverheadPlane* p = chosen(in.planes)) {
        planeIndex_ = wrap(static_cast<int>(p - in.planes.data()) + by, static_cast<int>(in.planes.size()));
        plane_ = in.planes[planeIndex_].name;
      }
      break;
    case Mode::Timer:
      if (timer_.running) break;
      timer_.minutes = std::clamp(timer_.minutes + by * 5, 5, 95);
      timer_.left = timer_.minutes * 60;
      timer_.done = -1;
      break;
    case Mode::World:
      if (world_.planning) world_.shift = std::clamp(world_.shift + by, -12, 12);
      else if (!in.cities.empty()) world_.city = wrap(static_cast<int>(world_.city) + by, static_cast<int>(in.cities.size()));
      break;
    case Mode::Land: land_.wantY = std::clamp(land_.wantY - by * 1.6, 0.0, 29.0); break;
    case Mode::Tails: if (tails_.answered < 0) tails_.chosen = wrap(tails_.chosen + by, 3); break;
    case Mode::Scenes: scene_ = wrap(scene_ + by, kScenes); break;
  }
}

void Modes::click(const ModeInput&) {
  if (menu_.open) {
    const auto& items = menuFolders()[menu_.folder].items;
    if (menu_.inside) return open(items[menu_.item].mode, items[menu_.item].option);
    menu_.inside = true;
    menu_.item = 0;
    for (size_t i = 0; i < items.size(); i++)
      if (items[i].mode == mode_ && (mode_ != Mode::Scenes || items[i].option == scene_)) menu_.item = static_cast<int>(i);
    return;
  }
  switch (mode_) {
    case Mode::Live:
    case Mode::Follow: break;
    case Mode::Timer:
      if (timer_.done >= 0) timer_.done = -1, timer_.left = timer_.minutes * 60;
      else timer_.running = !timer_.running;
      break;
    case Mode::World: world_.planning = !world_.planning, world_.shift = 0; break;
    case Mode::Land:
      if (land_.stage == LandState::Stage::Flying) break;
      land_ = {};
      land_.stage = LandState::Stage::Flying;
      break;
    case Mode::Tails:
      if (tails_.answered >= 0) break;
      tails_.answered = 0;
      tails_.streak = tails_.options[tails_.chosen] == tails_.question ? tails_.streak + 1 : 0;
      break;
    case Mode::Scenes: sceneClock_ = !sceneClock_; break;
  }
}

void Modes::say(const std::string& above, const std::string& main, bool good) {
  above_ = above, main_ = main, good_ = good;
  saying_ = kSayingSeconds;
  fact_ = 0;
}

int Modes::random(int below) {
  seed_ = seed_ * 1664525u + 1013904223u;
  return static_cast<int>((seed_ >> 8) % static_cast<uint32_t>(below));
}

void Modes::ask() {
  int next = random(kAirlineCount);
  if (next == tails_.question) next = (next + 1) % kAirlineCount;
  tails_.question = next;
  tails_.chosen = 0;
  tails_.answered = -1;
  const int place = random(3);
  for (int i = 0; i < 3; i++) {
    int pick = next;
    while (i != place && (pick == next || (i > 0 && pick == tails_.options[0]) || (i > 1 && pick == tails_.options[1]))) pick = random(kAirlineCount);
    tails_.options[i] = pick;
  }
}

void Modes::step(double dt, bool hidden) {
  seed_ += static_cast<uint32_t>(dt * 1e6);  // so that no two evenings ask the same
  t_ += dt;
  menuTime_ += dt;
  saying_ -= dt;

  if (timer_.running && (timer_.left -= dt) <= 0) {
    timer_.left = 0;
    timer_.running = false;
    open(Mode::Timer);  // whatever else was on, this is what you were waiting for
    timer_.done = 0;
  } else if (timer_.done >= 0 && (timer_.done += dt) > kDoneSeconds) {
    timer_.done = -1;
    timer_.left = timer_.minutes * 60;
    if (mode_ == Mode::Timer && !menu_.open) home();
  }
  if (menu_.open || hidden) return;
  if (mode_ == Mode::Land) land_.step(dt);
  if (mode_ == Mode::Tails && tails_.answered >= 0 && (tails_.answered += dt) > kAnswerSeconds) ask();
}

double LandState::path(double x) { return 4 + std::clamp((x - 14) / 82, 0.0, 1.0) * 24; }

void LandState::step(double dt) {
  if (stage != Stage::Flying || dt <= 0) return;
  x += dt * 11;
  const double was = y;
  y += (wantY - y) * std::min(1.0, dt * 7);
  // How fast it is coming down, in rows a second, averaged over about 0.3 s.
  sink += ((y - was) / dt - sink) * std::min(1.0, dt * 3.3);
  off += std::abs(y - path(x));
  samples++;
  if (y >= 27.4) {
    stage = Stage::Over;
    if (x < 88) {
      result = "TOO LOW", detail = "SHORT OF THE RUNWAY";
      return;
    }
    score = std::clamp(roundHalfUp(100 - off / samples * 14 - std::max(0.0, sink - 3) * 4), 5, 100);
    result = score > 88 ? "BUTTER!" : score > 65 ? "NICE LANDING" : "FIRM LANDING";
    detail = "SCORE " + std::to_string(score);
  } else if (x > 124) {
    stage = Stage::Over;
    result = "GO AROUND", detail = "MISSED THE RUNWAY";
  }
}

void Modes::draw(Canvas& c, const ModeInput& in) const {
  c.clear();
  if (menu_.open) return drawMenu(c, menu_, menuTime_);
  switch (mode_) {
    case Mode::Live: break;
    case Mode::Follow:
      if (saying_ > 0) return drawSaying(c, above_, main_, good_, kSayingSeconds - saying_);
      if (in.followed) drawFollowing(c, *in.followed, fact_);
      else {
        const OverheadPlane* p = chosen(in.planes);
        drawChooser(c, in, p ? p - in.planes.data() : 0, t_);
        if (!p) break;
      }
      if (in.holding > 0) drawHolding(c, in.followed, in.holding);
      break;
    case Mode::Timer: drawTimer(c, timer_); break;
    case Mode::World: if (!in.cities.empty()) drawWorld(c, world_, in.cities[world_.city % in.cities.size()], t_); break;
    case Mode::Land: drawLand(c, land_, t_); break;
    case Mode::Tails: drawTails(c, tails_); break;
    case Mode::Scenes:
      drawScene(c, scene_, t_);
      if (sceneClock_) drawSceneClock(c, in.localMinute);
      break;
  }
}
