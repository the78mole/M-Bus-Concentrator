// M-Bus concentrator: Olimex ESP32-S2-DevKit-Lipo + TTL-to-M-Bus master module.
#include <Arduino.h>
#include <WiFi.h>
#include <lwip/sockets.h>

#include "app.h"
#include "github_ota.h"
#include "auth.h"
#include "mbus.h"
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

// After a failed firmware download the web server stopped answering for minutes;
// a heartbeat shows whether loop() still runs and what the heap and WiFi look like.
static void otaHeartbeat() {
  static uint32_t last = 0;
  uint32_t failed = githubota::finishedAt();
  if (!failed || millis() - failed > 180000 || millis() - last < 5000) return;
  last = millis();
  // Probe for socket exhaustion: the web server cannot accept() when lwIP has no free socket.
  int fd = lwip_socket(AF_INET, SOCK_STREAM, 0);
  int probeErr = fd < 0 ? errno : 0;
  if (fd >= 0) lwip_close(fd);
  Serial.printf("loop: alive %lus after ota failure, heap %u, max block %u, wifi %d, probe socket %d (errno %d)\n",
                (unsigned long)((millis() - failed) / 1000), (unsigned)ESP.getFreeHeap(),
                (unsigned)ESP.getMaxAllocHeap(), (int)WiFi.status(), fd, probeErr);
}

void loop() {
  otaHeartbeat();
  timed("wifi", wifisetup::loop);
  timed("web", web::loop);
  statusled::tick();
  auth::pollResetButton();
  delay(2);
}
