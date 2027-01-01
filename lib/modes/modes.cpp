#include "modes.h"

#include <algorithm>

#include "registry.h"

namespace {
const char* const kWhichIsOn = "mode";  // the name of that record. No mode may have this id.
}

void Modes::restart() {
  kept_.clear();
  current_ = 0;
  menu_ = {};
  for (const auto& f : menuFolders())
    for (const auto& i : f.items) {
      if (find(i.id)) continue;
      kept_.push_back({i.id, i.make()});
      if (const std::string was = keeper_.load(i.id); !was.empty()) kept_.back().mode->restore(was);
    }
  reopen_ = keeper_.load(kWhichIsOn);
}

void Modes::reopen(const ModeContext& in) {
  const std::string was = std::move(reopen_);
  reopen_.clear();
  for (const auto& f : menuFolders())
    for (const auto& i : f.items) if (was == std::string(i.id) + " " + std::to_string(i.option)) return open(i.id, in, i.option);
}

Mode* Modes::find(const std::string& id) {
  for (auto& k : kept_) if (id == k.id) return k.mode.get();
  return nullptr;
}

void Modes::save() {
  for (const auto& k : kept_) keeper_.keep(k.id, k.mode->saved());
  // One that is calling only interrupts, and comes back by itself if it should.
  if (reopen_.empty() && !current().calling()) keeper_.keep(kWhichIsOn, current_ ? std::string(id()) + " " + std::to_string(current().option()) : "");
}

const char* Modes::name() const {
  for (const auto& f : menuFolders())
    for (const auto& i : f.items) if (std::string(i.id) == id() && i.option == current().option()) return i.name;
  return "";
}

void Modes::show(size_t i) {
  menu_ = {};
  current_ = i;
}

void Modes::open(const std::string& id, const ModeContext& in, int option) {
  for (size_t i = 0; i < kept_.size(); i++) {
    if (id != kept_[i].id) continue;
    show(i);
    return current().open(option, in);
  }
}

void Modes::press(const ModeContext& in) {
  if (!menu_.open) {
    if (current().back(in)) return;
    menu_ = {};
    menu_.open = true;
    menuTime_ = 0;
    const auto& all = menuFolders();
    for (size_t f = 0; f < all.size(); f++)
      for (const auto& i : all[f].items) if (std::string(i.id) == id()) menu_.folder = static_cast<int>(f);
  } else if (menu_.inside) {
    menu_.inside = false;
  } else {
    menu_.open = false;
  }
}

void Modes::turn(int by, const ModeContext& in) {
  if (!menu_.open) return current().turn(by, in);
  const auto& all = menuFolders();
  int& at = menu_.inside ? menu_.item : menu_.folder;
  at = std::clamp(at + by, 0, static_cast<int>(menu_.inside ? all[menu_.folder].items.size() : all.size()) - 1);
}

void Modes::click(const ModeContext& in) {
  if (!menu_.open) {
    current().click(in);
    if (current().leaving()) home();
    return;
  }
  const auto& items = menuFolders()[menu_.folder].items;
  if (menu_.inside) return open(items[menu_.item].id, in, items[menu_.item].option);
  menu_.inside = true;
  menu_.item = 0;
  for (size_t i = 0; i < items.size(); i++)
    if (std::string(items[i].id) == id() && items[i].option == current().option()) menu_.item = static_cast<int>(i);
}

void Modes::down(double ago, const ModeContext& in) {
  if (!menu_.open) current().down(ago, in);
}
void Modes::hold(const ModeContext& in) {
  if (!menu_.open) current().hold(in);
}

void Modes::knock(const ModeContext& in) {
  if (!menu_.open) current().knock(in);
}
void Modes::shake(const ModeContext& in) {
  if (!menu_.open) current().shake(in);
}

void Modes::step(double dt, const ModeContext& in, bool hidden) {
  in.random.stir(static_cast<uint32_t>(dt * 1e6));  // so that no two evenings are the same
  if (!reopen_.empty()) reopen(in);
  menuTime_ += dt;
  for (auto& k : kept_) k.mode->background(dt, in);
  // Whatever else was on, this is what you were waiting for.
  if (!calling())
    for (size_t i = 0; i < kept_.size(); i++)
      if (kept_[i].mode->calling()) {
        show(i);
        break;
      }
  if (!menu_.open && (!hidden || calling())) current().step(dt, in);
  if (!menu_.open && current().leaving()) home();
}

void Modes::draw(Canvas& c, const ModeContext& in) const {
  c.clear();
  if (menu_.open) drawMenu(c, menu_, static_cast<float>(menuTime_));
  else current().draw(c, in);
}
