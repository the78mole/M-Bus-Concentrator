#include "config.h"

#include <ArduinoJson.h>
#include <Preferences.h>
#include <nvs_flash.h>

#include <algorithm>
#include <iterator>

#include "dlog.h"
#include "mbus_proto.h"

namespace config {

static const char *NS = "mbuscfg";
static const char *KEY = "cfg";  // legacy single-string key in the default NVS
static const uint32_t BAUD_RATES[] = {300, 600, 1200, 2400, 4800, 9600, 19200, 38400};

String toJson(const AppConfig &cfg) {
  JsonDocument doc;
  doc["interval"] = cfg.intervalSec;
  doc["ntp"] = cfg.ntpServer;
  doc["ntpGateway"] = cfg.ntpGateway;
  JsonArray arr = doc["meters"].to<JsonArray>();
  for (const auto &m : cfg.meters) {
    JsonObject o = arr.add<JsonObject>();
    o["name"] = m.name;
    o["address"] = m.address;
    if (m.secondary.length()) o["secondary"] = m.secondary;
    o["baud"] = m.baud;
    o["id"] = m.id;
    o["manufacturer"] = m.manufacturer;
    o["medium"] = m.medium;
  }
  String out;
  serializeJson(doc, out);
  return out;
}

bool fromJson(const String &json, AppConfig &cfg, String &err) {
  JsonDocument doc;
  DeserializationError e = deserializeJson(doc, json);
  if (e) { err = e.c_str(); return false; }
  AppConfig c;
  c.intervalSec = doc["interval"] | 900;
  if (c.intervalSec < 10) c.intervalSec = 10;
  c.ntpServer = doc["ntp"] | "pool.ntp.org";
  c.ntpServer.trim();
  c.ntpGateway = doc["ntpGateway"] | true;
  if (c.ntpServer.isEmpty() && !c.ntpGateway) { err = "NTP server required when the gateway is off"; return false; }
  if (c.ntpServer.length() > 63 || c.ntpServer.indexOf(' ') >= 0) { err = "invalid NTP server"; return false; }
  for (JsonObject o : doc["meters"].as<JsonArray>()) {
    MeterConfig m;
    int addr = o["address"] | -1;
    if (addr < 0 || addr > 254) { err = "invalid address"; return false; }
    m.address = addr;
    m.secondary = o["secondary"] | "";
    m.secondary.toUpperCase();
    if (m.secondary.length()) {
      mbus::SecondaryAddress s;
      if (!mbus::parseSecondary(m.secondary.c_str(), s)) { err = "invalid secondary address"; return false; }
    }
    m.baud = o["baud"] | 2400;
    if (std::find(std::begin(BAUD_RATES), std::end(BAUD_RATES), m.baud) == std::end(BAUD_RATES)) {
      err = "invalid baud rate";
      return false;
    }
    String defName = "Meter " + String(addr);
    m.name = o["name"] | defName;
    m.id = o["id"] | 0;
    m.manufacturer = o["manufacturer"] | "";
    m.medium = o["medium"] | 0;
    c.meters.push_back(m);
  }
  cfg = c;
  return true;
}

// Stored in the own "config" NVS partition (see partitions.csv): general settings as
// one JSON string ("main") and every meter as its own string ("m0", "m1", ...), so the
// 4 kB limit of a single NVS string does not cap the number of meters.
static const char *PARTITION = "config";
static const char *KEY_MAIN = "main";
static const char *KEY_COUNT = "n";

static String meterKey(size_t i) { return "m" + String(i); }

// The partition held unused SPIFFS space before; format it if it is not a valid NVS.
static void ensurePartition() {
  static bool done = false;
  if (done) return;
  done = true;
  esp_err_t err = nvs_flash_init_partition(PARTITION);
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    dlog::println("config: formatting the config partition");
    nvs_flash_erase_partition(PARTITION);
    err = nvs_flash_init_partition(PARTITION);
  }
  if (err != ESP_OK) dlog::printf("config: config partition unusable (%s)\n", esp_err_to_name(err));
}

static String readStored() {
  ensurePartition();
  Preferences p;
  if (!p.begin(NS, true, PARTITION)) return "";
  JsonDocument doc;
  if (deserializeJson(doc, p.getString(KEY_MAIN, ""))) {
    p.end();
    return "";
  }
  JsonArray arr = doc["meters"].to<JsonArray>();
  uint32_t n = p.getUInt(KEY_COUNT, 0);
  for (uint32_t i = 0; i < n; i++) {
    JsonDocument m;
    if (!deserializeJson(m, p.getString(meterKey(i).c_str(), ""))) arr.add(m);
  }
  p.end();
  String out;
  serializeJson(doc, out);
  return out;
}

// Before the own partition existed, everything was one string in the default NVS.
static String readLegacy() {
  Preferences p;
  if (!p.begin(NS, true)) return "";
  String json = p.getString(KEY, "");
  p.end();
  return json;
}

static void removeLegacy() {
  Preferences p;
  if (p.begin(NS, false)) {
    p.remove(KEY);
    p.end();
  }
}

void load(AppConfig &cfg) {
  String err;
  String json = readStored();
  if (json.length() && fromJson(json, cfg, err)) return;
  json = readLegacy();
  if (json.length() && fromJson(json, cfg, err) && save(cfg)) {
    removeLegacy();
    dlog::println("config: moved to the config partition");
    return;
  }
  cfg = AppConfig();
}

bool save(const AppConfig &cfg) {
  JsonDocument doc;
  if (deserializeJson(doc, toJson(cfg))) return false;
  ensurePartition();
  Preferences p;
  if (!p.begin(NS, false, PARTITION)) return false;
  p.clear();
  bool ok = true;
  JsonArray meters = doc["meters"];
  size_t n = 0;
  for (JsonObject m : meters) {
    String s;
    serializeJson(m, s);
    ok &= p.putString(meterKey(n++).c_str(), s) > 0;
  }
  doc.remove("meters");
  String main;
  serializeJson(doc, main);
  ok &= p.putString(KEY_MAIN, main) > 0;
  ok &= p.putUInt(KEY_COUNT, n) > 0;
  p.end();
  return ok;
}

}  // namespace config
