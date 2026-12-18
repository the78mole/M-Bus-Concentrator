#include "web.h"

#include <ArduinoJson.h>
#include <WebServer.h>
#include <WiFi.h>

#include "app.h"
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

// ArduinoJson pool in PSRAM: the readings document of a few meters needs tens of kB.
struct PsramAllocator : ArduinoJson::Allocator {
  void *allocate(size_t n) override {
    void *p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return p ? p : malloc(n);
  }
  void deallocate(void *p) override { free(p); }
  void *reallocate(void *p, size_t n) override {
    void *q = heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return q ? q : heap_caps_realloc(p, n, MALLOC_CAP_8BIT);
  }
};
static PsramAllocator psramAllocator;

// Serializes into one buffer of the exact size and sends it with Content-Length,
// so a client can tell a cut-off transfer from a complete one.
static void sendDoc(const JsonDocument &doc) {
  if (doc.overflowed()) return sendError("out of memory", 500);
  size_t len = measureJson(doc);
  char *buf = (char *)heap_caps_malloc(len + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!buf) buf = (char *)malloc(len + 1);
  if (!buf) return sendError("out of memory", 500);
  size_t n = serializeJson(doc, buf, len + 1);
  server.setContentLength(n);
  server.send(200, "application/json", "");
  server.sendContent(buf, n);
  free(buf);
}

static void handleReadings() {
  JsonDocument doc(&psramAllocator);
  app::readingsJson(doc);
  sendDoc(doc);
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
  d["mac"] = WiFi.macAddress();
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

void begin() {
  server.on("/", HTTP_GET, [] { server.send(200, "text/html; charset=utf-8", INDEX_HTML); });
  server.on("/api/status", HTTP_GET, [] { sendJson(app::statusJson()); });
  server.on("/api/info", HTTP_GET, handleInfo);
  server.on("/api/readings", HTTP_GET, handleReadings);
  server.on("/api/history", HTTP_GET, [] { sendJson(app::historyJson(server.arg("meter").toInt())); });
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
