// WiFi: credentials from .env (dev builds), NVS (stored via Improv) and Improv serial provisioning.
#pragma once
#include <Arduino.h>

namespace wifisetup {
void begin(const char *hostname);
void loop();
bool connected();
String ssid();
}  // namespace wifisetup
