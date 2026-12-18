// M-Bus concentrator: Olimex ESP32-S2-DevKit-Lipo + TTL-to-M-Bus master module.
#include <Arduino.h>

#include "app.h"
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

static void updateLed() {
  static uint32_t last = 0;
  if (millis() - last < 250) return;
  last = millis();
  if (app::overload()) led(24, 0, 0);      // red: bus overload
  else if (!wifisetup::connected()) led(16, 10, 0);  // yellow: no WiFi
  else led(0, 12, 0);                      // green: ok
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\nM-Bus concentrator %s\n", FW_VERSION);
  ntpclient::begin();
  app::begin();
  wifisetup::begin(ENV_HOSTNAME);
  web::begin();
}

void loop() {
  wifisetup::loop();
  web::loop();
  updateLed();
  delay(2);
}
