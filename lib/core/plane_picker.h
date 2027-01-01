// Keeps hold of one plane on the radar. Planes come and go all the time, so this
// follows the plane, not its place in the list. When it leaves, the next one
// takes over, and is then the one it follows.
#pragma once
#include <string>
#include <vector>

#include "flight.h"

class PlanePicker {
 public:
  const std::string& name() const { return name_; }
  void choose(const std::string& name) { name_ = name; }

  // Where it is in the list, which must not be empty.
  size_t find(const std::vector<OverheadPlane>& planes) const {
    for (size_t i = 0; i < planes.size(); i++) if (planes[i].name == name_) return i;
    return index_ % planes.size();
  }
  // Call this whenever the list may have changed. True if it is still the same plane.
  bool settle(const std::vector<OverheadPlane>& planes) {
    if (planes.empty()) return false;
    index_ = find(planes);
    const bool same = planes[index_].name == name_;
    name_ = planes[index_].name;
    return same;
  }
  void turn(int by, const std::vector<OverheadPlane>& planes) {
    if (planes.empty()) return;
    const int n = static_cast<int>(planes.size());
    index_ = static_cast<size_t>(((static_cast<int>(find(planes)) + by) % n + n) % n);
    name_ = planes[index_].name;
  }

 private:
  std::string name_;
  size_t index_ = 0;  // where it was, for when it leaves
};
