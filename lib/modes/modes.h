// Which mode is on, and the menu that leads to them. What each one does is in
// its own file; see mode.h. The design is in docs/knob/, and test/ compares the
// drawings with it.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "menu.h"
#include "mode.h"
#include "storage.h"

class Modes {
 public:
  explicit Modes(Storage* storage = nullptr);  // without one, nothing is remembered

  const char* id() const { return kept_[current_].id; }
  const char* name() const;  // as in the menu
  bool menuOpen() const { return menu_.open; }
  const MenuState& menu() const { return menu_; }
  // The tracked flights are up, which the Display draws.
  bool showsFlights() const { return current_ == 0 && !menu_.open; }
  bool calling() const { return current().calling() && !menu_.open; }
  Mode& current() { return *kept_[current_].mode; }
  const Mode& current() const { return *kept_[current_].mode; }
  Mode* find(const std::string& id);  // null if there is none

  void open(const std::string& id, const ModeContext&, int option = 0);
  void home() { show(0); }

  void turn(int by, const ModeContext&);
  void down(double ago, const ModeContext&);
  void click(const ModeContext&);
  void hold(const ModeContext&);
  void press(const ModeContext&);  // goes back a level, or opens and closes the menu
  void step(double dt, const ModeContext&, bool hidden = false);  // hidden: something else covers it, so games wait
  void draw(Canvas&, const ModeContext&) const;

  void forget();  // everything saved

 private:
  struct Kept {
    const char* id;
    std::unique_ptr<Mode> mode;
    std::string saved;
  };
  void build();
  void show(size_t);
  void save();

  Storage* storage_;
  std::vector<Kept> kept_;  // the flights first
  size_t current_ = 0;
  MenuState menu_;
  double menuTime_ = 0, sinceSaved_ = 0;
};
