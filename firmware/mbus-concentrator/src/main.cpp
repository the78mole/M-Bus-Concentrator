// M-Bus concentrator: Olimex ESP32-S2-DevKit-Lipo + TTL-to-M-Bus master module.
#include <Arduino.h>

#include "app.h"
#include "auth.h"
#include "mbus.h"
#include "ntp_client.h"
#include "pins.h"
#include "web.h"
#include "wifi_setup.h"

#ifndef ENV_HOSTNAME
#define ENV_HOSTNAME "mbus-concentrator"
#endif

static void led(uint8_t r, uint8_t g, uint8_t b) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  rgbLedWrite(PIN_STATUS_LED, r, g, b);
#else
  neopixelWrite(PIN_STATUS_LED, r, g, b);
#endif
}

static bool busActive() { return millis() - mbus::lastActivityMs() < 80; }
static bool flickerOn() { return busActive() && (millis() / 40) % 2 == 0; }
static bool flickerOff() { return busActive(); }
static bool noWifi() { return !wifisetup::connected(); }
static bool always() { return true; }

// First matching row wins: overload beats bus activity beats WiFi state.
struct LedState {
  bool (*active)();
  uint8_t r, g, b;
};
static const LedState LED_STATES[] = {
    {app::overload, 24, 0, 0},  // red: bus overload
    {flickerOn, 0, 0, 24},      // blue flicker: M-Bus traffic
    {flickerOff, 0, 0, 0},
    {noWifi, 16, 10, 0},        // yellow: no WiFi
    {always, 0, 12, 0},         // green: ok
};

static void updateLed() {
  static uint32_t last = 0;
  static const LedState *shown = nullptr;
  if (millis() - last < 20) return;
  last = millis();
  for (const auto &s : LED_STATES) {
    if (!s.active()) continue;
    if (&s != shown) led(s.r, s.g, s.b);  // the RMT write takes ~1 ms, skip unchanged
    shown = &s;
    return;
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\nM-Bus concentrator %s\n", FW_VERSION);
  ntpclient::begin();
  app::begin();
  auth::begin();
  wifisetup::begin(ENV_HOSTNAME);
  web::begin();
}

// Logs loop iterations that block for long (diagnoses an unresponsive web server).
static void timed(const char *what, void (*fn)()) {
  uint32_t t0 = millis();
  fn();
  uint32_t dt = millis() - t0;
  if (dt > 500) Serial.printf("loop: %s blocked %lu ms\n", what, (unsigned long)dt);
}

void loop() {
  timed("wifi", wifisetup::loop);
  timed("web", web::loop);
  updateLed();
  auth::pollResetButton();
  delay(2);
}
