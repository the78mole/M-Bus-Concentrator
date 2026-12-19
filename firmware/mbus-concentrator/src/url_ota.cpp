#include "url_ota.h"

#include <HTTPUpdate.h>

#include "app.h"
#include "dlog.h"
#include "ota_verify.h"
#include "wifi_setup.h"

namespace urlota {

static volatile bool g_running = false;
static volatile size_t g_done = 0, g_total = 0;
static String g_url, g_sha256, g_error, g_state = "idle";  // idle, download, done, error

static void download() {
  dlog::printf("ota: downloading %s\n", g_url.c_str());
  String err;
  {
    NetworkClient client;
    HTTPUpdate updater(20000);
    updater.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    updater.rebootOnUpdate(false);
    updater.onProgress([](int done, int total) {
      g_done = done;
      g_total = total;
    });
    if (updater.update(client, g_url) != HTTP_UPDATE_OK) err = updater.getLastErrorString();
    else if (g_done != g_total) err = "incomplete download";
    else otaverify::check(g_sha256, g_total, err);
  }
  if (!err.length()) {
    g_state = "done";
    dlog::println("ota: update written, rebooting");
    delay(1500);  // let the UI see "done"
    wifisetup::restart();
  }
  g_error = err;
  g_state = "error";
  dlog::printf("ota: failed: %s\n", err.c_str());
  g_running = false;
}

bool start(const String &url, const String &sha256, String &err) {
  if (g_running) {
    err = "update already running";
    return false;
  }
  if (!url.startsWith("http://")) {
    err = "the device only downloads http:// URLs, HTTPS goes through the browser";
    return false;
  }
  String sha;
  if (!otaverify::normalize(sha256, sha)) {
    err = "SHA-256 must be 64 hex digits";
    return false;
  }
  g_url = url;
  g_sha256 = sha;
  g_error = "";
  g_done = g_total = 0;
  g_state = "download";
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

}  // namespace urlota
