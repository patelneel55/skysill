// Everything that is remembered goes through one of these. It knows what is in
// storage already, so only what has changed is written: flash memory wears out.
#pragma once
#include <map>
#include <string>

#include "storage.h"

class Keeper {
 public:
  explicit Keeper(Storage* storage) : storage_(storage) {}  // null: nothing is remembered

  std::string load(const std::string& name) {
    std::string text = storage_ ? storage_->read(name) : "";
    if (!text.empty()) stored_[name] = text;
    return text;
  }
  // Empty text removes it.
  void keep(const std::string& name, const std::string& text) {
    if (!storage_) return;
    const auto it = stored_.find(name);
    if (text == (it == stored_.end() ? "" : it->second)) return;
    storage_->write(name, text);
    if (text.empty()) stored_.erase(name);
    else stored_[name] = text;
  }
  void forget() {
    while (!stored_.empty()) keep(std::string(stored_.begin()->first), "");
  }

  // True every two seconds, which is when to call keep(). Turning the knob
  // through a hundred settings is then a few writes, not a hundred.
  bool due(double dt) {
    if ((since_ += dt) < 2) return false;
    since_ = 0;
    return true;
  }

 private:
  Storage* storage_;
  std::map<std::string, std::string> stored_;
  double since_ = 0;
};
