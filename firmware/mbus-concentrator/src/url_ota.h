// Firmware update from a plain-HTTP URL (e.g. a LAN server): the ESP downloads the .bin
// itself. HTTPS is left to the browser (web UI fetches, then uploads to /api/ota): the
// ESP32-S2 without PSRAM has too little RAM for TLS next to the web server.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

namespace urlota {
// Queues the download; it runs in the M-Bus worker task (bus paused) after the current
// bus job. sha256: optional, see otaverify::normalize. false + err when busy or invalid.
bool start(const String &url, const String &sha256, String &err);
bool running();
void statusJson(JsonObject out);
}  // namespace urlota
