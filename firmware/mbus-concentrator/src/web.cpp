#include "web.h"

#include <ArduinoJson.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <nvs.h>
#include <lwip/sockets.h>

#include "dlog.h"
#include "live.h"
#include "mqtt.h"
#include "wifi_setup.h"

#include "app.h"
#include "auth.h"
#include "ota_verify.h"
#include "status_led.h"
#include "url_ota.h"
#include "ntp_client.h"
#include "web_ui_gz.h"
#include "ws_worker.h"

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
  d["txPower"] = WiFi.getTxPower() / 4.0;  // dBm
  d["mac"] = WiFi.macAddress();
  d["version"] = FW_VERSION;
  d["authEnabled"] = auth::enabled();
  // NVS usage in entries of 32 bytes: "nvs" (WiFi, system, password) and "config" (meters)
  static const char *const NVS_PARTS[] = {"nvs", "config"};
  for (const char *part : NVS_PARTS) {
    nvs_stats_t st;
    if (nvs_get_stats(part, &st) != ESP_OK) continue;
    JsonObject o = d["nvs"][part].to<JsonObject>();
    o["used"] = st.used_entries;
    o["total"] = st.total_entries;
  }
  const esp_partition_t *running = esp_ota_get_running_partition();
  if (running) d["partition"] = running->label;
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
    live::disconnectAll();  // open sockets were authorized under the old password
  }
  if (d["publicRead"].is<bool>()) auth::setPublicRead(d["publicRead"]);
  sendJson(String("{\"enabled\":") + (auth::enabled() ? "true" : "false") + ",\"publicRead\":" +
           (auth::publicRead() ? "true" : "false") + "}");
}

static uint32_t g_lastServed = 0;  // millis() of the last served request (dev diagnostics)

// --- OTA: firmware upload into the inactive app slot, then reboot ------------------
static String g_otaError, g_otaSha256;
static bool g_otaDenied = false;

// Runs while the body arrives, i.e. before the auth middleware: check the password here.
static void handleOtaUpload() {
  HTTPUpload &u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    g_otaError = "";
    g_otaDenied = !auth::allowed(server);
    if (g_otaDenied) return;
    dlog::printf("ota: receiving %s\n", u.filename.c_str());
    // optional ?sha256=…: the written image must match, else the old firmware stays
    if (!otaverify::normalize(server.arg("sha256"), g_otaSha256)) g_otaError = "SHA-256 must be 64 hex digits";
    else if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) g_otaError = Update.errorString();
  } else if (g_otaDenied || g_otaError.length()) {
    return;
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (Update.write(u.buf, u.currentSize) != u.currentSize) g_otaError = Update.errorString();
    statusled::tick();  // the upload blocks loop(), keep the LED rolling
  } else if (u.status == UPLOAD_FILE_END) {
    if (!Update.end(true)) g_otaError = Update.errorString();
    else if (otaverify::check(g_otaSha256, u.totalSize, g_otaError))
      dlog::printf("ota: %u bytes written, rebooting\n", (unsigned)u.totalSize);
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    g_otaError = "upload aborted";
  }
}

static void handleOtaDone() {
  if (g_otaDenied) return;  // the middleware has already answered 401
  if (g_otaError.length() || !Update.isFinished()) {
    if (Update.isRunning()) Update.abort();
    return sendError("update failed: " + (g_otaError.length() ? g_otaError : String("no data")), 500);
  }
  sendJson("{\"ok\":true}");
  delay(500);
  wifisetup::restart();
}

void begin() {
  server.addMiddleware([](WebServer &s, Middleware::Callback next) { return auth::check(s) ? next() : true; });
  // Request timing. All builds log requests that hold the loop for long, so a "loop: http
  // blocked" line either has a slow request next to it or came from a connection that never
  // sent a complete request (the sync server waits up to 5 s per header line for it).
  // Dev builds also log every request: finds the last request before the server went silent.
  server.addMiddleware([](WebServer &s, Middleware::Callback next) {
    const char *method = s.method() == HTTP_GET ? "GET" : "POST";
    uint32_t t0 = millis();
#ifndef RELEASE_BUILD
    bool verbose = s.uri() != "/api/log";  // the log tab polls this every 2 s
    if (verbose) dlog::printf("web: > %s %s (heap %u)\n", method, s.uri().c_str(), (unsigned)ESP.getFreeHeap());
#else
    constexpr bool verbose = false;
#endif
    bool r = next();
    uint32_t dt = millis() - t0;
    if (verbose || dt > 500) dlog::printf("web: < %s %s %lu ms\n", method, s.uri().c_str(), (unsigned long)dt);
    g_lastServed = millis();
    return r;
  });
  // The page is served gzipped straight from flash (scripts/gzip_ui.py): the plain ~56 kB
  // either did not fit into one heap block (send) or flooded the WiFi TX queue (send_P).
  // The ETag is the firmware version, so browsers revalidate and usually get a 304.
  server.on("/", HTTP_GET, [] {
    static const String etag = String("\"") + FW_VERSION + "\"";
    server.sendHeader("ETag", etag);
    server.sendHeader("Cache-Control", "no-cache");
    if (server.header("If-None-Match") == etag) return server.send(304);
    server.sendHeader("Content-Encoding", "gzip");
    server.send_P(200, "text/html; charset=utf-8", (PGM_P)INDEX_HTML_GZ, sizeof(INDEX_HTML_GZ));
  });
  server.on("/api/status", HTTP_GET, [] { sendJson(app::statusJson()); });
  server.on("/api/info", HTTP_GET, handleInfo);
  server.on("/api/auth", HTTP_POST, handleAuth);
  server.on("/api/mqtt", HTTP_GET, [] {
    JsonDocument d;
    mqtt::toJson(d.to<JsonObject>());
    String out;
    serializeJson(d, out);
    sendJson(out);
  });
  server.on("/api/mqtt", HTTP_POST, [] {
    JsonDocument in;
    if (deserializeJson(in, server.arg("plain")) || !in.is<JsonObject>()) return sendError("invalid JSON");
    String err;
    if (!mqtt::update(in.as<JsonObjectConst>(), err)) return sendError(err);
    JsonDocument d;
    mqtt::toJson(d.to<JsonObject>());
    String out;
    serializeJson(d, out);
    sendJson(out);
  });
  server.on("/api/ota", HTTP_POST, handleOtaDone, handleOtaUpload);
  server.on("/api/ota/url", HTTP_POST, [] {
    JsonDocument d;
    if (deserializeJson(d, server.arg("plain"))) return sendError("invalid JSON");
    String err;
    if (!urlota::start(d["url"] | "", d["sha256"] | "", err)) return sendError(err, 409);
    sendJson("{\"ok\":true}");
  });
  server.on("/api/ota/url", HTTP_GET, [] {
    JsonDocument d;
    urlota::statusJson(d.to<JsonObject>());
    String s;
    serializeJson(d, s);
    sendJson(s);
  });
  server.on("/api/readings", HTTP_GET, handleReadings);
  // where to open the live WebSocket; with a password set, plus a one-time ticket
  server.on("/api/live", HTTP_GET, [] {
    JsonDocument d;
    d["port"] = live::PORT;
    if (auth::enabled()) d["ticket"] = live::newTicket();
    String s;
    serializeJson(d, s);
    sendJson(s);
  });
  server.on("/ws.js", HTTP_GET, [] {
    server.sendHeader("Cache-Control", "no-cache");
    server.send_P(200, "text/javascript", WS_WORKER_JS);
  });
  server.on("/api/log", HTTP_GET, [] {
    uint32_t next;
    bool lost;
    String text = dlog::read(strtoul(server.arg("since").c_str(), nullptr, 10), next, lost);
    JsonDocument d;
    d["next"] = next;
    d["lost"] = lost;
    d["boot"] = live::bootId();
    d["uptime"] = millis() / 1000;
    d["text"] = text;
    text = String();  // free before serializing
    String s;
    serializeJson(d, s);
    sendJson(s);
  });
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
    wifisetup::restart();
  });
  server.onNotFound([] { sendError("not found", 404); });
  server.begin();
  live::begin();
}

#ifndef RELEASE_BUILD
// Every 15 s without a served request: is lwIP out of sockets (accept() impossible)?
static void idleProbe() {
  static uint32_t lastProbe = 0;
  if (millis() - g_lastServed < 15000 || millis() - lastProbe < 15000) return;
  lastProbe = millis();
  int fd = lwip_socket(AF_INET, SOCK_STREAM, 0);
  int e = fd < 0 ? errno : 0;
  if (fd >= 0) lwip_close(fd);
  dlog::printf("web: idle %lus, heap %u, probe socket %d (errno %d), wifi %d %s ch %d %d dBm\n",
                (unsigned long)((millis() - g_lastServed) / 1000), (unsigned)ESP.getFreeHeap(), fd, e,
                (int)WiFi.status(), WiFi.BSSIDstr().c_str(), (int)WiFi.channel(), (int)WiFi.RSSI());
}
#endif

void loop() {
  server.handleClient();
#ifndef RELEASE_BUILD
  idleProbe();
#endif
}

}  // namespace web
