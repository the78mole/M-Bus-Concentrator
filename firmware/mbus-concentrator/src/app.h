// Shared application state between the M-Bus worker task and the web server.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>

#include "config.h"
#include "mbus.h"

struct ScanResult {
  uint8_t address;           // primary address the meter answered with
  String secondary;          // secondary scan only
  uint32_t baud;
  bool detailed;  // REQ_UD2 answered
  uint32_t id;
  String manufacturer;
  uint8_t medium;
  uint8_t version;
};

struct Reading {
  bool valid = false;
  bool ok = false;
  String error;
  uint32_t atMillis = 0;
  time_t atEpoch = 0;
  mbus::Telegram telegram;  // header + raw frames only; records are dropped after the poll
  size_t records = 0;
};

namespace app {
void begin();
void lock();
void unlock();

AppConfig &cfg();             // call with lock held
void applyConfig(const AppConfig &c);  // stores and persists, triggers poll

// scan
bool startScan(uint8_t from, uint8_t to, const std::vector<uint32_t> &bauds);
bool startSecondaryScan(uint32_t baud);
// Writes a new primary address into a meter (runs in the worker task).
bool startSetAddress(const String &secondary, uint8_t address, uint32_t baud, String &err);
String setAddressJson();
void stopScan();
String scanJson();

// polling
void requestPoll();
// Holds the bus worker (no polls, scans) while e.g. a TLS download needs the RAM.
void setPaused(bool paused);
size_t meterCount();
// One meter of /api/readings (decoded on demand from the stored raw frames).
bool readingJson(size_t index, JsonDocument &doc);
String statusJson();

bool overload();
}  // namespace app
