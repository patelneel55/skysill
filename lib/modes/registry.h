// The list of everything in the menu.
#pragma once
#include <memory>
#include <vector>

#include "mode.h"

struct MenuItem {
  const char* name;
  const char* id;    // items may share a mode, and then tell it apart by `option`
  std::unique_ptr<Mode> (*make)();
  int option = 0;
};
struct MenuFolder {
  const char* name;
  void (*icon)(Canvas&, float t);  // in the left 36 columns
  std::vector<MenuItem> items;
};
const std::vector<MenuFolder>& menuFolders();
