// Persistent configuration (own NVS partition "config" via Preferences), JSON per entry.
#pragma once
#include <Arduino.h>
#include <vector>

struct MeterConfig {
  String name;
  uint8_t address = 0;
  String secondary;         // 16 hex chars; if set, the meter is read via secondary addressing
  uint32_t baud = 2400;
  uint32_t id = 0;          // identification number seen at scan time (info only)
  String manufacturer;      // info only
  uint8_t medium = 0;       // info only
};

struct AppConfig {
  uint32_t intervalSec = 900;
  bool ntpGateway = true;   // ask the default gateway first
  String ntpServer = "pool.ntp.org";  // used when the gateway is off or does not answer
  std::vector<MeterConfig> meters;
};

namespace config {
void load(AppConfig &cfg);
bool save(const AppConfig &cfg);
String toJson(const AppConfig &cfg);
bool fromJson(const String &json, AppConfig &cfg, String &err);
}  // namespace config
