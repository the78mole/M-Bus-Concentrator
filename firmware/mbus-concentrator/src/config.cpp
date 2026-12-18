#include "config.h"

#include <ArduinoJson.h>
#include <Preferences.h>

#include <algorithm>
#include <iterator>

#include "mbus_proto.h"

namespace config {

static const char *NS = "mbuscfg";
static const char *KEY = "cfg";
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

void load(AppConfig &cfg) {
  Preferences p;
  p.begin(NS, true);
  String json = p.getString(KEY, "");
  p.end();
  String err;
  if (json.isEmpty() || !fromJson(json, cfg, err)) cfg = AppConfig();
}

bool save(const AppConfig &cfg) {
  Preferences p;
  p.begin(NS, false);
  bool ok = p.putString(KEY, toJson(cfg)) > 0;
  p.end();
  return ok;
}

}  // namespace config
