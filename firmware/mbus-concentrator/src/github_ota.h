// Firmware update from a GitHub release asset: the ESP downloads the .bin itself over
// HTTPS (the browser cannot pass it on, GitHub sends no CORS headers for assets).
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

namespace githubota {
// Release assets of this repository; other http(s) URLs are allowed too (e.g. a LAN server),
// HTTPS only with a certificate from one of the built-in root CAs (github_ca.h).
static const char *const URL_PREFIX = "https://github.com/the78mole/M-Bus-Concentrator/releases/download/";
// Starts the download in a background task. false + err when busy or the URL is not http(s).
bool start(const String &url, String &err);
bool running();
void statusJson(JsonObject out);
}  // namespace githubota
