#include "status_led.h"

#include <Arduino.h>
#include <Update.h>

#include "app.h"
#include "github_ota.h"
#include "mbus.h"
#include "pins.h"
#include "wifi_setup.h"

namespace statusled {

struct Rgb {
  uint8_t r, g, b;
  bool operator!=(const Rgb &o) const { return r != o.r || g != o.g || b != o.b; }
};

static void write(const Rgb &c) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  rgbLedWrite(PIN_STATUS_LED, c.r, c.g, c.b);
#else
  neopixelWrite(PIN_STATUS_LED, c.r, c.g, c.b);
#endif
}

// Firmware update: colour rolls red -> blue -> green, crossfading, 0.5 s per step.
static const Rgb ROLL[] = {{24, 0, 0}, {0, 0, 24}, {0, 20, 0}};
static const uint32_t ROLL_STEP_MS = 500;
static Rgb rolling() {
  const size_t n = sizeof(ROLL) / sizeof(ROLL[0]);
  uint32_t t = millis() % (ROLL_STEP_MS * n);
  const Rgb &a = ROLL[t / ROLL_STEP_MS], &b = ROLL[(t / ROLL_STEP_MS + 1) % n];
  uint32_t f = t % ROLL_STEP_MS;  // 0..step
  auto mix = [f](uint8_t x, uint8_t y) { return (uint8_t)((x * (ROLL_STEP_MS - f) + y * f) / ROLL_STEP_MS); };
  return {mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b)};
}

static bool updating() { return Update.isRunning() || githubota::running(); }
static bool busActive() { return millis() - mbus::lastActivityMs() < 80; }
static bool flickerOn() { return busActive() && (millis() / 40) % 2 == 0; }
static bool noWifi() { return !wifisetup::connected(); }
static bool always() { return true; }

// First matching row wins. A row either has a fixed colour or a colour function.
struct LedState {
  bool (*active)();
  Rgb color;
  Rgb (*dynamic)();
};
static const LedState LED_STATES[] = {
    {updating, {}, rolling},           // rolling red/blue/green: firmware update
    {app::overload, {24, 0, 0}, nullptr},  // red: bus overload
    {flickerOn, {0, 0, 24}, nullptr},      // blue flicker: M-Bus traffic
    {busActive, {0, 0, 0}, nullptr},
    {noWifi, {16, 10, 0}, nullptr},        // yellow: no WiFi
    {always, {0, 12, 0}, nullptr},         // green: ok
};

void tick() {
  static uint32_t last = 0;
  static Rgb shown = {1, 1, 1};
  if (millis() - last < 20) return;
  last = millis();
  for (const auto &s : LED_STATES) {
    if (!s.active()) continue;
    Rgb c = s.dynamic ? s.dynamic() : s.color;
    if (c != shown) write(c);  // the RMT write takes ~1 ms, skip unchanged
    shown = c;
    return;
  }
}

}  // namespace statusled
