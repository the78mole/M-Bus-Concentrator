// Firmware update from a GitHub release asset: the ESP downloads the .bin itself over
// HTTPS (the browser cannot pass it on, GitHub sends no CORS headers for assets).
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

namespace githubota {
// Release assets of this repository; other http(s) URLs are allowed too (e.g. a LAN server),
// HTTPS only with a certificate from one of the built-in root CAs (github_ca.h).
// Runs in the M-Bus worker task (bus paused) after the current bus job.
// sha256 (64 hex digits, optional "sha256:" prefix, may be empty): the written image must
// match it, else the old firmware stays. Required for hosts whose certificate chain the
// ESP cannot check (release-assets.githubusercontent.com: RSA chain, too little RAM).
// Queues the download. false + err when busy or the URL/hash is invalid.
bool start(const String &url, const String &sha256, String &err);
bool running();
void statusJson(JsonObject out);
// millis() when the last download failed (0: never); for diagnostics in loop().
uint32_t finishedAt();
}  // namespace githubota
