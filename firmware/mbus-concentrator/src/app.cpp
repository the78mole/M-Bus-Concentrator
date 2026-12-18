#include "app.h"

#include <ArduinoJson.h>
#include <WiFi.h>

#include <cmath>
#include <deque>

#include "ntp_client.h"
#include "pins.h"

namespace app {

static SemaphoreHandle_t mtx;
static AppConfig g_cfg;
static std::vector<Reading> g_readings;  // index matches g_cfg.meters

// --- history: instantaneous values of the last hour, per meter, in RAM -------------
static const uint32_t HISTORY_SECONDS = 3600;
// One sample per 30 s at most (a newer poll replaces the last sample): 120 samples,
// ~6 kB per meter. 10 s samples would need 3x that, too much without PSRAM.
static const uint32_t HISTORY_MIN_SPACING = 30;
static const size_t HISTORY_MAX_SAMPLES = HISTORY_SECONDS / HISTORY_MIN_SPACING;

struct HistSeries {
  std::string name;
  std::string unit;
};
struct HistSample {
  uint32_t t;  // seconds since boot
  std::vector<float> v;
};
struct MeterHistory {
  uint8_t address = 0;
  String secondary;
  uint32_t baud = 0;
  std::vector<HistSeries> series;
  std::deque<HistSample> samples;
};
static std::vector<MeterHistory> g_hist;  // index matches g_cfg.meters

static void addHistory(size_t idx, const mbus::Telegram &t) {
  if (idx >= g_hist.size()) return;
  MeterHistory &h = g_hist[idx];
  HistSample s;
  s.t = millis() / 1000;
  s.v.assign(h.series.size(), NAN);
  for (const auto &r : t.records) {
    // current values only: storage 0, instantaneous, no tariff/subunit
    if (!r.isNumber || r.storage || r.function || r.tariff || r.subunit) continue;
    // monotonic counters (meter readings) are shown as values, not charted
    if (r.name == "Energy" || r.name == "Volume" || r.name == "Mass" || r.name == "Operating time" ||
        r.name == "On time" || r.name == "HCA units")
      continue;
    size_t col = h.series.size();
    for (size_t k = 0; k < h.series.size(); k++)
      if (h.series[k].name == r.name && h.series[k].unit == r.unit) { col = k; break; }
    if (col == h.series.size()) {
      h.series.push_back({r.name, r.unit});
      for (auto &old : h.samples) old.v.push_back(NAN);
      s.v.push_back(NAN);
    }
    if (std::isnan(s.v[col])) s.v[col] = (float)r.value;
  }
  size_t n = h.samples.size();
  if (n > 1 && h.samples[n - 1].t - h.samples[n - 2].t < HISTORY_MIN_SPACING)
    h.samples.back() = std::move(s);  // last slot not 30 s wide yet: keep only its newest value
  else
    h.samples.push_back(std::move(s));
  uint32_t now = millis() / 1000;
  while (!h.samples.empty() &&
         (h.samples.size() > HISTORY_MAX_SAMPLES || now - h.samples.front().t > HISTORY_SECONDS))
    h.samples.pop_front();
}

// Keeps the history of meters whose address/baud did not change.
static void remapHistory() {
  std::vector<MeterHistory> next(g_cfg.meters.size());
  for (size_t i = 0; i < g_cfg.meters.size(); i++) {
    next[i].address = g_cfg.meters[i].address;
    next[i].secondary = g_cfg.meters[i].secondary;
    next[i].baud = g_cfg.meters[i].baud;
    for (auto &old : g_hist)
      if (old.address == next[i].address && old.secondary == next[i].secondary && old.baud == next[i].baud &&
          !old.series.empty()) {
        next[i] = std::move(old);
        break;
      }
  }
  g_hist = std::move(next);
}

static uint32_t g_pollSeq = 0;  // increments after every completed meter read

// scan state
static volatile bool scanRequested = false, scanRunning = false, scanAbort = false;
static uint8_t scanFrom = 0, scanTo = 250, scanCurrent = 0;
static uint32_t scanCurrentBaud = 0;
static std::vector<uint32_t> scanBauds;
static std::vector<ScanResult> scanResults;
static uint32_t scanStartedAt = 0, scanFinishedAt = 0;
static bool scanSecondaryMode = false;
static String scanMask;
static uint32_t scanProbes = 0;

// set primary address job
static volatile bool setAddrRequested = false, setAddrRunning = false;
static String setAddrSecondary, setAddrError;
static uint8_t setAddrTarget = 0;
static uint32_t setAddrBaud = 2400;
static bool setAddrDone = false, setAddrOk = false;

// poll state
static volatile bool pollRequested = true;
static volatile bool polling = false;
static uint32_t lastPollAt = 0;
static int pollIndex = -1;
// durations of the last complete poll runs (all configured meters), for the duty cycle
static const size_t RUN_HISTORY = 10;
static std::deque<uint32_t> g_runMs;

void lock() { xSemaphoreTakeRecursive(mtx, portMAX_DELAY); }
void unlock() { xSemaphoreGiveRecursive(mtx); }

AppConfig &cfg() { return g_cfg; }

bool overload() { return digitalRead(PIN_MBUS_OVERLOAD) == LOW; }  // active low

void applyConfig(const AppConfig &c) {
  lock();
  g_cfg = c;
  g_readings.assign(g_cfg.meters.size(), Reading());
  remapHistory();
  config::save(g_cfg);
  String ntp = g_cfg.ntpServer;
  bool ntpGw = g_cfg.ntpGateway;
  unlock();
  ntpclient::configure(ntpGw, ntp);
  pollRequested = true;
}

bool startScan(uint8_t from, uint8_t to, const std::vector<uint32_t> &bauds) {
  if (scanRunning || scanRequested) return false;
  lock();
  scanFrom = from;
  scanTo = to;
  scanBauds = bauds;
  scanSecondaryMode = false;
  scanResults.clear();
  unlock();
  scanAbort = false;
  scanRequested = true;
  return true;
}

bool startSecondaryScan(uint32_t baud) {
  if (scanRunning || scanRequested || setAddrRequested || setAddrRunning) return false;
  lock();
  scanBauds = {baud};
  scanSecondaryMode = true;
  scanMask = "";
  scanProbes = 0;
  scanResults.clear();
  unlock();
  scanAbort = false;
  scanRequested = true;
  return true;
}

bool startSetAddress(const String &secondary, uint8_t address, uint32_t baud, String &err) {
  mbus::SecondaryAddress s;
  // a complete address of one meter: no wildcard digits in the ID
  if (!mbus::parseSecondary(secondary.c_str(), s) || secondary.substring(0, 8).indexOf('F') >= 0) {
    err = "invalid secondary address";
    return false;
  }
  if (address > mbus::MAX_PRIMARY_ADDRESS) { err = "address must be 0..250"; return false; }
  if (scanRunning || scanRequested || setAddrRunning || setAddrRequested) { err = "bus busy (scan running)"; return false; }
  lock();
  for (const auto &r : scanResults)
    if (r.secondary.length() && r.secondary != secondary && r.address == address) {
      unlock();
      err = "address " + String(address) + " is already used by " + r.secondary;
      return false;
    }
  setAddrSecondary = secondary;
  setAddrTarget = address;
  setAddrBaud = baud;
  setAddrDone = false;
  setAddrOk = false;
  setAddrError = "";
  unlock();
  setAddrRequested = true;
  return true;
}

String setAddressJson() {
  JsonDocument doc;
  lock();
  doc["running"] = setAddrRequested || setAddrRunning;
  doc["done"] = setAddrDone;
  doc["ok"] = setAddrOk;
  doc["secondary"] = setAddrSecondary;
  doc["address"] = setAddrTarget;
  if (setAddrError.length()) doc["error"] = setAddrError;
  unlock();
  String out;
  serializeJson(doc, out);
  return out;
}

static void doSetAddress() {
  setAddrRunning = true;
  setAddrRequested = false;
  lock();
  String sec = setAddrSecondary;
  uint8_t target = setAddrTarget;
  uint32_t baud = setAddrBaud;
  unlock();
  mbus::SecondaryAddress s;
  mbus::parseSecondary(sec.c_str(), s);
  String err;
  bool ok = mbus::setPrimaryAddress(s, target, baud, err);
  Serial.printf("setaddr: %s -> %u: %s\n", sec.c_str(), target, ok ? "ok" : err.c_str());
  lock();
  if (ok) {
    uint8_t old = 0;
    bool known = false;
    for (auto &r : scanResults)
      if (r.secondary == sec) { old = r.address; known = true; r.address = target; }
    // Meters configured by primary address follow the change. A config entry may
    // have no ID (added by hand), so also accept the ID of its last reading, or the
    // fact that no other found meter used the old address.
    size_t sharing = 0;
    for (const auto &r : scanResults)
      if (r.secondary != sec && r.address == old && r.baud == baud) sharing++;
    bool changed = false;
    for (size_t i = 0; known && i < g_cfg.meters.size(); i++) {
      MeterConfig &m = g_cfg.meters[i];
      if (m.secondary.length() || m.address != old || m.baud != baud) continue;
      bool idFromConfig = m.id && m.id == mbus::bcdToUint32(s.id);
      bool idFromReading = i < g_readings.size() && g_readings[i].ok && g_readings[i].telegram.idBcd == s.id;
      bool unknownId = !m.id && !(i < g_readings.size() && g_readings[i].ok);
      if (idFromConfig || idFromReading || (unknownId && sharing == 0)) {
        m.address = target;
        if (!m.id) m.id = mbus::bcdToUint32(s.id);
        changed = true;
      }
    }
    if (changed) {
      remapHistory();
      config::save(g_cfg);
    }
  }
  setAddrOk = ok;
  setAddrError = err;
  setAddrDone = true;
  unlock();
  setAddrRunning = false;
}

void stopScan() { scanAbort = true; }

void requestPoll() { pollRequested = true; }

static void onSecondaryFound(const mbus::Telegram &t, void *) {
  ScanResult r{};
  r.address = t.address;
  r.secondary = mbus::formatSecondary(mbus::secondaryOf(t)).c_str();
  r.baud = scanCurrentBaud;
  r.detailed = true;
  r.id = t.id;
  r.manufacturer = t.manufacturer.c_str();
  r.medium = t.medium;
  r.version = t.version;
  Serial.printf("scan2: found %s (primary %u)\n", r.secondary.c_str(), t.address);
  lock();
  bool dup = false;
  for (const auto &o : scanResults) dup |= o.secondary == r.secondary;
  if (!dup) scanResults.push_back(r);
  unlock();
}

static void onSecondaryProgress(const mbus::SecondaryAddress &mask, void *) {
  lock();
  scanMask = mbus::formatSecondary(mask).c_str();
  scanProbes++;
  unlock();
}

static void doScan() {
  scanRunning = true;
  scanRequested = false;
  scanStartedAt = millis();
  if (scanSecondaryMode) {
    scanCurrentBaud = scanBauds.empty() ? 2400 : scanBauds[0];
    mbus::SecondaryScanCallbacks cb{onSecondaryFound, onSecondaryProgress, &scanAbort, nullptr};
    mbus::scanSecondary(scanCurrentBaud, cb);
    scanFinishedAt = millis();
    scanRunning = false;
    return;
  }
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
  uint32_t runStart = millis();
  bool complete = true;
  for (size_t i = 0; i < meters.size(); i++) {
    if (scanRequested || setAddrRequested) { complete = false; break; }  // let scan / address change run first
    pollIndex = i;
    Reading r;
    String err;
    mbus::SecondaryAddress sec;
    if (meters[i].secondary.length() && mbus::parseSecondary(meters[i].secondary.c_str(), sec))
      r.ok = mbus::readMeterSecondary(sec, meters[i].baud, r.telegram, err);
    else
      r.ok = mbus::readMeter(meters[i].address, meters[i].baud, r.telegram, err);
    r.valid = true;
    r.error = err;
    r.atMillis = millis();
    time_t now = time(nullptr);
    r.atEpoch = now > 1700000000 ? now : 0;
    Serial.printf("poll: %s (addr %d): %s, %u records, heap %u\n", meters[i].name.c_str(), meters[i].address,
                  r.ok ? "ok" : err.c_str(), (unsigned)r.telegram.records.size(), (unsigned)ESP.getFreeHeap());
    lock();
    // config may have changed meanwhile: only store if the meter is still the same
    if (i < g_cfg.meters.size() && g_cfg.meters[i].address == meters[i].address &&
        g_cfg.meters[i].secondary == meters[i].secondary && g_cfg.meters[i].baud == meters[i].baud) {
      if (g_readings.size() != g_cfg.meters.size()) g_readings.resize(g_cfg.meters.size());
      if (r.ok) addHistory(i, r.telegram);
      // Keep only the raw frames (~1 kB): the decoded records of a meter take ~15 kB
      // and the board has no PSRAM. /api/readings decodes them again on demand.
      r.records = r.telegram.records.size();
      r.telegram.records.clear();
      r.telegram.records.shrink_to_fit();
      g_readings[i] = std::move(r);
      g_pollSeq++;
    }
    unlock();
  }
  if (complete && !meters.empty()) {
    uint32_t ms = millis() - runStart;
    lock();
    g_runMs.push_back(ms);
    while (g_runMs.size() > RUN_HISTORY) g_runMs.pop_front();
    unlock();
    Serial.printf("poll: run took %lu ms\n", (unsigned long)ms);
  }
  pollIndex = -1;
  polling = false;
}

static void worker(void *) {
  for (;;) {
    if (setAddrRequested) {
      doSetAddress();
    } else if (scanRequested) {
      doScan();
    } else {
      lock();
      uint32_t interval = g_cfg.intervalSec * 1000UL;
      unlock();
      // Hold back the first poll until WiFi is up (max. 15 s): bus traffic during WiFi
      // association made the first connect attempt fail when powered from USB.
      bool startup = millis() < 15000 && WiFi.status() != WL_CONNECTED;
      if (!startup && (pollRequested || millis() - lastPollAt >= interval)) doPoll();
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

void begin() {
  mtx = xSemaphoreCreateRecursiveMutex();
  pinMode(PIN_MBUS_OVERLOAD, INPUT_PULLUP);
  config::load(g_cfg);
  ntpclient::configure(g_cfg.ntpGateway, g_cfg.ntpServer);
  g_readings.assign(g_cfg.meters.size(), Reading());
  remapHistory();
  mbus::begin(PIN_MBUS_RX, PIN_MBUS_TX);
  xTaskCreate(worker, "mbus", 8192, nullptr, 2, nullptr);
}

String scanJson() {
  JsonDocument doc;
  lock();
  doc["running"] = scanRunning || scanRequested;
  doc["mode"] = scanSecondaryMode ? "secondary" : "primary";
  if (scanSecondaryMode) {
    doc["mask"] = scanMask;
    doc["probes"] = scanProbes;
  }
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
    if (r.secondary.length()) o["secondary"] = r.secondary;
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

size_t meterCount() {
  lock();
  size_t n = g_cfg.meters.size();
  unlock();
  return n;
}

bool readingJson(size_t i, JsonDocument &doc) {
  JsonObject o = doc.to<JsonObject>();
  mbus::Telegram t;  // decoded outside the lock from a copy of the raw frames
  lock();
  if (i >= g_cfg.meters.size()) { unlock(); return false; }
  const MeterConfig &m = g_cfg.meters[i];
  o["index"] = i;
  o["name"] = m.name;
  o["address"] = m.address;
  if (m.secondary.length()) o["secondary"] = m.secondary;
  o["baud"] = m.baud;
  o["polling"] = polling && pollIndex == (int)i;
  bool decode = false;
  if (i < g_readings.size() && g_readings[i].valid) {
    const Reading &r = g_readings[i];
    o["ok"] = r.ok;
    o["error"] = r.error;
    o["age"] = (millis() - r.atMillis) / 1000;
    if (r.atEpoch) o["time"] = (uint32_t)r.atEpoch;
    if (r.ok) {
      t.raw = r.telegram.raw;
      decode = true;
    }
  }
  unlock();
  if (!decode) return true;
  // a decoded meter needs ~15 kB plus the JSON; refuse rather than run out of memory
  if (ESP.getMaxAllocHeap() < 12000 || ESP.getFreeHeap() < 30000) {
    o["error"] = "low memory, try again";
    return true;
  }
  std::vector<uint8_t> raw = std::move(t.raw);
  std::string err;
  if (!mbus::decodeFrames(raw.data(), raw.size(), t, err)) {
    o["error"] = String("decode: ") + err.c_str();
    return true;
  }
  o["id"] = t.id;
  o["manufacturer"] = t.manufacturer;
  o["version"] = t.version;
  o["medium"] = t.medium;
  o["mediumName"] = mbus::mediumName(t.medium);
  o["access"] = t.access;
  o["status"] = t.status;
  o["frames"] = t.frames;
  o["raw"] = mbus::rawHex(t);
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
  return true;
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
  doc["seq"] = g_pollSeq;
  lock();
  if (!g_runMs.empty()) {
    uint64_t sum = 0;
    for (uint32_t v : g_runMs) sum += v;
    uint32_t avg = sum / g_runMs.size();
    JsonObject bus = doc["bus"].to<JsonObject>();
    bus["lastRunMs"] = g_runMs.back();
    bus["avgRunMs"] = avg;
    bus["runs"] = g_runMs.size();
    // share of time the bus is busy with regular polling: run time / interval
    bus["dutyPct"] = interval ? 100.0f * avg / (interval * 1000.0f) : 0;
  }
  unlock();
  lock();
  doc["meters"] = g_cfg.meters.size();
  unlock();
  time_t now = time(nullptr);
  if (now > 1700000000) doc["time"] = (uint32_t)now;
  ntpclient::toJson(doc["ntp"].to<JsonObject>());
  String out;
  serializeJson(doc, out);
  return out;
}

String historyJson(size_t idx) {
  String out;
  lock();
  if (idx >= g_hist.size()) {
    unlock();
    return "{\"series\":[],\"t\":[]}";
  }
  const MeterHistory &h = g_hist[idx];
  uint32_t now = millis() / 1000;
  out.reserve(64 + h.samples.size() * (8 + 10 * h.series.size()));
  out = "{\"series\":[";
  for (size_t k = 0; k < h.series.size(); k++) {
    JsonDocument d;
    d["name"] = h.series[k].name;
    d["unit"] = h.series[k].unit;
    JsonArray v = d["v"].to<JsonArray>();
    for (const auto &s : h.samples) {
      if (k < s.v.size() && !std::isnan(s.v[k])) v.add(s.v[k]);
      else v.add(nullptr);
    }
    if (k) out += ",";
    String part;  // serializeJson() replaces the content of a String, it does not append
    serializeJson(d, part);
    out += part;
  }
  out += "],\"t\":[";
  for (size_t j = 0; j < h.samples.size(); j++) {
    if (j) out += ",";
    out += String(now - h.samples[j].t);  // seconds ago
  }
  out += "]}";
  unlock();
  return out;
}

}  // namespace app
