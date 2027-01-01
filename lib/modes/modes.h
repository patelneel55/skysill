// Which mode is on, and the menu that leads to them. What each one does is in
// its own file; see mode.h. The design is in docs/knob/, and test/ compares the
// drawings with it.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "keeper.h"
#include "menu.h"
#include "mode.h"

class Modes {
 public:
  explicit Modes(Keeper& keeper) : keeper_(keeper) { restart(); }

  const char* id() const { return kept_[current_].id; }
  const char* name() const;  // as in the menu
  bool menuOpen() const { return menu_.open; }
  const MenuState& menu() const { return menu_; }
  // The tracked flights are up, which the Display draws.
  bool showsFlights() const { return current_ == 0 && !menu_.open; }
  bool calling() const { return current().calling() && !menu_.open; }
  bool needsClock() const { return current().needsClock() && !menu_.open; }
  bool wantsSound() const { return current().wantsSound() && !menu_.open; }
  Mode& current() { return *kept_[current_].mode; }
  const Mode& current() const { return *kept_[current_].mode; }
  Mode* find(const std::string& id);  // null if there is none

  void open(const std::string& id, const ModeContext&, int option = 0);
  void home() { show(0); }

  void turn(int by, const ModeContext&);
  void down(double ago, const ModeContext&);
  void click(const ModeContext&);
  void hold(const ModeContext&);
  void knock(const ModeContext&);
  void shake(const ModeContext&);
  void press(const ModeContext&);  // goes back a level, or opens and closes the menu
  void step(double dt, const ModeContext&, bool hidden = false);  // hidden: something else covers it, so games wait
  void draw(Canvas&, const ModeContext&) const;

  void save();     // what each mode asks to keep, and which one is on
  void restart();  // as when the power comes back

 private:
  struct Kept {
    const char* id;
    std::unique_ptr<Mode> mode;
  };
  void show(size_t);
  void reopen(const ModeContext&);

  Keeper& keeper_;
  std::vector<Kept> kept_;  // the flights first
  size_t current_ = 0;
  MenuState menu_;
  double menuTime_ = 0;
  std::string reopen_;  // what was on when the power went, until it is on again
};
