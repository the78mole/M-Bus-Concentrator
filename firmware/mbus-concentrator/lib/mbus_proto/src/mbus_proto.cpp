#include "mbus_proto.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace mbus {

// --- helpers ------------------------------------------------------------------

static std::string hexByte(uint8_t v) {
  char b[3];
  snprintf(b, sizeof(b), "%02x", v);
  return b;
}

static std::string two(int v) {
  char b[4];
  snprintf(b, sizeof(b), "%02d", v);
  return b;
}

std::string toHex(const uint8_t *p, size_t n) {
  std::string s;
  s.reserve(n * 3);
  char tmp[4];
  for (size_t i = 0; i < n; i++) {
    snprintf(tmp, sizeof(tmp), i ? " %02X" : "%02X", p[i]);
    s += tmp;
  }
  return s;
}

std::string manufacturerCode(uint16_t m) {
  char s[4] = {(char)(((m >> 10) & 0x1F) + 64), (char)(((m >> 5) & 0x1F) + 64), (char)((m & 0x1F) + 64), 0};
  return s;
}

static uint32_t bcdToUint(const uint8_t *p, size_t n) {
  uint32_t v = 0;
  for (int i = (int)n - 1; i >= 0; i--) v = v * 100 + (p[i] >> 4) * 10 + (p[i] & 0x0F);
  return v;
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

// --- frames -------------------------------------------------------------------

void buildShortFrame(uint8_t c, uint8_t a, uint8_t out[5]) {
  out[0] = 0x10;
  out[1] = c;
  out[2] = a;
  out[3] = (uint8_t)(c + a);
  out[4] = 0x16;
}

size_t longFrameLength(const uint8_t *h) {
  if (h[0] != 0x68 || h[3] != 0x68 || h[1] != h[2] || h[1] < 3) return 0;
  return 4 + (size_t)h[1] + 2;
}

bool checkLongFrame(const uint8_t *buf, size_t len, std::string &err) {
  if (len < 9) { err = "frame too short"; return false; }
  size_t expected = longFrameLength(buf);
  if (!expected) { err = "bad header"; return false; }
  if (len != expected) { err = "length mismatch"; return false; }
  uint8_t sum = 0;
  for (size_t i = 4; i < 4 + (size_t)buf[1]; i++) sum += buf[i];
  if (buf[4 + buf[1]] != sum) { err = "checksum"; return false; }
  if (buf[len - 1] != 0x16) { err = "missing stop byte"; return false; }
  return true;
}

// --- VIF tables -----------------------------------------------------------------

enum Kind { NUMBER, DATE, DATETIME, IDENT };

struct VifInfo {
  std::string name;
  std::string unit;
  double scale = 1;
  Kind kind = NUMBER;
};

static const char *timeUnit(uint8_t nn) {
  static const char *u[] = {"s", "min", "h", "d"};
  return u[nn & 3];
}

static double p10(int e) { return std::pow(10.0, e); }

static VifInfo primaryVif(uint8_t v) {
  VifInfo i;
  int n = v & 0x07;
  int n2 = v & 0x03;
  if ((v & 0x78) == 0x00) { i.name = "Energy"; i.unit = "kWh"; i.scale = p10(n - 6); }
  else if ((v & 0x78) == 0x08) { i.name = "Energy"; i.unit = "MJ"; i.scale = p10(n - 6); }
  else if ((v & 0x78) == 0x10) { i.name = "Volume"; i.unit = "m³"; i.scale = p10(n - 6); }
  else if ((v & 0x78) == 0x18) { i.name = "Mass"; i.unit = "kg"; i.scale = p10(n - 3); }
  else if ((v & 0x7C) == 0x20) { i.name = "On time"; i.unit = timeUnit(v); }
  else if ((v & 0x7C) == 0x24) { i.name = "Operating time"; i.unit = timeUnit(v); }
  else if ((v & 0x78) == 0x28) { i.name = "Power"; i.unit = "W"; i.scale = p10(n - 3); }
  else if ((v & 0x78) == 0x30) { i.name = "Power"; i.unit = "kJ/h"; i.scale = p10(n - 3); }
  else if ((v & 0x78) == 0x38) { i.name = "Volume flow"; i.unit = "m³/h"; i.scale = p10(n - 6); }
  else if ((v & 0x78) == 0x40) { i.name = "Volume flow"; i.unit = "m³/min"; i.scale = p10(n - 7); }
  else if ((v & 0x78) == 0x48) { i.name = "Volume flow"; i.unit = "m³/s"; i.scale = p10(n - 9); }
  else if ((v & 0x78) == 0x50) { i.name = "Mass flow"; i.unit = "kg/h"; i.scale = p10(n - 3); }
  else if ((v & 0x7C) == 0x58) { i.name = "Flow temperature"; i.unit = "°C"; i.scale = p10(n2 - 3); }
  else if ((v & 0x7C) == 0x5C) { i.name = "Return temperature"; i.unit = "°C"; i.scale = p10(n2 - 3); }
  else if ((v & 0x7C) == 0x60) { i.name = "Temperature difference"; i.unit = "K"; i.scale = p10(n2 - 3); }
  else if ((v & 0x7C) == 0x64) { i.name = "External temperature"; i.unit = "°C"; i.scale = p10(n2 - 3); }
  else if ((v & 0x7C) == 0x68) { i.name = "Pressure"; i.unit = "bar"; i.scale = p10(n2 - 3); }
  else if (v == 0x6C) { i.name = "Date"; i.kind = DATE; }
  else if (v == 0x6D) { i.name = "Date/time"; i.kind = DATETIME; }
  else if (v == 0x6E) { i.name = "HCA units"; }
  else if ((v & 0x7C) == 0x70) { i.name = "Averaging duration"; i.unit = timeUnit(v); }
  else if ((v & 0x7C) == 0x74) { i.name = "Actuality duration"; i.unit = timeUnit(v); }
  else if (v == 0x78) { i.name = "Fabrication number"; i.kind = IDENT; }
  else if (v == 0x79) { i.name = "Enhanced identification"; i.kind = IDENT; }
  else if (v == 0x7A) { i.name = "Bus address"; }
  else { i.name = "VIF 0x" + hexByte(v); }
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
    case 0x10: i.name = "Customer location"; i.kind = IDENT; break;
    case 0x11: i.name = "Customer"; i.kind = IDENT; break;
    case 0x16: i.name = "Password"; break;
    case 0x17: i.name = "Error flags"; break;
    case 0x1A: i.name = "Digital output"; break;
    case 0x1B: i.name = "Digital input"; break;
    case 0x1C: i.name = "Baud rate"; break;
    case 0x3A: i.name = "Dimensionless"; break;
    default: i.name = "VIF FD 0x" + hexByte(v & 0x7F);
  }
  return i;
}

static VifInfo extVifFB(uint8_t v) {
  VifInfo i;
  int c = v & 0x7F;
  if ((c & 0x7E) == 0x00) { i.name = "Energy"; i.unit = "MWh"; i.scale = p10((c & 1) - 1); }
  else if ((c & 0x7E) == 0x08) { i.name = "Energy"; i.unit = "GJ"; i.scale = p10((c & 1) - 1); }
  else if ((c & 0x7E) == 0x10) { i.name = "Volume"; i.unit = "m³"; i.scale = p10((c & 1) + 2); }
  else if ((c & 0x7E) == 0x18) { i.name = "Mass"; i.unit = "t"; i.scale = p10((c & 1) + 2); }
  else if ((c & 0x7E) == 0x28) { i.name = "Power"; i.unit = "MW"; i.scale = p10((c & 1) - 1); }
  else if ((c & 0x7E) == 0x30) { i.name = "Power"; i.unit = "GJ/h"; i.scale = p10((c & 1) - 1); }
  else if ((c & 0x7C) == 0x58) { i.name = "Flow temperature"; i.unit = "°F"; i.scale = p10((c & 3) - 3); }
  else if ((c & 0x7C) == 0x5C) { i.name = "Return temperature"; i.unit = "°F"; i.scale = p10((c & 3) - 3); }
  else { i.name = "VIF FB 0x" + hexByte((uint8_t)c); }
  return i;
}

static std::string decodeDate(const uint8_t *p) {
  int day = p[0] & 0x1F, month = p[1] & 0x0F;
  int year = ((p[0] & 0xE0) >> 5) | ((p[1] & 0xF0) >> 1);
  return std::to_string(2000 + year) + "-" + two(month) + "-" + two(day);
}

static std::string decodeDateTime(const uint8_t *p) {
  int minute = p[0] & 0x3F, hour = p[1] & 0x1F;
  int day = p[2] & 0x1F, month = p[3] & 0x0F;
  int year = ((p[2] & 0xE0) >> 5) | ((p[3] & 0xF0) >> 1);
  return std::to_string(2000 + year) + "-" + two(month) + "-" + two(day) + " " + two(hour) + ":" + two(minute);
}

// --- records ------------------------------------------------------------------

bool parseRecords(const uint8_t *d, size_t n, std::vector<Record> &out) {
  static const int8_t dataLen[16] = {0, 1, 2, 3, 4, 4, 6, 8, 0, 1, 2, 3, 4, -1, 6, 0};
  size_t i = 0;
  bool more = false;
  while (i < n) {
    uint8_t dif = d[i++];
    if (dif == 0x2F) continue;  // idle filler
    if (dif == 0x0F || dif == 0x1F) {
      if (dif == 0x1F) more = true;
      if (i < n) {
        Record r;
        r.name = "Manufacturer specific";
        r.text = toHex(d + i, n - i);
        out.push_back(r);
      }
      break;
    }
    Record r;
    r.function = (dif >> 4) & 0x03;
    r.storage = (dif >> 6) & 0x01;
    bool ext = dif & 0x80;
    int shift = 1, tshift = 0, sshift = 0;
    while (ext && i < n) {
      uint8_t dife = d[i++];
      r.storage |= (uint32_t)(dife & 0x0F) << shift;
      r.tariff |= ((dife >> 4) & 0x03) << tshift;
      r.subunit |= ((dife >> 6) & 0x01) << sshift;
      shift += 4;
      tshift += 2;
      sshift += 1;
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
      // plain text VIF: length + ASCII (last character first)
      if (i >= n) break;
      uint8_t len = d[i++];
      if (i + len > n) break;
      std::string u;
      for (int k = len - 1; k >= 0; k--) u += (char)d[i + k];
      i += len;
      vi.unit = u;
      vi.name = "Value";
      ext = vif & 0x80;
    } else if ((vif & 0x7F) == 0x7F) {
      vi.name = "Manufacturer specific VIF";
      ext = vif & 0x80;
    } else {
      vi = primaryVif(vif & 0x7F);
      ext = vif & 0x80;
    }
    while (ext && i < n) ext = d[i++] & 0x80;  // orthogonal VIFE: skipped

    uint8_t code = dif & 0x0F;
    int len = dataLen[code];
    r.name = vi.name;
    if (code == 0x0D) {  // variable length
      if (i >= n) break;
      uint8_t lvar = d[i++];
      if (lvar <= 0xBF) {
        len = lvar;
        if (i + len > n) break;
        for (int k = len - 1; k >= 0; k--) r.text += (char)d[i + k];
      } else if (lvar <= 0xEF) {  // C0..DF BCD, E0..EF binary: keep as hex
        len = lvar & 0x0F;
        if (i + len > n) break;
        r.text = toHex(d + i, len);
      } else {
        break;  // unsupported, stop parsing
      }
      i += len;
      out.push_back(r);
      continue;
    }
    if (i + len > n) break;
    const uint8_t *p = d + i;
    i += len;
    if (code == 0x00 || code == 0x08) continue;  // no data / selection for readout
    r.unit = vi.unit;

    if (vi.kind == DATE && len == 2) { r.text = decodeDate(p); r.unit.clear(); out.push_back(r); continue; }
    if ((vi.kind == DATETIME || vi.kind == DATE) && len == 4) {
      r.text = decodeDateTime(p);
      r.unit.clear();
      out.push_back(r);
      continue;
    }

    bool bcd = code >= 0x09 && code <= 0x0E;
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
      for (int k = len - 1; k >= 0; k--) v = (int64_t)((uint64_t)v << 8) | p[k];
      if (len < 8 && (p[len - 1] & 0x80)) v -= ((int64_t)1 << (8 * len));  // sign extend
      val = (double)v;
    }
    if (!valid) {
      r.text = toHex(p, len);
      r.unit.clear();
      out.push_back(r);
      continue;
    }
    if (vi.kind == IDENT) {
      r.text = std::to_string((uint64_t)val);
      r.unit.clear();
    } else {
      r.value = val * vi.scale;
      r.isNumber = true;
    }
    out.push_back(r);
  }
  return more;
}

bool decodeLongFrame(const uint8_t *buf, size_t len, Telegram &t, bool &more, std::string &err) {
  more = false;
  if (!checkLongFrame(buf, len, err)) return false;
  uint8_t L = buf[1];
  uint8_t ci = buf[6];
  const uint8_t *data = buf + 7;
  size_t dataLen = L - 3;
  bool first = t.frames == 0;
  if (ci == 0x72 || ci == 0x76) {
    if (dataLen < 12) { err = "short header"; return false; }
    if (first) {
      t.address = buf[5];
      t.id = bcdToUint(data, 4);
      t.manufacturer = manufacturerCode((uint16_t)(data[4] | (data[5] << 8)));
      t.version = data[6];
      t.medium = data[7];
      t.access = data[8];
      t.status = data[9];
    }
    data += 12;
    dataLen -= 12;
  } else if (ci == 0x78) {
    if (first) t.address = buf[5];
  } else {
    err = "unsupported CI 0x" + hexByte(ci);
    return false;
  }
  if (!t.raw.empty()) t.raw += "\n";
  t.raw += toHex(buf, len);
  t.frames++;
  more = parseRecords(data, dataLen, t.records);
  return true;
}

}  // namespace mbus
