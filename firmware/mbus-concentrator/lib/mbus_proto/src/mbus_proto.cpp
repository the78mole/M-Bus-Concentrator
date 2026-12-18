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

struct MediumName {
  uint8_t code;
  const char *name;
};

static const MediumName MEDIA[] = {
    {0x00, "Other"},          {0x01, "Oil"},
    {0x02, "Electricity"},    {0x03, "Gas"},
    {0x04, "Heat (outlet)"},  {0x05, "Steam"},
    {0x06, "Warm water"},     {0x07, "Water"},
    {0x08, "Heat cost allocator"}, {0x09, "Compressed air"},
    {0x0A, "Cooling (outlet)"}, {0x0B, "Cooling (inlet)"},
    {0x0C, "Heat (inlet)"},   {0x0D, "Heat/Cooling"},
    {0x0E, "Bus/System"},     {0x15, "Hot water"},
    {0x16, "Cold water"},     {0x17, "Dual water"},
    {0x18, "Pressure"},       {0x19, "A/D converter"},
};

const char *mediumName(uint8_t m) {
  for (const auto &e : MEDIA)
    if (e.code == m) return e.name;
  return "Unknown";
}

// --- frames -------------------------------------------------------------------

void buildShortFrame(uint8_t c, uint8_t a, uint8_t out[5]) {
  out[0] = 0x10;
  out[1] = c;
  out[2] = a;
  out[3] = (uint8_t)(c + a);
  out[4] = 0x16;
}

std::vector<uint8_t> buildLongFrame(uint8_t c, uint8_t a, uint8_t ci, const uint8_t *data, size_t n) {
  std::vector<uint8_t> f;
  uint8_t L = (uint8_t)(n + 3);
  f.reserve(n + 9);
  f.insert(f.end(), {0x68, L, L, 0x68, c, a, ci});
  f.insert(f.end(), data, data + n);
  uint8_t cs = (uint8_t)(c + a + ci);
  for (size_t i = 0; i < n; i++) cs = (uint8_t)(cs + data[i]);
  f.push_back(cs);
  f.push_back(0x16);
  return f;
}

std::vector<uint8_t> buildSelectFrame(const SecondaryAddress &s) {
  const uint8_t d[8] = {(uint8_t)s.id, (uint8_t)(s.id >> 8), (uint8_t)(s.id >> 16), (uint8_t)(s.id >> 24),
                        (uint8_t)s.manufacturer, (uint8_t)(s.manufacturer >> 8), s.version, s.medium};
  return buildLongFrame(C_SND_UD, ADDR_SECONDARY, CI_SELECT, d, sizeof d);
}

std::vector<uint8_t> buildSetPrimaryFrame(uint8_t address, uint8_t newAddress) {
  const uint8_t d[3] = {0x01, 0x7A, newAddress};
  return buildLongFrame(C_SND_UD, address, CI_DATA_SEND, d, sizeof d);
}

SecondaryAddress secondaryOf(const Telegram &t) {
  SecondaryAddress s;
  s.id = t.idBcd;
  s.manufacturer = t.manufacturerId;
  s.version = t.version;
  s.medium = t.medium;
  return s;
}

std::string formatSecondary(const SecondaryAddress &s) {
  static const char *H = "0123456789ABCDEF";
  std::string o;
  for (int sh = 28; sh >= 0; sh -= 4) o += H[(s.id >> sh) & 0xF];
  const uint8_t rest[4] = {(uint8_t)s.manufacturer, (uint8_t)(s.manufacturer >> 8), s.version, s.medium};
  for (uint8_t b : rest) { o += H[b >> 4]; o += H[b & 0xF]; }
  return o;
}

bool parseSecondary(const std::string &str, SecondaryAddress &out) {
  if (str.size() != 16) return false;
  uint8_t n[16];
  for (int i = 0; i < 16; i++) {
    char ch = str[i];
    if (ch >= '0' && ch <= '9') n[i] = ch - '0';
    else if (ch >= 'A' && ch <= 'F') n[i] = ch - 'A' + 10;
    else if (ch >= 'a' && ch <= 'f') n[i] = ch - 'a' + 10;
    else return false;
  }
  SecondaryAddress s;
  s.id = 0;
  for (int i = 0; i < 8; i++) {
    if (n[i] > 9 && n[i] != 0xF) return false;  // BCD digit or wildcard
    s.id = (s.id << 4) | n[i];
  }
  s.manufacturer = (uint16_t)((n[8] << 4 | n[9]) | ((n[10] << 4 | n[11]) << 8));
  s.version = (uint8_t)(n[12] << 4 | n[13]);
  s.medium = (uint8_t)(n[14] << 4 | n[15]);
  out = s;
  return true;
}

uint32_t bcdToUint32(uint32_t bcd) {
  uint32_t v = 0;
  for (int sh = 28; sh >= 0; sh -= 4) v = v * 10 + ((bcd >> sh) & 0xF);
  return v;
}

void setIdDigit(SecondaryAddress &s, int pos, uint8_t value) {
  int sh = 28 - 4 * pos;
  s.id = (s.id & ~(0xFu << sh)) | ((uint32_t)(value & 0xF) << sh);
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

static double p10(int e) { return std::pow(10.0, e); }

// One row per VIF range: (vif & mask) == code. The bits outside the mask are the
// exponent n: scale = 10^(n + exp). Time units take the two low bits instead
// (s, min, h, d) and have no scale.
struct VifEntry {
  uint8_t mask;
  uint8_t code;
  const char *name;
  const char *unit;  // TIME_UNIT (nullptr): s/min/h/d from the low two bits
  int8_t exp;
  Kind kind;
};
static const char *const TIME_UNIT = nullptr;  // not "": literals may be pooled
static const char *const TIME_UNITS[] = {"s", "min", "h", "d"};

// EN 13757-3 table 10: primary VIFs
static const VifEntry VIF_PRIMARY[] = {
    {0x78, 0x00, "Energy", "kWh", -6, NUMBER},
    {0x78, 0x08, "Energy", "MJ", -6, NUMBER},
    {0x78, 0x10, "Volume", "m³", -6, NUMBER},
    {0x78, 0x18, "Mass", "kg", -3, NUMBER},
    {0x7C, 0x20, "On time", TIME_UNIT, 0, NUMBER},
    {0x7C, 0x24, "Operating time", TIME_UNIT, 0, NUMBER},
    {0x78, 0x28, "Power", "W", -3, NUMBER},
    {0x78, 0x30, "Power", "kJ/h", -3, NUMBER},
    {0x78, 0x38, "Volume flow", "m³/h", -6, NUMBER},
    {0x78, 0x40, "Volume flow", "m³/min", -7, NUMBER},
    {0x78, 0x48, "Volume flow", "m³/s", -9, NUMBER},
    {0x78, 0x50, "Mass flow", "kg/h", -3, NUMBER},
    {0x7C, 0x58, "Flow temperature", "°C", -3, NUMBER},
    {0x7C, 0x5C, "Return temperature", "°C", -3, NUMBER},
    {0x7C, 0x60, "Temperature difference", "K", -3, NUMBER},
    {0x7C, 0x64, "External temperature", "°C", -3, NUMBER},
    {0x7C, 0x68, "Pressure", "bar", -3, NUMBER},
    {0x7F, 0x6C, "Date", "", 0, DATE},
    {0x7F, 0x6D, "Date/time", "", 0, DATETIME},
    {0x7F, 0x6E, "HCA units", "", 0, NUMBER},
    {0x7C, 0x70, "Averaging duration", TIME_UNIT, 0, NUMBER},
    {0x7C, 0x74, "Actuality duration", TIME_UNIT, 0, NUMBER},
    {0x7F, 0x78, "Fabrication number", "", 0, IDENT},
    {0x7F, 0x79, "Enhanced identification", "", 0, IDENT},
    {0x7F, 0x7A, "Bus address", "", 0, NUMBER},
};

// Table 14: extension FD (selection)
static const VifEntry VIF_FD[] = {
    {0x7F, 0x08, "Access number", "", 0, NUMBER},
    {0x7F, 0x09, "Medium", "", 0, NUMBER},
    {0x7F, 0x0A, "Manufacturer", "", 0, NUMBER},
    {0x7F, 0x0B, "Parameter set", "", 0, NUMBER},
    {0x7F, 0x0C, "Model/version", "", 0, NUMBER},
    {0x7F, 0x0D, "Hardware version", "", 0, NUMBER},
    {0x7F, 0x0E, "Firmware version", "", 0, NUMBER},
    {0x7F, 0x0F, "Software version", "", 0, NUMBER},
    {0x7F, 0x10, "Customer location", "", 0, IDENT},
    {0x7F, 0x11, "Customer", "", 0, IDENT},
    {0x7F, 0x16, "Password", "", 0, NUMBER},
    {0x7F, 0x17, "Error flags", "", 0, NUMBER},
    {0x7F, 0x1A, "Digital output", "", 0, NUMBER},
    {0x7F, 0x1B, "Digital input", "", 0, NUMBER},
    {0x7F, 0x1C, "Baud rate", "", 0, NUMBER},
    {0x7F, 0x3A, "Dimensionless", "", 0, NUMBER},
};

// Table 12: extension FB (e.g. Landis+Gyr MWh)
static const VifEntry VIF_FB[] = {
    {0x7E, 0x00, "Energy", "MWh", -1, NUMBER},
    {0x7E, 0x08, "Energy", "GJ", -1, NUMBER},
    {0x7E, 0x10, "Volume", "m³", 2, NUMBER},
    {0x7E, 0x18, "Mass", "t", 2, NUMBER},
    {0x7E, 0x28, "Power", "MW", -1, NUMBER},
    {0x7E, 0x30, "Power", "GJ/h", -1, NUMBER},
    {0x7C, 0x58, "Flow temperature", "°F", -3, NUMBER},
    {0x7C, 0x5C, "Return temperature", "°F", -3, NUMBER},
};

template <size_t N>
static VifInfo lookupVif(const VifEntry (&table)[N], uint8_t v, const char *unknownPrefix) {
  VifInfo i;
  uint8_t c = v & 0x7F;
  for (const auto &e : table) {
    if ((c & e.mask) != e.code) continue;
    i.name = e.name;
    i.kind = e.kind;
    if (e.unit == TIME_UNIT) {
      i.unit = TIME_UNITS[c & 3];
    } else {
      i.unit = e.unit;
      i.scale = p10((c & ~e.mask & 0x7F) + e.exp);
    }
    return i;
  }
  i.name = std::string(unknownPrefix) + hexByte(c);
  return i;
}

static VifInfo primaryVif(uint8_t v) { return lookupVif(VIF_PRIMARY, v, "VIF 0x"); }
static VifInfo extVifFD(uint8_t v) { return lookupVif(VIF_FD, v, "VIF FD 0x"); }
static VifInfo extVifFB(uint8_t v) { return lookupVif(VIF_FB, v, "VIF FB 0x"); }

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
      t.idBcd = (uint32_t)data[0] | ((uint32_t)data[1] << 8) | ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
      t.manufacturerId = (uint16_t)(data[4] | (data[5] << 8));
      t.manufacturer = manufacturerCode(t.manufacturerId);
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
  t.raw.insert(t.raw.end(), buf, buf + len);
  t.frames++;
  more = parseRecords(data, dataLen, t.records);
  return true;
}

bool decodeFrames(const uint8_t *buf, size_t len, Telegram &t, std::string &err) {
  t = Telegram();
  size_t pos = 0;
  while (pos + 4 <= len) {
    size_t n = longFrameLength(buf + pos);
    if (!n || pos + n > len) { err = "bad frame in raw data"; return false; }
    bool more = false;
    if (!decodeLongFrame(buf + pos, n, t, more, err)) return false;
    pos += n;
  }
  return t.frames > 0;
}

std::string rawHex(const Telegram &t) {
  std::string s;
  size_t pos = 0;
  while (pos + 4 <= t.raw.size()) {
    size_t n = longFrameLength(t.raw.data() + pos);
    if (!n || pos + n > t.raw.size()) break;
    if (!s.empty()) s += "\n";
    s += toHex(t.raw.data() + pos, n);
    pos += n;
  }
  return s;
}

}  // namespace mbus
