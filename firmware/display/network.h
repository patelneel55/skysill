// Stays on the Wi-Fi, and runs the setup network when App asks for that.
#pragma once
#include <DNSServer.h>
#include <Preferences.h>

#include "app.h"

class Network {
 public:
  void begin();
  // Call this once per frame. True while the setup network is on.
  bool step(App&);
  void forget();
  static std::string newPassword();  // 8 digits

 private:
  void join(const std::string& name, const std::string& password);
  void hotspot(bool on, const std::string& password);

  Preferences saved_;
  std::string name_, password_;  // the network that works
  std::string setupPassword_;
  DNSServer dns_;
  bool hotspot_ = false, joining_ = false, announced_ = false;
  uint32_t since_ = 0;       // of the attempt, or of the last time it was online
  uint32_t finished_ = 0;    // when setup was last seen going on
};
