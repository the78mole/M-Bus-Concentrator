#include "github_ota.h"

#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <NetworkClientSecure.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>

#include "app.h"
#include "github_ca.h"

namespace githubota {

static volatile bool g_running = false;
static volatile size_t g_done = 0, g_total = 0;
static String g_url, g_sha256, g_error, g_state = "idle";  // idle, download, done, error
static volatile uint32_t g_finishedAt = 0;

// Root CAs per host (exact name, or a suffix starting with '.'); unknown hosts get all.
// nullptr: the ESP cannot check that chain (RSA, too little RAM without PSRAM), so the
// connection is unverified and the image must match the expected SHA-256 instead.
struct HostCa {
  const char *host;
  const char *pem;
};
// Without a SHA-256 only the ECDSA chain can work (RSA chains fail on the ESP: RAM).
#define CAS_GITHUB CA_SECTIGO_E46 CA_USERTRUST_ECC
static const HostCa HOST_CAS[] = {
    {"github.com", CAS_GITHUB},
    {"api.github.com", CAS_GITHUB},
    {".githubusercontent.com", nullptr},
};
static const char ALL_CAS[] = CA_SECTIGO_E46 CA_SECTIGO_R46 CA_USERTRUST_ECC CA_USERTRUST_RSA CA_DIGICERT_G2
    CA_ISRG_YR CA_ISRG_X1 CA_ISRG_X2;
static const int MAX_REDIRECTS = 5;

static String hostOf(const String &url) {
  int from = url.indexOf("://") + 3;
  int to = from;
  while (to < (int)url.length() && url[to] != '/' && url[to] != ':') to++;
  return url.substring(from, to);
}

static const char *caFor(const String &host) {
  for (const HostCa &h : HOST_CAS) {
    if (h.host[0] == '.' ? host.endsWith(h.host) : host == h.host) return h.pem;
  }
  return ALL_CAS;
}

static void logHeap(const char *step) {
  Serial.printf("ota: %s (heap %u, max block %u)\n", step, (unsigned)ESP.getFreeHeap(),
                (unsigned)ESP.getMaxAllocHeap());
}

// Appends mbedTLS' own error text: HTTPClient reports every TLS failure as "connection refused".
static String withTlsError(String msg, NetworkClientSecure &tls) {
  char buf[96];
  if (tls.lastError(buf, sizeof(buf))) msg += String(" (TLS: ") + buf + ")";
  return msg;
}

static bool prepare(NetworkClientSecure &tls, const String &url, String &err) {
  tls.setTimeout(20000);  // ms in Arduino-ESP32 3.x (also the TLS connect timeout)
  const char *pem = caFor(hostOf(url));
  // With a SHA-256 the image itself is checked, so certificates add nothing; skipping them
  // avoids RSA chains the ESP cannot verify (github.com serves an RSA chain via Sectigo R46
  // whenever mbedTLS negotiates an RSA suite, the asset host always does).
  if (pem && !g_sha256.length()) {
    tls.setCACert(pem);
    return true;
  }
  if (!g_sha256.length()) {
    err = hostOf(url) + ": certificate cannot be checked on this device, a SHA-256 is required";
    return false;
  }
  tls.setInsecure();  // integrity comes from the SHA-256 check after the download
  return true;
}

// SHA-256 over the first `size` bytes of the freshly written slot.
static String partitionSha256(const esp_partition_t *part, size_t size) {
  static uint8_t buf[1024];
  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
  mbedtls_sha256_starts(&ctx, 0);
  for (size_t off = 0; off < size; off += sizeof(buf)) {
    size_t n = min(sizeof(buf), size - off);
    if (esp_partition_read(part, off, buf, n) != ESP_OK) break;
    mbedtls_sha256_update(&ctx, buf, n);
  }
  uint8_t sum[32];
  mbedtls_sha256_finish(&ctx, sum);
  mbedtls_sha256_free(&ctx);
  char hex[65];
  for (int i = 0; i < 32; i++) sprintf(hex + 2 * i, "%02x", sum[i]);
  return hex;
}

// HTTPUpdate already switched the boot slot; switch back if the image is not the expected one.
static bool verifySha256(String &err) {
  if (!g_sha256.length()) return true;
  const esp_partition_t *written = esp_ota_get_boot_partition();
  String sum = partitionSha256(written, g_total);
  Serial.printf("ota: sha256 %s (expected %s)\n", sum.c_str(), g_sha256.c_str());
  if (g_total && g_done == g_total && sum == g_sha256) return true;
  esp_ota_set_boot_partition(esp_ota_get_running_partition());
  err = "SHA-256 mismatch, firmware discarded";
  return false;
}

// Follows redirects one connection at a time (HEAD requests), so each TLS connection
// loads only the roots of its own host and is freed before the next one starts.
static bool resolve(String &url, String &err) {
  for (int hop = 0; hop < MAX_REDIRECTS; hop++) {
    if (!url.startsWith("https://")) return true;  // plain HTTP: HTTPUpdate follows itself
    if (!caFor(hostOf(url))) return true;           // asset hosts serve the file, no extra round trip
    NetworkClientSecure tls;
    if (!prepare(tls, url, err)) return false;
    HTTPClient http;
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    if (!http.begin(tls, url)) {
      err = "invalid URL";
      return false;
    }
    const char *keys[] = {"Location"};
    http.collectHeaders(keys, 1);
    int code = http.sendRequest("HEAD");
    String location = http.header("Location");
    http.end();
    logHeap(("resolve " + hostOf(url) + " -> " + String(code)).c_str());
    if (code < 0) {
      err = withTlsError(hostOf(url) + ": " + HTTPClient::errorToString(code), tls);
      return false;
    }
    if (code < 300 || code >= 400 || !location.length()) return true;  // HTTPUpdate reports HTTP errors
    url = location.startsWith("/") ? url.substring(0, url.indexOf('/', 8)) + location : location;
  }
  err = "too many redirects";
  return false;
}

static void download() {
  logHeap(("downloading " + g_url).c_str());
  String url = g_url, err;
  NetworkClientSecure tls;
  bool https = false;
  if (resolve(url, err) && (!(https = url.startsWith("https://")) || prepare(tls, url, err))) {
    NetworkClient plain;
    HTTPUpdate updater(20000);
    updater.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    updater.rebootOnUpdate(false);
    updater.onProgress([](int done, int total) {
      g_done = done;
      g_total = total;
    });
    t_httpUpdate_return r = updater.update(https ? (NetworkClient &)tls : plain, url);
    if (r != HTTP_UPDATE_OK) err = https ? withTlsError(updater.getLastErrorString(), tls) : updater.getLastErrorString();
    else verifySha256(err);
  }
  tls.stop();
  if (!err.length()) {
    g_state = "done";
    Serial.println("ota: update written, rebooting");
    delay(1500);  // let the UI see "done"
    ESP.restart();
  }
  g_error = err;
  g_state = "error";
  Serial.printf("ota: failed: %s\n", err.c_str());
  logHeap("after failure");
  g_finishedAt = millis();
  g_running = false;
}

bool start(const String &url, const String &sha256, String &err) {
  if (g_running) {
    err = "update already running";
    return false;
  }
  if (!url.startsWith("https://") && !url.startsWith("http://")) {
    err = "URL must start with http:// or https://";
    return false;
  }
  String sha = sha256;
  sha.toLowerCase();
  if (sha.startsWith("sha256:")) sha = sha.substring(7);
  bool hex = sha.length() == 64;
  for (char c : sha) hex = hex && isxdigit(c);
  if (sha.length() && !hex) {
    err = "SHA-256 must be 64 hex digits";
    return false;
  }
  g_url = url;
  g_sha256 = sha;
  g_error = "";
  g_done = g_total = 0;
  g_state = "download";
  // Runs in the M-Bus worker: it pauses the bus and saves a second 8 kB task stack.
  if (!app::runInWorker(download)) {
    g_state = "error";
    err = g_error = "worker busy";
    return false;
  }
  g_running = true;
  return true;
}

bool running() { return g_running; }

uint32_t finishedAt() { return g_finishedAt; }

void statusJson(JsonObject out) {
  out["state"] = g_state;
  out["done"] = (uint32_t)g_done;
  out["total"] = (uint32_t)g_total;
  if (g_error.length()) out["error"] = g_error;
}

}  // namespace githubota
