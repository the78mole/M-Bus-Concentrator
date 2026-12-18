#include "github_ota.h"

#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <NetworkClientSecure.h>

#include "app.h"
#include "github_ca.h"

namespace githubota {

static volatile bool g_running = false;
static volatile size_t g_done = 0, g_total = 0;
static String g_url, g_error, g_state = "idle";  // idle, download, done, error

// Root CAs per host (exact name, or a suffix starting with '.'); unknown hosts get all.
struct HostCa {
  const char *host;
  const char *pem;
};
#define CAS_GITHUB CA_SECTIGO_E46 CA_USERTRUST_ECC
static const HostCa HOST_CAS[] = {
    {"github.com", CAS_GITHUB},
    {"api.github.com", CAS_GITHUB},
    {".githubusercontent.com", CA_ISRG_YR CA_ISRG_X1 CA_DIGICERT_G2},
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

static void prepare(NetworkClientSecure &tls, const String &url) {
  tls.setCACert(caFor(hostOf(url)));
  tls.setTimeout(20000);  // ms in Arduino-ESP32 3.x (also the TLS connect timeout)
}

// Follows redirects one connection at a time (HEAD requests), so each TLS connection
// loads only the roots of its own host and is freed before the next one starts.
static bool resolve(String &url, String &err) {
  for (int hop = 0; hop < MAX_REDIRECTS; hop++) {
    if (!url.startsWith("https://")) return true;  // plain HTTP: HTTPUpdate follows itself
    NetworkClientSecure tls;
    prepare(tls, url);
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
  if (resolve(url, err)) {
    NetworkClientSecure tls;
    NetworkClient plain;
    bool https = url.startsWith("https://");
    if (https) prepare(tls, url);
    HTTPUpdate updater(20000);
    updater.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    updater.rebootOnUpdate(false);
    updater.onProgress([](int done, int total) {
      g_done = done;
      g_total = total;
    });
    t_httpUpdate_return r = updater.update(https ? (NetworkClient &)tls : plain, url);
    if (r != HTTP_UPDATE_OK) err = https ? withTlsError(updater.getLastErrorString(), tls) : updater.getLastErrorString();
  }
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
  g_running = false;
}

bool start(const String &url, String &err) {
  if (g_running) {
    err = "update already running";
    return false;
  }
  if (!url.startsWith("https://") && !url.startsWith("http://")) {
    err = "URL must start with http:// or https://";
    return false;
  }
  g_url = url;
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

void statusJson(JsonObject out) {
  out["state"] = g_state;
  out["done"] = (uint32_t)g_done;
  out["total"] = (uint32_t)g_total;
  if (g_error.length()) out["error"] = g_error;
}

}  // namespace githubota
