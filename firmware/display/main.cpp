// Skysill on the Waveshare ESP32-S3-RGB-Matrix board. Everything it does is in
// lib/. This is what the simulator stands in for: panels, knob, Wi-Fi and flash.
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_pthread.h>

#include <ctime>

#include "app.h"
#include "fetch.h"
#include "flash_storage.h"
#include "knob.h"
#include "live_source.h"
#include "microphone.h"
#include "motion_sensor.h"
#include "network.h"
#include "panel.h"
#include "web_server.h"

SET_LOOP_TASK_STACK_SIZE(32 * 1024);

namespace {
constexpr int64_t kFrameUs = 33000;
// Holding the knob and the button in together, for when the page is out of reach.
constexpr double kNewWifiSeconds = 5, kStartOverSeconds = 15;

struct Skysill {
  explicit Skysill(Storage& flash) : web(fetch), source(web, &flash), app(source, &web, &flash) {}
  HttpQueue web;
  LiveSource source;
  App app;
};

FlashStorage flash;
Panel panel;
Knob knob;
MotionSensor motion;
Microphone microphone;
Network network;
WebServer server;
Canvas canvas;
Skysill* skysill = nullptr;
int64_t last = 0;
int asked = 0;  // what both being held has led to so far

// Once a minute, for whoever has plugged it into a computer.
void report(int64_t now, int64_t drawing) {
  static int64_t next = 0, slowest = 0;
  static int frames = 0;
  slowest = std::max(slowest, drawing);
  frames++;
  if (now < next) return;
  if (next) Serial.printf("%d frames, slowest %d ms, memory %u KB inside (%u at worst), %u KB outside\n", frames, static_cast<int>(slowest / 1000),
                          static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024), static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
                          static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
  next = now + 60000000, slowest = 0, frames = 0;
}
}  // namespace

void setup() {
  // The memory inside the chip is for the picture, Wi-Fi and encryption. What
  // the app keeps goes to the much bigger memory outside, apart from small bits.
  heap_caps_malloc_extmem_enable(512);
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);  // nobody may be listening
  if (!panel.begin()) Serial.println("The panels did not start: not enough memory.");
  if (!flash.begin()) Serial.println("Nothing will be remembered: the flash memory did not open.");
  knob.begin();
  if (!motion.begin()) Serial.println("No motion sensor, so no knocking or shaking.");
  network.begin();

  auto threads = esp_pthread_get_default_config();  // for the one that makes web requests
  threads.stack_size = 12 * 1024;
  threads.pin_to_core = 0;  // the picture is drawn on the other
  esp_pthread_set_cfg(&threads);
  skysill = new Skysill(flash);
  if (skysill->app.needsSetup()) skysill->app.startSetup(Network::newPassword());
  server.begin();
  last = esp_timer_get_time();
}

void loop() {
  App& app = skysill->app;
  const int64_t start = esp_timer_get_time();
  const double dt = std::min(.25, static_cast<double>(start - last) / 1e6);
  last = start;
  const Utc now = time(nullptr);

  skysill->web.deliver();
  server.answer(app, now);
  server.captive(network.step(app));
  knob.report(app.controls());
  motion.report(app.controls());
  const double held = knob.bothHeld();
  if (!held) asked = 0;
  if (asked == 0 && held > kNewWifiSeconds) asked = 1, app.askForWifi(Network::newPassword());
  if (asked == 1 && held > kStartOverSeconds) asked = 2, network.forget(), app.startSetup(Network::newPassword());
  microphone.step(app);
  app.frame(now, dt, canvas);
  panel.show(canvas, app.brightness(), dt);

  const int64_t spent = esp_timer_get_time() - start;
  report(start, spent);
  delay(spent < kFrameUs ? (kFrameUs - spent) / 1000 : 1);
}
