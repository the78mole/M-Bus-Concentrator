#include "auth.h"
#include "dlog.h"

#include <Preferences.h>
#include <esp_random.h>
#include <mbedtls/sha256.h>

namespace auth {

static const char *NS = "auth";
static const uint8_t PIN_BOOT = 0;
static const uint32_t RESET_HOLD_MS = 5000;
// read-only endpoints that may be opened for e.g. Home Assistant
static const char *const PUBLIC_PATHS[] = {"/api/status", "/api/readings"};

static String g_salt, g_hash;  // hex
static bool g_publicRead = false;

static String toHex(const uint8_t *b, size_t n) {
  static const char HEX_DIGITS[] = "0123456789abcdef";
  String s;
  s.reserve(n * 2);
  for (size_t i = 0; i < n; i++) {
    s += HEX_DIGITS[b[i] >> 4];
    s += HEX_DIGITS[b[i] & 15];
  }
  return s;
}

static String hashOf(const String &salt, const String &pw) {
  uint8_t out[32];
  mbedtls_sha256_context c;
  mbedtls_sha256_init(&c);
  mbedtls_sha256_starts(&c, 0);
  mbedtls_sha256_update(&c, (const uint8_t *)salt.c_str(), salt.length());
  mbedtls_sha256_update(&c, (const uint8_t *)pw.c_str(), pw.length());
  mbedtls_sha256_finish(&c, out);
  mbedtls_sha256_free(&c);
  return toHex(out, sizeof(out));
}

static void store() {
  Preferences p;
  p.begin(NS, false);
  p.putString("salt", g_salt);
  p.putString("hash", g_hash);
  p.putBool("pubread", g_publicRead);
  p.end();
}

void begin() {
  Preferences p;
  p.begin(NS, true);
  g_salt = p.getString("salt", "");
  g_hash = p.getString("hash", "");
  g_publicRead = p.getBool("pubread", false);
  p.end();
#if defined(ENV_WEB_PASSWORD) && !defined(RELEASE_BUILD)
  if (g_hash.isEmpty()) {
    setPassword(ENV_WEB_PASSWORD);
    dlog::println("auth: web password set from .env");
  }
#endif
  pinMode(PIN_BOOT, INPUT_PULLUP);
  dlog::printf("auth: web password %s\n", enabled() ? "set" : "not set (open)");
}

bool enabled() { return g_hash.length() > 0; }
bool publicRead() { return g_publicRead; }

bool setPassword(const String &pw) {
  if (pw.isEmpty()) {
    g_salt = "";
    g_hash = "";
  } else {
    uint8_t salt[16];
    esp_fill_random(salt, sizeof(salt));
    g_salt = toHex(salt, sizeof(salt));
    g_hash = hashOf(g_salt, pw);
  }
  store();
  return true;
}

void setPublicRead(bool on) {
  g_publicRead = on;
  store();
}

bool allowed(WebServer &server) {
  if (!enabled()) return true;
  if (g_publicRead && server.method() == HTTP_GET)
    for (const char *path : PUBLIC_PATHS)
      if (server.uri() == path) return true;
  return server.authenticate([](HTTPAuthMethod mode, String user, String params[]) -> String * {
    // Basic Auth hands us the entered password in params[0]; return it only if its hash matches.
    if (mode != BASIC_AUTH || params == nullptr) return nullptr;
    bool match = user.equalsConstantTime(USER) && hashOf(g_salt, params[0]).equalsConstantTime(g_hash);
    return match ? new String(params[0]) : nullptr;
  });
}

bool check(WebServer &server) {
  if (allowed(server)) return true;
  server.requestAuthentication(BASIC_AUTH, "M-Bus Concentrator", "{\"error\":\"password required\"}");
  return false;
}

void pollResetButton() {
  static uint32_t pressedAt = 0;
  if (digitalRead(PIN_BOOT) == HIGH) {
    pressedAt = 0;
    return;
  }
  if (!pressedAt) pressedAt = millis() | 1;
  if (millis() - pressedAt >= RESET_HOLD_MS && enabled()) {
    setPassword("");
    dlog::println("auth: BOOT button held, web password removed");
  }
}

}  // namespace auth
