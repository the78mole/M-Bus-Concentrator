#include "app.h"

#include <ArduinoJson.h>

#include "pins.h"

namespace app {

static SemaphoreHandle_t mtx;
static AppConfig g_cfg;
static std::vector<Reading> g_readings;  // index matches g_cfg.meters

// scan state
static volatile bool scanRequested = false, scanRunning = false, scanAbort = false;
static uint8_t scanFrom = 0, scanTo = 250, scanCurrent = 0;
static uint32_t scanCurrentBaud = 0;
static std::vector<uint32_t> scanBauds;
static std::vector<ScanResult> scanResults;
static uint32_t scanStartedAt = 0, scanFinishedAt = 0;

// poll state
static volatile bool pollRequested = true;
static volatile bool polling = false;
static uint32_t lastPollAt = 0;
static int pollIndex = -1;

void lock() { xSemaphoreTakeRecursive(mtx, portMAX_DELAY); }
void unlock() { xSemaphoreGiveRecursive(mtx); }

AppConfig &cfg() { return g_cfg; }

bool overload() { return digitalRead(PIN_MBUS_OVERLOAD) == LOW; }  // active low

void applyConfig(const AppConfig &c) {
  lock();
  g_cfg = c;
  g_readings.assign(g_cfg.meters.size(), Reading());
  config::save(g_cfg);
  unlock();
  pollRequested = true;
}

bool startScan(uint8_t from, uint8_t to, const std::vector<uint32_t> &bauds) {
  if (scanRunning || scanRequested) return false;
  lock();
  scanFrom = from;
  scanTo = to;
  scanBauds = bauds;
  scanResults.clear();
  unlock();
  scanAbort = false;
  scanRequested = true;
  return true;
}

void stopScan() { scanAbort = true; }

void requestPoll() { pollRequested = true; }

static void doScan() {
  scanRunning = true;
  scanRequested = false;
  scanStartedAt = millis();
  std::vector<uint32_t> bauds;
  lock();
  bauds = scanBauds;
  uint8_t from = scanFrom, to = scanTo;
  unlock();
  for (uint32_t baud : bauds) {
    for (int a = from; a <= to && !scanAbort; a++) {
      scanCurrent = a;
      scanCurrentBaud = baud;
      if (!mbus::sndNke(a, baud)) continue;
      ScanResult r{};
      r.address = a;
      r.baud = baud;
      mbus::Telegram t;
      String err;
      if (mbus::readMeter(a, baud, t, err)) {
        r.detailed = true;
        r.id = t.id;
        r.manufacturer = t.manufacturer.c_str();
        r.medium = t.medium;
        r.version = t.version;
      }
      Serial.printf("scan: found address %d @ %lu baud %s\n", a, (unsigned long)baud, r.manufacturer.c_str());
      lock();
      scanResults.push_back(r);
      unlock();
    }
    if (scanAbort) break;
  }
  scanFinishedAt = millis();
  scanRunning = false;
}

static void doPoll() {
  polling = true;
  pollRequested = false;
  lastPollAt = millis();
  lock();
  std::vector<MeterConfig> meters = g_cfg.meters;
  unlock();
  for (size_t i = 0; i < meters.size(); i++) {
    if (scanRequested) break;  // a scan was requested: let it run, poll again later
    pollIndex = i;
    Reading r;
    String err;
    r.ok = mbus::readMeter(meters[i].address, meters[i].baud, r.telegram, err);
    r.valid = true;
    r.error = err;
    r.atMillis = millis();
    time_t now = time(nullptr);
    r.atEpoch = now > 1700000000 ? now : 0;
    Serial.printf("poll: %s (addr %d): %s, %u records\n", meters[i].name.c_str(), meters[i].address,
                  r.ok ? "ok" : err.c_str(), (unsigned)r.telegram.records.size());
    lock();
    // config may have changed meanwhile: only store if the meter is still the same
    if (i < g_cfg.meters.size() && g_cfg.meters[i].address == meters[i].address &&
        g_cfg.meters[i].baud == meters[i].baud) {
      if (g_readings.size() != g_cfg.meters.size()) g_readings.resize(g_cfg.meters.size());
      g_readings[i] = r;
    }
    unlock();
  }
  pollIndex = -1;
  polling = false;
}

static void worker(void *) {
  for (;;) {
    if (scanRequested) {
      doScan();
    } else {
      lock();
      uint32_t interval = g_cfg.intervalSec * 1000UL;
      unlock();
      if (pollRequested || millis() - lastPollAt >= interval) doPoll();
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

void begin() {
  mtx = xSemaphoreCreateRecursiveMutex();
  pinMode(PIN_MBUS_OVERLOAD, INPUT_PULLUP);
  config::load(g_cfg);
  g_readings.assign(g_cfg.meters.size(), Reading());
  mbus::begin(PIN_MBUS_RX, PIN_MBUS_TX);
  xTaskCreate(worker, "mbus", 8192, nullptr, 2, nullptr);
}

String scanJson() {
  JsonDocument doc;
  lock();
  doc["running"] = scanRunning || scanRequested;
  doc["from"] = scanFrom;
  doc["to"] = scanTo;
  doc["current"] = scanCurrent;
  doc["baud"] = scanCurrentBaud;
  int total = (scanTo - scanFrom + 1) * (int)max((size_t)1, scanBauds.size());
  int bi = 0;
  for (size_t k = 0; k < scanBauds.size(); k++) if (scanBauds[k] == scanCurrentBaud) bi = k;
  int done = scanRunning ? bi * (scanTo - scanFrom + 1) + (scanCurrent - scanFrom) : (scanFinishedAt ? total : 0);
  doc["progress"] = total ? (100 * done / total) : 0;
  JsonArray arr = doc["found"].to<JsonArray>();
  for (const auto &r : scanResults) {
    JsonObject o = arr.add<JsonObject>();
    o["address"] = r.address;
    o["baud"] = r.baud;
    o["detailed"] = r.detailed;
    o["id"] = r.id;
    o["manufacturer"] = r.manufacturer;
    o["medium"] = r.medium;
    o["mediumName"] = mbus::mediumName(r.medium);
    o["version"] = r.version;
  }
  unlock();
  String out;
  serializeJson(doc, out);
  return out;
}

String readingsJson() {
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  lock();
  for (size_t i = 0; i < g_cfg.meters.size(); i++) {
    const MeterConfig &m = g_cfg.meters[i];
    JsonObject o = arr.add<JsonObject>();
    o["index"] = i;
    o["name"] = m.name;
    o["address"] = m.address;
    o["baud"] = m.baud;
    o["polling"] = polling && pollIndex == (int)i;
    if (i >= g_readings.size() || !g_readings[i].valid) continue;
    const Reading &r = g_readings[i];
    o["ok"] = r.ok;
    o["error"] = r.error;
    o["age"] = (millis() - r.atMillis) / 1000;
    if (r.atEpoch) o["time"] = (uint32_t)r.atEpoch;
    if (!r.ok) continue;
    const mbus::Telegram &t = r.telegram;
    o["id"] = t.id;
    o["manufacturer"] = t.manufacturer;
    o["version"] = t.version;
    o["medium"] = t.medium;
    o["mediumName"] = mbus::mediumName(t.medium);
    o["access"] = t.access;
    o["status"] = t.status;
    o["frames"] = t.frames;
    o["raw"] = t.raw;
    JsonArray recs = o["records"].to<JsonArray>();
    for (const auto &rec : t.records) {
      JsonObject ro = recs.add<JsonObject>();
      ro["name"] = rec.name;
      if (rec.unit.length()) ro["unit"] = rec.unit;
      if (rec.isNumber) ro["value"] = rec.value;
      if (rec.text.length()) ro["text"] = rec.text;
      ro["storage"] = rec.storage;
      if (rec.tariff) ro["tariff"] = rec.tariff;
      if (rec.subunit) ro["subunit"] = rec.subunit;
      if (rec.function) ro["function"] = rec.function;
    }
  }
  unlock();
  String out;
  serializeJson(doc, out);
  return out;
}

String statusJson() {
  JsonDocument doc;
  doc["version"] = FW_VERSION;
  doc["uptime"] = millis() / 1000;
  doc["overload"] = overload();
  doc["polling"] = (bool)polling;
  doc["scanning"] = scanRunning || scanRequested;
  lock();
  uint32_t interval = g_cfg.intervalSec;
  unlock();
  doc["interval"] = interval;
  uint32_t since = (millis() - lastPollAt) / 1000;
  doc["nextPoll"] = since >= interval ? 0 : interval - since;
  doc["heap"] = ESP.getFreeHeap();
  time_t now = time(nullptr);
  if (now > 1700000000) doc["time"] = (uint32_t)now;
  String out;
  serializeJson(doc, out);
  return out;
}

}  // namespace app
