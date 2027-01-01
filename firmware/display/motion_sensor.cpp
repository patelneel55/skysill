#include "motion_sensor.h"

#include <Arduino.h>

#include "chip_bus.h"
#include "motion.h"

namespace {
constexpr uint8_t kWhoAmI = 0x00, kCtrl1 = 0x02, kCtrl2 = 0x03, kCtrl7 = 0x08, kAccel = 0x35;
constexpr float kPerG = 32768 / 4.f;
constexpr int kEveryMs = 4;  // a knock is over in a few hundredths of a second
}  // namespace

bool MotionSensor::begin() {
  if (!chip_bus::begin()) return false;
  for (const uint8_t address : {0x6B, 0x6A}) {
    uint8_t id = 0;
    if (chip_bus::read(address, kWhoAmI, &id, 1) && id == 0x05) address_ = address;
  }
  if (!address_) return false;
  // Read several registers in a row, up to 4 g at 500 a second, and no gyroscope.
  if (!chip_bus::write(address_, kCtrl1, 0x60) || !chip_bus::write(address_, kCtrl2, 0x14) || !chip_bus::write(address_, kCtrl7, 0x01)) return false;
  return xTaskCreatePinnedToCore([](void* self) { static_cast<MotionSensor*>(self)->watch(); }, "motion", 3072, this, 2, nullptr, 0) == pdPASS;
}

void MotionSensor::watch() {
  Motion motion;
  delay(100);  // its first measurements are nonsense
  int64_t last = esp_timer_get_time();
  for (;;) {
    delay(kEveryMs);
    uint8_t b[6];
    if (!chip_bus::read(address_, kAccel, b, sizeof b)) {
      delay(200);
      continue;
    }
    const int64_t now = esp_timer_get_time();
    const auto g = [&](int i) { return static_cast<int16_t>(b[i * 2] | b[i * 2 + 1] << 8) / kPerG; };
    const Motion::Felt felt = motion.feel(g(0), g(1), g(2), std::min(.05f, static_cast<float>(now - last) / 1e6f));
    last = now;
    if (felt == Motion::Felt::Knock) knocked_ = true;
    if (felt == Motion::Felt::Shake) shaken_ = true;
  }
}

void MotionSensor::report(Controls& to) {
  if (knocked_.exchange(false)) to.knock();
  if (shaken_.exchange(false)) to.shake();
}
