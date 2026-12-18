#include "mbus.h"

namespace mbus {

static HardwareSerial &port = Serial1;
static int g_rx = -1, g_tx = -1;
static uint32_t g_baud = 0;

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
    if (c >= 0) return c;
    vTaskDelay(1);
  }
  return -1;
}

static void sendShort(uint8_t c, uint8_t a) {
  uint8_t f[5];
  buildShortFrame(c, a, f);
  while (port.available()) port.read();
  port.write(f, sizeof(f));
  port.flush();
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

bool sndNke(uint8_t address, uint32_t baud) {
  setBaud(baud);
  sendShort(C_SND_NKE, address);
  int b = readByte(firstByteTimeout());
  // let possible collisions / garbage settle
  uint32_t t = millis();
  while (millis() - t < 20) {
    if (port.read() >= 0) t = millis();
    vTaskDelay(1);
  }
  return b == ACK;
}

bool readMeter(uint8_t address, uint32_t baud, Telegram &out, String &err) {
  static uint8_t buf[300];
  out = Telegram();
  out.address = address;
  setBaud(baud);
  sndNke(address, baud);  // resets FCB; some meters do not ACK, so ignore the result

  uint8_t c = C_REQ_UD2 | FCB;  // first REQ_UD2 after SND_NKE uses FCB=1
  for (int frame = 0; frame < 8; frame++) {
    bool ok = false;
    bool more = false;
    for (int attempt = 0; attempt < 2 && !ok; attempt++) {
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
  out.address = address;
  err = "";
  return true;
}

}  // namespace mbus
