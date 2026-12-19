#include "mbus.h"
#include "dlog.h"

namespace mbus {

static HardwareSerial &port = Serial1;
static int g_rx = -1, g_tx = -1;
static uint32_t g_baud = 0;
static volatile uint32_t g_lastActivity = 0;

static inline void activity() { g_lastActivity = millis(); }
uint32_t lastActivityMs() { return g_lastActivity; }

void begin(int rxPin, int txPin) {
  g_rx = rxPin;
  g_tx = txPin;
  setBaud(2400);
}

void setBaud(uint32_t baud) {
  if (baud == g_baud) return;
  port.end();
  port.begin(baud, SERIAL_8E1, g_rx, g_tx);
  g_baud = baud;
}

// EN 13757-2: answer within 330 bit times + 50 ms; generous margins for cheap converters.
static uint32_t firstByteTimeout() { return 330UL * 1000UL / g_baud + 150; }
static uint32_t interByteTimeout() { return 500UL * 1000UL / g_baud + 30; }

static int readByte(uint32_t timeoutMs) {
  uint32_t start = millis();
  while (millis() - start < timeoutMs) {
    int c = port.read();
    if (c >= 0) { activity(); return c; }
    vTaskDelay(1);
  }
  return -1;
}

static void sendShort(uint8_t c, uint8_t a) {
  uint8_t f[5];
  buildShortFrame(c, a, f);
  while (port.available()) port.read();
  activity();
  port.write(f, sizeof(f));
  port.flush();
  activity();
}

// Reads a complete long frame into buf. Returns its length or -1.
static int readLongFrame(uint8_t *buf, size_t max, String &err) {
  int b = readByte(firstByteTimeout());
  if (b < 0) { err = "timeout"; return -1; }
  if (b != 0x68) { err = "unexpected start byte 0x" + String(b, HEX); return -1; }
  buf[0] = 0x68;
  for (int i = 1; i < 4; i++) {
    b = readByte(interByteTimeout());
    if (b < 0) { err = "header timeout"; return -1; }
    buf[i] = (uint8_t)b;
  }
  size_t total = longFrameLength(buf);
  if (!total) { err = "bad header"; return -1; }
  if (total > max) { err = "frame too long"; return -1; }
  for (size_t i = 4; i < total; i++) {
    b = readByte(interByteTimeout());
    if (b < 0) { err = "data timeout"; return -1; }
    buf[i] = (uint8_t)b;
  }
  return (int)total;
}

static void sendLong(const std::vector<uint8_t> &f) {
  while (port.available()) port.read();
  activity();
  port.write(f.data(), f.size());
  port.flush();
  activity();
}

// Waits until the bus has been quiet for quietMs; returns the number of bytes dropped.
static int drain(uint32_t quietMs) {
  int n = 0;
  uint32_t t = millis();
  while (millis() - t < quietMs) {
    if (port.read() >= 0) { n++; t = millis(); activity(); }
    vTaskDelay(1);
  }
  return n;
}

bool sndNke(uint8_t address, uint32_t baud) {
  setBaud(baud);
  sendShort(C_SND_NKE, address);
  int b = readByte(firstByteTimeout());
  // let possible collisions / garbage settle
  uint32_t t = millis();
  while (millis() - t < 20) {
    if (port.read() >= 0) { t = millis(); activity(); }
    vTaskDelay(1);
  }
  return b == ACK;
}

// REQ_UD2 loop incl. follow-up telegrams (FCB toggling), after SND_NKE or selection.
static bool readFrames(uint8_t address, Telegram &out, String &err, int attempts) {
  static uint8_t buf[300];
  uint8_t c = C_REQ_UD2 | FCB;  // first REQ_UD2 after SND_NKE uses FCB=1
  for (int frame = 0; frame < 8; frame++) {
    bool ok = false;
    bool more = false;
    for (int attempt = 0; attempt < attempts && !ok; attempt++) {
      sendShort(c, address);
      int len = readLongFrame(buf, sizeof(buf), err);
      if (len < 0) continue;
      std::string e;
      ok = decodeLongFrame(buf, len, out, more, e);
      if (!ok) err = e.c_str();
    }
    if (!ok) {
      if (frame == 0) return false;
      err = "follow-up telegram " + String(frame + 1) + ": " + err;
      return true;  // keep what we have
    }
    if (!more) break;
    c ^= FCB;  // toggle FCB for the next telegram
  }
  err = "";
  return true;
}

bool readMeter(uint8_t address, uint32_t baud, Telegram &out, String &err) {
  out = Telegram();
  out.address = address;
  setBaud(baud);
  sndNke(address, baud);  // resets FCB; some meters do not ACK, so ignore the result
  return readFrames(address, out, err, 2);
}

Probe select(const SecondaryAddress &s, uint32_t baud) {
  setBaud(baud);
  sendLong(buildSelectFrame(s));
  int b = readByte(firstByteTimeout());
  if (b < 0) return Probe::None;
  // Several meters answering at once garble the E5 or add extra bytes.
  int extra = drain(interByteTimeout());
  return (b == ACK && extra == 0) ? Probe::Single : Probe::Collision;
}

static void deselect(uint32_t baud) { sndNke(ADDR_SECONDARY, baud); }

bool readMeterSecondary(const SecondaryAddress &s, uint32_t baud, Telegram &out, String &err) {
  out = Telegram();
  bool ok = false;
  for (int attempt = 0; attempt < 2 && !ok; attempt++) {
    deselect(baud);
    Probe p = select(s, baud);
    if (p == Probe::None) { err = "no answer to selection"; continue; }
    if (p == Probe::Collision) { err = "several meters answer to this secondary address"; continue; }
    out = Telegram();
    ok = readFrames(ADDR_SECONDARY, out, err, 1);
  }
  deselect(baud);
  return ok;
}

// A meter answered the probe: read it at 253. A valid telegram from a clean E5
// means exactly one meter matches; otherwise several do.
static Probe probe(const SecondaryAddress &mask, uint32_t baud, Telegram &t) {
  deselect(baud);
  Probe p = select(mask, baud);
  if (p == Probe::None) return p;
  String err;
  t = Telegram();
  bool ok = readFrames(ADDR_SECONDARY, t, err, 1);
  deselect(baud);
  if (ok && p == Probe::Single && t.idBcd) return Probe::Single;
  drain(50);
  return Probe::Collision;
}

static void scanDigit(SecondaryAddress mask, int pos, uint32_t baud, const SecondaryScanCallbacks &cb) {
  for (uint8_t d = 0; d <= 9; d++) {
    if (cb.abort && *cb.abort) return;
    setIdDigit(mask, pos, d);
    if (cb.onProgress) cb.onProgress(mask, cb.ctx);
    Telegram t;
    Probe p = probe(mask, baud, t);
    if (p == Probe::Single) {
      if (cb.onFound) cb.onFound(t, cb.ctx);
    } else if (p == Probe::Collision) {
      if (pos < 7) scanDigit(mask, pos + 1, baud, cb);
      else dlog::printf("scan2: unresolved collision at %s\n", formatSecondary(mask).c_str());
    }
  }
}

void scanSecondary(uint32_t baud, const SecondaryScanCallbacks &cb) {
  SecondaryAddress all;
  if (cb.onProgress) cb.onProgress(all, cb.ctx);
  Telegram t;
  Probe p = probe(all, baud, t);
  if (p == Probe::None) return;
  if (p == Probe::Single) {
    if (cb.onFound) cb.onFound(t, cb.ctx);
    return;
  }
  scanDigit(all, 0, baud, cb);
}

bool setPrimaryAddress(const SecondaryAddress &s, uint8_t newAddress, uint32_t baud, String &err) {
  if (newAddress > MAX_PRIMARY_ADDRESS) { err = "address out of range"; return false; }
  deselect(baud);
  Probe p = select(s, baud);
  if (p != Probe::Single) {
    err = p == Probe::None ? "meter does not answer to its secondary address" : "several meters answer";
    deselect(baud);
    return false;
  }
  sendLong(buildSetPrimaryFrame(ADDR_SECONDARY, newAddress));
  int b = readByte(firstByteTimeout());
  drain(interByteTimeout());
  deselect(baud);
  if (b != ACK) { err = b < 0 ? "no acknowledge to the new address" : "unexpected answer"; return false; }
  delay(200);  // some meters store the address in EEPROM first
  Telegram t;
  if (!readMeter(newAddress, baud, t, err)) { err = "meter acknowledged but does not answer at the new address: " + err; return false; }
  if (t.idBcd != s.id) { err = "another meter answers at the new address"; return false; }
  err = "";
  return true;
}

}  // namespace mbus
