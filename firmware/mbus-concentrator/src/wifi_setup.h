// WiFi: credentials from .env (dev builds), NVS (stored via Improv) and Improv serial provisioning.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

namespace wifisetup {
void begin(const char *hostname);
void loop();
bool connected();
String ssid();
// Access points with the configured SSID: scan in the background (briefly disturbs traffic),
// result is cached until the next scan.
bool startApScan();
void apsJson(JsonObject out);
// Reconnects, picking the strongest AP of the SSID.
void reconnect();
// Leaves the network cleanly (deauth) and restarts. A plain ESP.restart() leaves the AP with a
// stale association, and the first connect after boot then fails (reason 202) and costs ~5 s.
[[noreturn]] void restart();
}  // namespace wifisetup
