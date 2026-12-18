#include "web.h"

#include <ArduinoJson.h>
#include <WebServer.h>
#include <WiFi.h>
#include <nvs.h>

#include "wifi_setup.h"

#include "app.h"
#include "auth.h"
#include "ntp_client.h"
#include "web_ui.h"

namespace web {

static WebServer server(80);

static void sendJson(const String &body, int code = 200) { server.send(code, "application/json", body); }

static void sendError(const String &msg, int code = 400) {
  JsonDocument d;
  d["error"] = msg;
  String s;
  serializeJson(d, s);
  sendJson(s, code);
}

// /api/readings: one JSON object per meter, sent as chunks, so only one decoded
// meter is in RAM at a time (the board has no PSRAM).
static void handleReadings() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  server.sendContent("[");
  size_t n = app::meterCount();
  for (size_t i = 0; i < n; i++) {
    String part;
    {
      JsonDocument doc;
      if (!app::readingJson(i, doc)) break;
      serializeJson(doc, part);  // replaces the String's content, so the comma is sent separately
    }
    if (i) server.sendContent(",");
    server.sendContent(part);
  }
  server.sendContent("]");
  server.sendContent("");  // end of chunked transfer
}

static void handleScanStart() {
  JsonDocument d;
  if (server.hasArg("plain") && deserializeJson(d, server.arg("plain"))) return sendError("invalid JSON");
  if (d["mode"] == "secondary") {
    uint32_t baud = d["baud"] | 2400;
    if (!app::startSecondaryScan(baud)) return sendError("bus busy", 409);
    return sendJson(app::scanJson());
  }
  int from = d["from"] | 0, to = d["to"] | 250;
  if (from < 0 || to > 250 || from > to) return sendError("invalid address range");
  std::vector<uint32_t> bauds;
  for (uint32_t b : d["bauds"].as<JsonArray>()) bauds.push_back(b);
  if (d["baud"].is<uint32_t>()) bauds.push_back(d["baud"].as<uint32_t>());
  if (bauds.empty()) bauds.push_back(2400);
  if (!app::startScan(from, to, bauds)) return sendError("scan already running", 409);
  sendJson(app::scanJson());
}

static void handleSetAddress() {
  JsonDocument d;
  if (deserializeJson(d, server.arg("plain"))) return sendError("invalid JSON");
  String sec = d["secondary"] | "";
  sec.toUpperCase();
  int addr = d["address"] | -1;
  if (addr < 0 || addr > 250) return sendError("address must be 0..250");
  String err;
  if (!app::startSetAddress(sec, (uint8_t)addr, d["baud"] | 2400, err)) return sendError(err, 409);
  sendJson(app::setAddressJson());
}

static void handleConfigGet() {
  app::lock();
  String s = config::toJson(app::cfg());
  app::unlock();
  sendJson(s);
}

static void handleConfigPost() {
  AppConfig c;
  String err;
  if (!config::fromJson(server.arg("plain"), c, err)) return sendError(err);
  app::applyConfig(c);
  handleConfigGet();
}

static void handleInfo() {
  JsonDocument d;
  d["ssid"] = WiFi.SSID();
  d["ip"] = WiFi.localIP().toString();
  d["rssi"] = WiFi.RSSI();
  d["bssid"] = WiFi.BSSIDstr();
  d["channel"] = WiFi.channel();
  d["mac"] = WiFi.macAddress();
  d["authEnabled"] = auth::enabled();
  nvs_stats_t st;
  if (nvs_get_stats(NULL, &st) == ESP_OK) {  // entries of 32 bytes in the default "nvs" partition
    d["nvsUsed"] = st.used_entries;
    d["nvsTotal"] = st.total_entries;
  }
  d["publicRead"] = auth::publicRead();
  d["hostname"] = WiFi.getHostname();
  d["chip"] = ESP.getChipModel();
  d["chipRev"] = ESP.getChipRevision();
  d["cpuMHz"] = ESP.getCpuFreqMHz();
  d["flash"] = ESP.getFlashChipSize();
  d["psram"] = ESP.getPsramSize();
  d["psramFree"] = ESP.getFreePsram();
  d["heapSize"] = ESP.getHeapSize();
  d["sketch"] = ESP.getSketchSize();
  d["sketchFree"] = ESP.getFreeSketchSpace();
  d["sdk"] = ESP.getSdkVersion();
  String s;
  serializeJson(d, s);
  sendJson(s);
}

static void handleAuth() {
  JsonDocument d;
  if (deserializeJson(d, server.arg("plain"))) return sendError("invalid JSON");
  if (d["password"].is<const char *>()) {
    String pw = d["password"].as<const char *>();
    if (pw.length() && pw.length() < 6) return sendError("password too short (min. 6)");
    if (pw.length() > 64) return sendError("password too long");
    auth::setPassword(pw);
  }
  if (d["publicRead"].is<bool>()) auth::setPublicRead(d["publicRead"]);
  sendJson(String("{\"enabled\":") + (auth::enabled() ? "true" : "false") + ",\"publicRead\":" +
           (auth::publicRead() ? "true" : "false") + "}");
}

void begin() {
  server.addMiddleware([](WebServer &s, Middleware::Callback next) { return auth::check(s) ? next() : true; });
  server.on("/", HTTP_GET, [] { server.send(200, "text/html; charset=utf-8", INDEX_HTML); });
  server.on("/api/status", HTTP_GET, [] { sendJson(app::statusJson()); });
  server.on("/api/info", HTTP_GET, handleInfo);
  server.on("/api/auth", HTTP_POST, handleAuth);
  server.on("/api/readings", HTTP_GET, handleReadings);
  server.on("/api/wifi/aps", HTTP_GET, [] {
    JsonDocument d;
    wifisetup::apsJson(d.to<JsonObject>());
    String s;
    serializeJson(d, s);
    sendJson(s);
  });
  server.on("/api/wifi/aps", HTTP_POST, [] {
    if (!wifisetup::startApScan()) return sendError("scan failed");
    sendJson("{\"ok\":true}");
  });
  server.on("/api/wifi/reconnect", HTTP_POST, [] {
    wifisetup::reconnect();  // runs in loop() after this response
    sendJson("{\"ok\":true}");
  });
  server.on("/api/ntp/sync", HTTP_POST, [] { ntpclient::requestSync(); sendJson("{\"ok\":true}"); });
  server.on("/api/poll", HTTP_POST, [] { app::requestPoll(); sendJson("{\"ok\":true}"); });
  server.on("/api/scan", HTTP_GET, [] { sendJson(app::scanJson()); });
  server.on("/api/scan", HTTP_POST, handleScanStart);
  server.on("/api/setaddress", HTTP_GET, [] { sendJson(app::setAddressJson()); });
  server.on("/api/setaddress", HTTP_POST, handleSetAddress);
  server.on("/api/scan/stop", HTTP_POST, [] { app::stopScan(); sendJson(app::scanJson()); });
  server.on("/api/config", HTTP_GET, handleConfigGet);
  server.on("/api/config", HTTP_POST, handleConfigPost);
  server.on("/api/reboot", HTTP_POST, [] {
    sendJson("{\"ok\":true}");
    delay(300);
    ESP.restart();
  });
  server.onNotFound([] { sendError("not found", 404); });
  server.begin();
}

void loop() { server.handleClient(); }

}  // namespace web
