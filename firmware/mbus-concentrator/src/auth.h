// Web UI password (HTTP Basic Auth). Only a salted SHA-256 hash is stored in NVS.
// No password set = no protection.
#pragma once
#include <Arduino.h>
#include <WebServer.h>

namespace auth {
static const char *const USER = "admin";
void begin();
bool enabled();
bool publicRead();  // GET /api/status and /api/readings without password
// Empty password removes the protection.
bool setPassword(const String &pw);
void setPublicRead(bool on);
// true when the request may pass (sends nothing).
bool allowed(WebServer &server);
// true when the request may pass; otherwise a 401 has been sent.
bool check(WebServer &server);
// Clears the password when the BOOT button (GPIO0) is held for 5 s. Call from loop().
void pollResetButton();
}  // namespace auth
