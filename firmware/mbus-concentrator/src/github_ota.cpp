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

static void task(void *) {
  // TLS needs ~40 kB heap (plain HTTP much less); the board has no PSRAM, so keep the M-Bus side quiet meanwhile.
  app::setPaused(true);
  delay(200);
  Serial.printf("ota: downloading %s (heap %u, max block %u)\n", g_url.c_str(), (unsigned)ESP.getFreeHeap(),
                (unsigned)ESP.getMaxAllocHeap());
  {
    NetworkClientSecure tls;
    NetworkClient plain;
    tls.setCACert(GITHUB_ROOT_CAS);
    tls.setTimeout(20000);  // ms in Arduino-ESP32 3.x (also the TLS connect timeout)
    NetworkClient &client = g_url.startsWith("https://") ? (NetworkClient &)tls : plain;
    HTTPUpdate updater(20000);
    updater.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    updater.rebootOnUpdate(false);
    updater.onProgress([](int done, int total) {
      g_done = done;
      g_total = total;
    });
    t_httpUpdate_return r = updater.update(client, g_url);
    if (r == HTTP_UPDATE_OK) {
      g_state = "done";
      Serial.println("ota: update written, rebooting");
    } else {
      g_error = updater.getLastErrorString();
      g_state = "error";
      Serial.printf("ota: failed: %s\n", g_error.c_str());
    }
  }
  if (g_state == "done") {
    delay(1500);  // let the UI see "done"
    ESP.restart();
  }
  app::setPaused(false);
  g_running = false;
  vTaskDelete(nullptr);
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
  g_running = true;
  if (xTaskCreate(task, "ghota", 8192, nullptr, 1, nullptr) != pdPASS) {
    g_running = false;
    g_state = "error";
    err = g_error = "cannot start task";
    return false;
  }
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
