// M-Bus concentrator: Olimex ESP32-S2-DevKit-Lipo + TTL-to-M-Bus master module.
#include <Arduino.h>
#include <WiFi.h>

#include "app.h"
#include "auth.h"
#include "dlog.h"
#include "live.h"
#include "mbus.h"
#include "mqtt.h"
#include "ntp_client.h"
#include "pins.h"
#include "status_led.h"
#include "web.h"
#include "wifi_setup.h"

#ifndef ENV_HOSTNAME
#define ENV_HOSTNAME "mbus-concentrator"
#endif

void setup() {
  Serial.begin(115200);
  delay(200);
  ntpclient::begin();  // sets TZ first: the RTC keeps the time across a soft reset (OTA)
  dlog::printf("\nM-Bus concentrator %s\n", FW_VERSION);
  app::begin();
  auth::begin();
  wifisetup::begin(ENV_HOSTNAME);
  web::begin();
  mqtt::begin(ENV_HOSTNAME);
}

// Logs loop iterations that block for long (diagnoses an unresponsive web server).
static void timed(const char *what, void (*fn)()) {
  uint32_t t0 = millis();
  fn();
  uint32_t dt = millis() - t0;
  if (dt > 500) dlog::printf("loop: %s blocked %lu ms\n", what, (unsigned long)dt);
}

void loop() {
  timed("wifi", wifisetup::loop);
  timed("http", web::loop);
  timed("live", live::loop);
  statusled::tick();
  auth::pollResetButton();
  delay(2);
}
