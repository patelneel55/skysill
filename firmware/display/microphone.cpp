#include "microphone.h"

#include <Arduino.h>

#include "chip_bus.h"

namespace {
constexpr uint8_t kChip = 0x40;
struct Setting { uint8_t reg, value; };

// In the order of Espressif's own driver: 16 bits, microphones 1 and 2, 30 dB louder.
constexpr Setting kOn[] = {
    {0x00, 0xFF}, {0x00, 0x41}, {0x01, 0x3F}, {0x09, 0x30}, {0x0A, 0x30},  // start afresh
    {0x23, 0x2A}, {0x22, 0x0A}, {0x20, 0x0A}, {0x21, 0x2A},                // leave out rumble
    {0x40, 0x43}, {0x41, 0x70}, {0x42, 0x70},                              // power for the microphones
    {0x07, 0x20}, {0x02, 0xC1}, {0x04, 0x01}, {0x05, 0x00},                // its clock is 256 times the rate
    {0x4C, 0xFF}, {0x01, 0x34}, {0x4B, 0x00}, {0x43, 0x1A}, {0x44, 0x1A},  // 1 and 2 on, 3 and 4 off
    {0x11, 0x60}, {0x12, 0x00},
    {0x06, 0x00}, {0x47, 0x08}, {0x48, 0x08}, {0x00, 0x71}, {0x00, 0x41}};
constexpr Setting kOff[] = {{0x47, 0xFF}, {0x48, 0xFF}, {0x49, 0xFF}, {0x4A, 0xFF}, {0x4B, 0xFF}, {0x4C, 0xFF}, {0x40, 0xC0}, {0x01, 0x7F}, {0x06, 0x07}};

template <size_t N>
bool send(const Setting (&settings)[N]) {
  for (const Setting& s : settings) if (!chip_bus::write(kChip, s.reg, s.value)) return false;
  return true;
}
}  // namespace

bool Microphone::start() {
  i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
  channel.dma_desc_num = 6, channel.dma_frame_num = 256;  // a tenth of a second, which is three frames
  if (i2s_new_channel(&channel, nullptr, &sound_) != ESP_OK) return sound_ = nullptr, false;
  i2s_std_config_t how = {};
  how.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(Ear::kRate);
  how.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  how.gpio_cfg.mclk = static_cast<gpio_num_t>(board::MIC_MCLK), how.gpio_cfg.bclk = static_cast<gpio_num_t>(board::MIC_BCLK);
  how.gpio_cfg.ws = static_cast<gpio_num_t>(board::MIC_WS), how.gpio_cfg.din = static_cast<gpio_num_t>(board::MIC_DATA), how.gpio_cfg.dout = GPIO_NUM_NC;
  // The chip needs the clock before it listens to settings.
  return i2s_channel_init_std_mode(sound_, &how) == ESP_OK && i2s_channel_enable(sound_) == ESP_OK && chip_bus::begin() && send(kOn);
}

void Microphone::stop() {
  if (!sound_) return;
  send(kOff);
  i2s_channel_disable(sound_);
  i2s_del_channel(sound_);
  sound_ = nullptr;
}

void Microphone::step(App& app) {
  if (!app.wantsSound()) {
    stop();
    broken_ = false;  // worth another try next time
    return;
  }
  if (broken_) return;
  if (!sound_ && !start()) {
    Serial.println("The microphones did not start.");
    stop();
    broken_ = true;
    return;
  }
  int16_t both[256 * 2], one[256];
  for (size_t bytes = 0; i2s_channel_read(sound_, both, sizeof both, &bytes, 0) == ESP_OK && bytes;) {
    const size_t count = bytes / 4;
    for (size_t i = 0; i < count; i++) one[i] = static_cast<int16_t>((both[i * 2] + both[i * 2 + 1]) / 2);
    app.hear(one, count);
  }
}
