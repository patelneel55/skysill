// What Skysill remembers, in the chip's flash memory. It keeps what it had if the
// power goes halfway through a write.
#pragma once
#include <Preferences.h>

#include "storage.h"

class FlashStorage : public Storage {
 public:
  bool begin() { return flash_.begin("skysill", false, "saved"); }
  std::string read(const std::string& name) override { return flash_.isKey(name.c_str()) ? flash_.getString(name.c_str()).c_str() : ""; }
  void write(const std::string& name, const std::string& value) override {
    if (value.empty()) flash_.remove(name.c_str());
    else if (!flash_.putString(name.c_str(), value.c_str())) log_e("could not save %s", name.c_str());
  }

 private:
  Preferences flash_;
};
