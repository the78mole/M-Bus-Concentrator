#include "mbus.h"

#include <math.h>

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

// --- low level --------------------------------------------------------------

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

static void flushInput() {
  while (port.available()) port.read();
}

static void sendShort(uint8_t c, uint8_t a) {
  uint8_t f[5] = {0x10, c, a, (uint8_t)(c + a), 0x16};
  flushInput();
  port.write(f, sizeof(f));
  port.flush();
}

// Reads a long/control frame (68 L L 68 ... CS 16). Returns payload length or -1.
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
  if (buf[1] != buf[2] || buf[3] != 0x68) { err = "bad header"; return -1; }
  size_t total = 4 + buf[1] + 2;
  if (total > max) { err = "frame too long"; return -1; }
  for (size_t i = 4; i < total; i++) {
    b = readByte(interByteTimeout());
    if (b < 0) { err = "data timeout"; return -1; }
    buf[i] = (uint8_t)b;
  }
  uint8_t sum = 0;
  for (size_t i = 4; i < 4 + buf[1]; i++) sum += buf[i];
  if (buf[4 + buf[1]] != sum) { err = "checksum"; return -1; }
  if (buf[total - 1] != 0x16) { err = "missing stop byte"; return -1; }
  return (int)total;
}

bool sndNke(uint8_t address, uint32_t baud) {
  setBaud(baud);
  sendShort(0x40, address);
  int b = readByte(firstByteTimeout());
  // let possible collisions / garbage settle
  uint32_t t = millis();
  while (millis() - t < 20) { if (port.read() >= 0) t = millis(); vTaskDelay(1); }
  return b == 0xE5;
}

// --- decoding helpers ---------------------------------------------------------

static String manufacturerCode(uint16_t m) {
  char s[4] = {(char)(((m >> 10) & 0x1F) + 64), (char)(((m >> 5) & 0x1F) + 64), (char)((m & 0x1F) + 64), 0};
  return String(s);
}

static uint32_t bcdToUint(const uint8_t *p, size_t n) {
  uint32_t v = 0;
  for (int i = (int)n - 1; i >= 0; i--) v = v * 100 + (p[i] >> 4) * 10 + (p[i] & 0x0F);
  return v;
}

static String hex(const uint8_t *p, size_t n) {
  String s;
  s.reserve(n * 3);
  char tmp[4];
  for (size_t i = 0; i < n; i++) {
    snprintf(tmp, sizeof(tmp), i ? " %02X" : "%02X", p[i]);
    s += tmp;
  }
  return s;
}

const char *mediumName(uint8_t m) {
  switch (m) {
    case 0x00: return "Other";
    case 0x01: return "Oil";
    case 0x02: return "Electricity";
    case 0x03: return "Gas";
    case 0x04: return "Heat (outlet)";
    case 0x05: return "Steam";
    case 0x06: return "Warm water";
    case 0x07: return "Water";
    case 0x08: return "Heat cost allocator";
    case 0x09: return "Compressed air";
    case 0x0A: return "Cooling (outlet)";
    case 0x0B: return "Cooling (inlet)";
    case 0x0C: return "Heat (inlet)";
    case 0x0D: return "Heat/Cooling";
    case 0x0E: return "Bus/System";
    case 0x15: return "Hot water";
    case 0x16: return "Cold water";
    case 0x17: return "Dual water";
    case 0x18: return "Pressure";
    case 0x19: return "A/D converter";
    default: return "Unknown";
  }
}

enum Kind { NUMBER, DATE, DATETIME, IDENT, TEXT };

struct VifInfo {
  String name;
  String unit;
  double scale = 1;
  Kind kind = NUMBER;
};

static const char *timeUnit(uint8_t nn) {
  static const char *u[] = {"s", "min", "h", "d"};
  return u[nn & 3];
}

static VifInfo primaryVif(uint8_t v) {
  VifInfo i;
  uint8_t n = v & 0x07;
  if ((v & 0x78) == 0x00) { i.name = "Energy"; i.unit = "kWh"; i.scale = pow(10, n - 3) / 1000.0; }
  else if ((v & 0x78) == 0x08) { i.name = "Energy"; i.unit = "MJ"; i.scale = pow(10, n) / 1e6; }
  else if ((v & 0x78) == 0x10) { i.name = "Volume"; i.unit = "m³"; i.scale = pow(10, n - 6); }
  else if ((v & 0x78) == 0x18) { i.name = "Mass"; i.unit = "kg"; i.scale = pow(10, n - 3); }
  else if ((v & 0x7C) == 0x20) { i.name = "On time"; i.unit = timeUnit(v); }
  else if ((v & 0x7C) == 0x24) { i.name = "Operating time"; i.unit = timeUnit(v); }
  else if ((v & 0x78) == 0x28) { i.name = "Power"; i.unit = "W"; i.scale = pow(10, n - 3); }
  else if ((v & 0x78) == 0x30) { i.name = "Power"; i.unit = "kJ/h"; i.scale = pow(10, n) / 1000.0; }
  else if ((v & 0x78) == 0x38) { i.name = "Volume flow"; i.unit = "m³/h"; i.scale = pow(10, n - 6); }
  else if ((v & 0x78) == 0x40) { i.name = "Volume flow"; i.unit = "m³/min"; i.scale = pow(10, n - 7); }
  else if ((v & 0x78) == 0x48) { i.name = "Volume flow"; i.unit = "m³/s"; i.scale = pow(10, n - 9); }
  else if ((v & 0x78) == 0x50) { i.name = "Mass flow"; i.unit = "kg/h"; i.scale = pow(10, n - 3); }
  else if ((v & 0x7C) == 0x58) { i.name = "Flow temperature"; i.unit = "°C"; i.scale = pow(10, (v & 3) - 3); }
  else if ((v & 0x7C) == 0x5C) { i.name = "Return temperature"; i.unit = "°C"; i.scale = pow(10, (v & 3) - 3); }
  else if ((v & 0x7C) == 0x60) { i.name = "Temperature difference"; i.unit = "K"; i.scale = pow(10, (v & 3) - 3); }
  else if ((v & 0x7C) == 0x64) { i.name = "External temperature"; i.unit = "°C"; i.scale = pow(10, (v & 3) - 3); }
  else if ((v & 0x7C) == 0x68) { i.name = "Pressure"; i.unit = "bar"; i.scale = pow(10, (v & 3) - 3); }
  else if (v == 0x6C) { i.name = "Date"; i.kind = DATE; }
  else if (v == 0x6D) { i.name = "Date/time"; i.kind = DATETIME; }
  else if (v == 0x6E) { i.name = "HCA units"; }
  else if ((v & 0x7C) == 0x70) { i.name = "Averaging duration"; i.unit = timeUnit(v); }
  else if ((v & 0x7C) == 0x74) { i.name = "Actuality duration"; i.unit = timeUnit(v); }
  else if (v == 0x78) { i.name = "Fabrication number"; i.kind = IDENT; }
  else if (v == 0x79) { i.name = "Enhanced identification"; i.kind = IDENT; }
  else if (v == 0x7A) { i.name = "Bus address"; }
  else { i.name = "VIF 0x" + String(v, HEX); }
  return i;
}

static VifInfo extVifFD(uint8_t v) {
  VifInfo i;
  switch (v & 0x7F) {
    case 0x08: i.name = "Access number"; break;
    case 0x09: i.name = "Medium"; break;
    case 0x0A: i.name = "Manufacturer"; break;
    case 0x0B: i.name = "Parameter set"; break;
    case 0x0C: i.name = "Model/version"; break;
    case 0x0D: i.name = "Hardware version"; break;
    case 0x0E: i.name = "Firmware version"; break;
    case 0x0F: i.name = "Software version"; break;
    case 0x10: i.name = "Customer location"; i.kind = TEXT; break;
    case 0x11: i.name = "Customer"; i.kind = TEXT; break;
    case 0x16: i.name = "Password"; break;
    case 0x17: i.name = "Error flags"; break;
    case 0x1A: i.name = "Digital output"; break;
    case 0x1B: i.name = "Digital input"; break;
    case 0x1C: i.name = "Baud rate"; break;
    case 0x3A: i.name = "Dimensionless"; break;
    default: i.name = "VIF FD 0x" + String(v & 0x7F, HEX);
  }
  return i;
}

static VifInfo extVifFB(uint8_t v) {
  VifInfo i;
  uint8_t c = v & 0x7F;
  if ((c & 0x7E) == 0x00) { i.name = "Energy"; i.unit = "MWh"; i.scale = pow(10, (c & 1) - 1); }
  else if ((c & 0x7E) == 0x08) { i.name = "Energy"; i.unit = "GJ"; i.scale = pow(10, (c & 1) - 1); }
  else if ((c & 0x7E) == 0x10) { i.name = "Volume"; i.unit = "m³"; i.scale = pow(10, (c & 1) + 2); }
  else if ((c & 0x7E) == 0x18) { i.name = "Mass"; i.unit = "t"; i.scale = pow(10, (c & 1) + 2); }
  else if ((c & 0x7E) == 0x28) { i.name = "Power"; i.unit = "MW"; i.scale = pow(10, (c & 1) - 1); }
  else if ((c & 0x7E) == 0x30) { i.name = "Power"; i.unit = "GJ/h"; i.scale = pow(10, (c & 1) - 1); }
  else if ((c & 0x7C) == 0x58) { i.name = "Flow temperature"; i.unit = "°F"; i.scale = pow(10, (c & 3) - 3); }
  else if ((c & 0x7C) == 0x5C) { i.name = "Return temperature"; i.unit = "°F"; i.scale = pow(10, (c & 3) - 3); }
  else { i.name = "VIF FB 0x" + String(c, HEX); }
  return i;
}

static String two(int v) {
  char b[4];
  snprintf(b, sizeof(b), "%02d", v);
  return String(b);
}

static String decodeDate(const uint8_t *p) {
  int day = p[0] & 0x1F, month = p[1] & 0x0F;
  int year = ((p[0] & 0xE0) >> 5) | ((p[1] & 0xF0) >> 1);
  return String(2000 + year) + "-" + two(month) + "-" + two(day);
}

static String decodeDateTime(const uint8_t *p) {
  int minute = p[0] & 0x3F, hour = p[1] & 0x1F;
  int day = p[2] & 0x1F, month = p[3] & 0x0F;
  int year = ((p[2] & 0xE0) >> 5) | ((p[3] & 0xF0) >> 1);
  return String(2000 + year) + "-" + two(month) + "-" + two(day) + " " + two(hour) + ":" + two(minute);
}

// Parses variable data records. Returns true if DIF 0x1F (more records follow) was seen.
static bool parseRecords(const uint8_t *d, size_t n, std::vector<Record> &out) {
  static const int8_t dataLen[16] = {0, 1, 2, 3, 4, 4, 6, 8, 0, 1, 2, 3, 4, -1, 6, 0};
  size_t i = 0;
  bool more = false;
  while (i < n) {
    uint8_t dif = d[i++];
    if (dif == 0x2F) continue;  // idle filler
    if (dif == 0x0F || dif == 0x1F) {
      if (dif == 0x1F) more = true;
      if (i < n) {
        Record r{};
        r.name = "Manufacturer specific";
        r.text = hex(d + i, n - i);
        out.push_back(r);
      }
      break;
    }
    Record r{};
    r.function = (dif >> 4) & 0x03;
    r.storage = (dif >> 6) & 0x01;
    uint8_t ext = dif & 0x80;
    int shift = 1, tshift = 0, sshift = 0;
    while (ext && i < n) {
      uint8_t dife = d[i++];
      r.storage |= (uint32_t)(dife & 0x0F) << shift;
      r.tariff |= ((dife >> 4) & 0x03) << tshift;
      r.subunit |= ((dife >> 6) & 0x01) << sshift;
      shift += 4; tshift += 2; sshift += 1;
      ext = dife & 0x80;
    }
    if (i >= n) break;
    uint8_t vif = d[i++];
    VifInfo vi;
    if (vif == 0xFD || vif == 0xFB) {
      if (i >= n) break;
      uint8_t v2 = d[i++];
      vi = (vif == 0xFD) ? extVifFD(v2) : extVifFB(v2);
      ext = v2 & 0x80;
    } else if ((vif & 0x7F) == 0x7C) {
      // plain text VIF: length + ASCII (reversed)
      if (i >= n) break;
      uint8_t len = d[i++];
      String u;
      for (int k = len - 1; k >= 0 && i + k < n; k--) u += (char)d[i + k];
      i += len;
      vi.name = u;
      ext = vif & 0x80;
    } else if ((vif & 0x7F) == 0x7F || vif == 0xFF) {
      vi.name = "Manufacturer specific VIF";
      ext = vif & 0x80;
    } else {
      vi = primaryVif(vif & 0x7F);
      ext = vif & 0x80;
    }
    while (ext && i < n) ext = d[i++] & 0x80;  // orthogonal VIFE: skipped

    uint8_t code = dif & 0x0F;
    int len = dataLen[code];
    if (code == 0x0D) {  // variable length
      if (i >= n) break;
      uint8_t lvar = d[i++];
      if (lvar <= 0xBF) {
        String s;
        for (int k = lvar - 1; k >= 0; k--) if (i + k < n) s += (char)d[i + k];
        r.text = s;
        len = lvar;
      } else if (lvar >= 0xC0 && lvar <= 0xDF) {
        len = lvar & 0x0F;
        r.text = hex(d + i, min((size_t)len, n - i));
      } else if (lvar >= 0xE0 && lvar <= 0xEF) {
        len = lvar & 0x0F;
        r.text = hex(d + i, min((size_t)len, n - i));
      } else {
        break;  // unsupported, stop parsing
      }
      i += len;
      r.name = vi.name;
      out.push_back(r);
      continue;
    }
    if (i + len > n) break;
    const uint8_t *p = d + i;
    i += len;
    r.name = vi.name;
    r.unit = vi.unit;
    if (code == 0x00 || code == 0x08 || code == 0x0F) continue;

    bool bcd = code >= 0x09 && code <= 0x0E;
    if (vi.kind == DATE && len == 2) { r.text = decodeDate(p); r.unit = ""; out.push_back(r); continue; }
    if (vi.kind == DATETIME && len == 4) { r.text = decodeDateTime(p); r.unit = ""; out.push_back(r); continue; }
    if (vi.kind == DATE && len == 4) { r.text = decodeDateTime(p); r.unit = ""; out.push_back(r); continue; }

    double val = 0;
    bool valid = true;
    if (code == 0x05) {
      float f;
      memcpy(&f, p, 4);
      val = f;
    } else if (bcd) {
      bool neg = false;
      for (int k = len - 1; k >= 0; k--) {
        uint8_t hi = p[k] >> 4, lo = p[k] & 0x0F;
        if (k == len - 1 && hi == 0x0F) { neg = true; hi = 0; }
        if (hi > 9 || lo > 9) valid = false;
        val = val * 100 + hi * 10 + lo;
      }
      if (neg) val = -val;
    } else {
      int64_t v = 0;
      for (int k = len - 1; k >= 0; k--) v = (v << 8) | p[k];
      if (len < 8 && (p[len - 1] & 0x80)) v -= ((int64_t)1 << (8 * len));  // sign extend
      val = (double)v;
    }
    if (!valid) { r.text = hex(p, len); out.push_back(r); continue; }
    if (vi.kind == IDENT || vi.kind == TEXT) {
      r.text = String((uint64_t)val);
      r.unit = "";
    } else {
      r.value = val * vi.scale;
      r.isNumber = true;
    }
    out.push_back(r);
  }
  return more;
}

bool readMeter(uint8_t address, uint32_t baud, Telegram &out, String &err) {
  static uint8_t buf[300];
  out = Telegram();
  out.address = address;
  setBaud(baud);
  sndNke(address, baud);  // resets FCB; some meters do not ACK, so ignore result

  uint8_t c = 0x7B;  // REQ_UD2 with FCV=1, FCB=1 (first request after SND_NKE)
  for (int frame = 0; frame < 8; frame++) {
    int len = -1;
    for (int attempt = 0; attempt < 2 && len < 0; attempt++) {
      sendShort(c, address);
      len = readLongFrame(buf, sizeof(buf), err);
    }
    if (len < 0) {
      if (frame == 0) return false;
      err = "follow-up telegram " + String(frame + 1) + ": " + err;
      return !out.records.empty();
    }
    uint8_t L = buf[1];
    uint8_t ci = buf[6];
    const uint8_t *data = buf + 7;
    size_t dataLen = L - 3;
    if (frame) out.raw += "\n";
    out.raw += hex(buf, len);
    out.frames = frame + 1;
    if (ci == 0x72 || ci == 0x76) {
      if (dataLen < 12) { err = "short header"; return false; }
      if (frame == 0) {
        out.id = bcdToUint(data, 4);
        out.manufacturer = manufacturerCode(data[4] | (data[5] << 8));
        out.version = data[6];
        out.medium = data[7];
        out.access = data[8];
        out.status = data[9];
      }
      data += 12;
      dataLen -= 12;
    } else if (ci != 0x78) {
      err = "unsupported CI 0x" + String(ci, HEX);
      return frame > 0;
    }
    bool more = parseRecords(data, dataLen, out.records);
    if (!more) break;
    c ^= 0x20;  // toggle FCB for the next telegram
  }
  err = "";
  return true;
}

}  // namespace mbus
