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
  uint32_t seq = 0;  // g_pollSeq when stored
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
// Runs fn once in the M-Bus worker task in place of the next bus job, so the bus stays
// idle meanwhile. Reuses the worker's stack instead of a second task (no PSRAM).
// false if a job is already queued.
bool runInWorker(void (*fn)());
size_t meterCount();
// Copy of the last successful read of meter index (raw long frames). false if none.
// seq increases with every stored read, so callers can tell new reads apart.
bool lastRaw(size_t index, std::vector<uint8_t> &raw, time_t &atEpoch, uint32_t &seq, String *name = nullptr);
// Poll sequence of the meter's last good reading (0: none) and its configured name,
// without copying the frames.
uint32_t lastSeq(size_t index, String *name = nullptr);
// One meter of /api/readings (decoded on demand from the stored raw frames).
bool readingJson(size_t index, JsonDocument &doc);
String statusJson();
// Changes whenever a meter read completes or polling/scanning/overload switch, so
// pushers can send the status right away instead of waiting for the next tick.
uint32_t stateVersion();

bool overload();
}  // namespace app
