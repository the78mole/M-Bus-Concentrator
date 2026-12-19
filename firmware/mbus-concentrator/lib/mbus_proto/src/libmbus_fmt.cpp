// Port of the libmbus record formatting (rscada/libmbus mbus-protocol.c, BSD-3-Clause):
// mbus_data_variable_parse, mbus_vib_unit_lookup, mbus_data_record_decode and the
// header/record XML fields. Lookups are data tables; the strings, including libmbus'
// spacing quirks ("Volume (1e-2  m^3)"), must stay byte-identical to libmbus.
#include "libmbus_fmt.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <vector>

#include "mbus_proto.h"

namespace mbus {
namespace libmbus {

namespace {

std::string fmt(const char *f, ...) __attribute__((format(printf, 1, 2)));
std::string fmt(const char *f, ...) {
  char b[160];
  va_list ap;
  va_start(ap, f);
  vsnprintf(b, sizeof(b), f, ap);
  va_end(ap);
  return b;
}

// --- unit lookup -------------------------------------------------------------------

// How a table row turns the code's low bits n (code & nmask) into the unit text:
enum class U : uint8_t {
  FIXED,     // text as is
  PREFIX,    // text with %s = unitPrefix(n + off)
  TENTH,     // text with %s = "0.1 " if n == 0, else ""
  DUR_NN,    // text with %s = second(s)/minute(s)/hour(s)/day(s)
  DUR_PP,    // text with %s = hour(s)/day(s)/month(s)/year(s)
  DUR_PAREN, // text + (seconds)/(minutes)/(hours)/(days)
  RESERVED,  // "Reserved (0x%.2x)" with the full VIFE byte
};

struct UnitRow {
  uint8_t lo, hi;  // code range (VIF or first VIFE without extension bit)
  uint8_t nmask;
  int8_t off;
  U kind;
  const char *text;
};

// mbus_vif_unit_lookup (primary VIF)
const UnitRow VIF_UNITS[] = {
    {0x00, 0x07, 0x07, -3, U::PREFIX, "Energy (%sWh)"},
    {0x08, 0x0F, 0x07, 0, U::PREFIX, "Energy (%sJ)"},
    {0x10, 0x17, 0x07, -6, U::PREFIX, "Volume (%s m^3)"},
    {0x18, 0x1F, 0x07, -3, U::PREFIX, "Mass (%skg)"},
    {0x20, 0x23, 0x03, 0, U::DUR_PAREN, "On time "},
    {0x24, 0x27, 0x03, 0, U::DUR_PAREN, "Operating time "},
    {0x28, 0x2F, 0x07, -3, U::PREFIX, "Power (%sW)"},
    {0x30, 0x37, 0x07, 0, U::PREFIX, "Power (%sJ/h)"},
    {0x38, 0x3F, 0x07, -6, U::PREFIX, "Volume flow (%s m^3/h)"},
    {0x40, 0x47, 0x07, -7, U::PREFIX, "Volume flow (%s m^3/min)"},
    {0x48, 0x4F, 0x07, -9, U::PREFIX, "Volume flow (%s m^3/s)"},
    {0x50, 0x57, 0x07, -3, U::PREFIX, "Mass flow (%s kg/h)"},
    {0x58, 0x5B, 0x03, -3, U::PREFIX, "Flow temperature (%sdeg C)"},
    {0x5C, 0x5F, 0x03, -3, U::PREFIX, "Return temperature (%sdeg C)"},
    {0x60, 0x63, 0x03, -3, U::PREFIX, "Temperature Difference (%s deg C)"},
    {0x64, 0x67, 0x03, -3, U::PREFIX, "External temperature (%s deg C)"},
    {0x68, 0x6B, 0x03, -3, U::PREFIX, "Pressure (%s bar)"},
    {0x6C, 0x6C, 0, 0, U::FIXED, "Time Point (date)"},
    {0x6D, 0x6D, 0, 0, U::FIXED, "Time Point (time & date)"},
    {0x6E, 0x6E, 0, 0, U::FIXED, "Units for H.C.A."},
    {0x6F, 0x6F, 0, 0, U::FIXED, "Reserved"},
    {0x70, 0x73, 0x03, 0, U::DUR_PAREN, "Averaging Duration "},
    {0x74, 0x77, 0x03, 0, U::DUR_PAREN, "Actuality Duration "},
    {0x78, 0x78, 0, 0, U::FIXED, "Fabrication number"},
    {0x7A, 0x7A, 0, 0, U::FIXED, "Bus Address"},
    {0x7C, 0x7C, 0, 0, U::FIXED, "Custom VIF"},
    {0x7F, 0x7F, 0, 0, U::FIXED, "Manufacturer specific"},
};

// mbus_vib_unit_lookup_fb (VIF FB, first VIFE)
const UnitRow FB_UNITS[] = {
    {0x00, 0x01, 0x01, 0, U::TENTH, "Energy (%sMWh)"},
    {0x02, 0x07, 0, 0, U::RESERVED, ""},
    {0x08, 0x09, 0x01, 0, U::TENTH, "Energy (%sGJ)"},
    {0x0A, 0x0F, 0, 0, U::RESERVED, ""},
    {0x10, 0x11, 0x01, 2, U::PREFIX, "Volume (%sm3)"},
    {0x12, 0x17, 0, 0, U::RESERVED, ""},
    {0x18, 0x19, 0x01, 2, U::PREFIX, "Mass (%st)"},
    {0x1A, 0x20, 0, 0, U::RESERVED, ""},
    {0x21, 0x21, 0, 0, U::FIXED, "Volume (0.1 feet^3)"},
    {0x22, 0x23, 0x01, 0, U::TENTH, "Volume (%samerican gallon)"},
    {0x24, 0x24, 0, 0, U::FIXED, "Volume flow (0.001 american gallon/min)"},
    {0x25, 0x25, 0, 0, U::FIXED, "Volume flow (american gallon/min)"},
    {0x26, 0x26, 0, 0, U::FIXED, "Volume flow (american gallon/h)"},
    {0x27, 0x27, 0, 0, U::RESERVED, ""},
    {0x28, 0x29, 0x01, 0, U::TENTH, "Power (%sMW)"},
    {0x2A, 0x2F, 0, 0, U::RESERVED, ""},
    {0x30, 0x31, 0x01, 0, U::TENTH, "Power (%sGJ/h)"},
    {0x32, 0x4F, 0, 0, U::RESERVED, ""},
    {0x52, 0x57, 0, 0, U::RESERVED, ""},
    {0x58, 0x5B, 0x03, -3, U::PREFIX, "Flow Temperature (%s degree F)"},
    {0x5C, 0x5F, 0x03, -3, U::PREFIX, "Return Temperature (%s degree F)"},
    {0x60, 0x63, 0x03, -3, U::PREFIX, "Temperature Difference (%s degree F)"},
    {0x64, 0x67, 0x03, -3, U::PREFIX, "External Temperature (%s degree F)"},
    {0x68, 0x6F, 0, 0, U::RESERVED, ""},
    {0x70, 0x73, 0x03, -3, U::PREFIX, "Cold / Warm Temperature Limit (%s degree F)"},
    {0x74, 0x77, 0x03, -3, U::PREFIX, "Cold / Warm Temperature Limit (%s degree C)"},
    {0x78, 0x7F, 0x07, -3, U::PREFIX, "cumul. count max power (%s W)"},
};

// mbus_vib_unit_lookup_fd (VIF FD, first VIFE)
const UnitRow FD_UNITS[] = {
    {0x00, 0x03, 0x03, -3, U::PREFIX, "Credit of %s of the nominal local legal currency units"},
    {0x04, 0x07, 0x03, -3, U::PREFIX, "Debit of %s of the nominal local legal currency units"},
    {0x08, 0x08, 0, 0, U::FIXED, "Access Number (transmission count)"},
    {0x09, 0x09, 0, 0, U::FIXED, "Medium (as in fixed header)"},
    {0x0A, 0x0A, 0, 0, U::FIXED, "Manufacturer (as in fixed header)"},
    {0x0B, 0x0B, 0, 0, U::FIXED, "Parameter set identification"},
    {0x0C, 0x0C, 0, 0, U::FIXED, "Model / Version"},
    {0x0D, 0x0D, 0, 0, U::FIXED, "Hardware version"},
    {0x0E, 0x0E, 0, 0, U::FIXED, "Firmware version"},
    {0x0F, 0x0F, 0, 0, U::FIXED, "Software version"},
    {0x10, 0x10, 0, 0, U::FIXED, "Customer location"},
    {0x11, 0x11, 0, 0, U::FIXED, "Customer"},
    {0x12, 0x12, 0, 0, U::FIXED, "Access Code User"},
    {0x13, 0x13, 0, 0, U::FIXED, "Access Code Operator"},
    {0x14, 0x14, 0, 0, U::FIXED, "Access Code System Operator"},
    {0x15, 0x15, 0, 0, U::FIXED, "Access Code Developer"},
    {0x16, 0x16, 0, 0, U::FIXED, "Password"},
    {0x17, 0x17, 0, 0, U::FIXED, "Error flags"},
    {0x18, 0x18, 0, 0, U::FIXED, "Error mask"},
    {0x19, 0x19, 0, 0, U::FIXED, "Reserved"},
    {0x1A, 0x1A, 0, 0, U::FIXED, "Digital output (binary)"},
    {0x1B, 0x1B, 0, 0, U::FIXED, "Digital input (binary)"},
    {0x1C, 0x1C, 0, 0, U::FIXED, "Baudrate"},
    {0x1D, 0x1D, 0, 0, U::FIXED, "response delay time"},
    {0x1E, 0x1E, 0, 0, U::FIXED, "Retry"},
    {0x1F, 0x1F, 0, 0, U::FIXED, "Reserved"},
    {0x20, 0x20, 0, 0, U::FIXED, "First storage # for cyclic storage"},
    {0x21, 0x21, 0, 0, U::FIXED, "Last storage # for cyclic storage"},
    {0x22, 0x22, 0, 0, U::FIXED, "Size of storage block"},
    {0x23, 0x23, 0, 0, U::FIXED, "Reserved"},
    {0x24, 0x27, 0x03, 0, U::DUR_NN, "Storage interval %s"},
    {0x28, 0x28, 0, 0, U::FIXED, "Storage interval month(s)"},
    {0x29, 0x29, 0, 0, U::FIXED, "Storage interval year(s)"},
    {0x2A, 0x2B, 0, 0, U::FIXED, "Reserved"},
    {0x2C, 0x2F, 0x03, 0, U::DUR_NN, "Duration since last readout %s"},
    {0x30, 0x30, 0, 0, U::FIXED, "Start (date/time) of tariff"},
    {0x31, 0x33, 0x03, 0, U::DUR_NN, "Duration of tariff %s"},
    {0x34, 0x37, 0x03, 0, U::DUR_NN, "Period of tariff %s"},
    {0x38, 0x38, 0, 0, U::FIXED, "Period of tariff months(s)"},
    {0x39, 0x39, 0, 0, U::FIXED, "Period of tariff year(s)"},
    {0x3A, 0x3A, 0, 0, U::FIXED, "dimensionless / no VIF"},
    {0x3B, 0x3F, 0, 0, U::FIXED, "Reserved"},
    {0x40, 0x4F, 0x0F, -9, U::PREFIX, "%s V"},
    {0x50, 0x5F, 0x0F, -12, U::PREFIX, "%s A"},
    {0x60, 0x60, 0, 0, U::FIXED, "Reset counter"},
    {0x61, 0x61, 0, 0, U::FIXED, "Cumulation counter"},
    {0x62, 0x62, 0, 0, U::FIXED, "Control signal"},
    {0x63, 0x63, 0, 0, U::FIXED, "Day of week"},
    {0x64, 0x64, 0, 0, U::FIXED, "Week number"},
    {0x65, 0x65, 0, 0, U::FIXED, "Time point of day change"},
    {0x66, 0x66, 0, 0, U::FIXED, "State of parameter activation"},
    {0x67, 0x67, 0, 0, U::FIXED, "Special supplier information"},
    {0x68, 0x6B, 0x03, 0, U::DUR_PP, "Duration since last cumulation %s"},
    {0x6C, 0x6F, 0x03, 0, U::DUR_PP, "Operating time battery %s"},
    {0x70, 0x70, 0, 0, U::FIXED, "Date and time of battery change"},
    {0x71, 0x7F, 0, 0, U::FIXED, "Reserved VIF extension"},
};

const char *const DUR_NN[] = {"second(s)", "minute(s)", "hour(s)", "day(s)"};
const char *const DUR_PP[] = {"hour(s)", "day(s)", "month(s)", "year(s)"};
const char *const DUR_PAREN[] = {"(seconds)", "(minutes)", "(hours)", "(days)"};

template <size_t N>
const UnitRow *findRow(const UnitRow (&table)[N], uint8_t code) {
  for (const auto &r : table)
    if (code >= r.lo && code <= r.hi) return &r;
  return nullptr;
}

std::string render(const UnitRow &r, uint8_t code, uint8_t fullByte) {
  int n = code & r.nmask;
  switch (r.kind) {
    case U::FIXED: return r.text;
    case U::PREFIX: return fmt(r.text, unitPrefix(n + r.off).c_str());
    case U::TENTH: return fmt(r.text, n == 0 ? "0.1 " : "");
    case U::DUR_NN: return fmt(r.text, DUR_NN[n]);
    case U::DUR_PP: return fmt(r.text, DUR_PP[n]);
    case U::DUR_PAREN: return std::string(r.text) + DUR_PAREN[n];
    case U::RESERVED: return fmt("Reserved (0x%.2x)", fullByte);
  }
  return "";
}

struct Vib {
  uint8_t vif = 0;
  std::vector<uint8_t> vife;
  std::string custom;  // plain-text VIF (0x7C / 0xFC)
};

std::string unitOf(const Vib &v) {
  if (v.vif == 0xFB || v.vif == 0xFD) {
    if (v.vife.empty()) return "Missing VIF extension";
    uint8_t c = v.vife[0] & 0x7F;
    const UnitRow *r = v.vif == 0xFB ? findRow(FB_UNITS, c) : findRow(FD_UNITS, c);
    if (r) return render(*r, c, v.vife[0]);
    return fmt(v.vif == 0xFB ? "Unrecognized VIF 0xFB extension: 0x%.2x" : "Unrecognized VIF 0xFD extension: 0x%.2x",
               v.vif == 0xFB ? v.vife[0] : c);
  }
  if (v.vif == 0x7C) return v.custom;
  if (v.vif == 0xFC) {
    if (!v.vife.empty() && (v.vife[0] & 0x78) == 0x70) return unitPrefix((v.vife[0] & 0x07) - 6) + " " + v.custom;
    return v.custom + " (with unsupported extensions)";
  }
  uint8_t c = v.vif & 0x7F;
  if (const UnitRow *r = findRow(VIF_UNITS, c)) return render(*r, c, v.vif);
  return fmt("Unknown (VIF=0x%.2X)", v.vif);
}

// --- values ----------------------------------------------------------------------------

// DIF data field -> data length (mbus_dif_datalength_lookup)
const uint8_t DATA_LEN[16] = {0, 1, 2, 3, 4, 4, 6, 8, 0, 1, 2, 3, 4, 0, 6, 8};

int64_t intLE(const uint8_t *p, size_t n) {
  int64_t v = 0;
  for (size_t i = n; i > 0; i--) v = (int64_t)((uint64_t)v << 8) | p[i - 1];
  if (n < 8 && (p[n - 1] & 0x80)) v -= (int64_t)1 << (8 * n);
  return v;
}

// mbus_data_bcd_decode: non-decimal high nibbles are skipped, F in the top nibble = negative
long long bcdDec(const uint8_t *p, size_t n) {
  long long val = 0;
  for (size_t i = n; i > 0; i--) {
    val *= 10;
    if ((p[i - 1] >> 4) < 0xA) val += (p[i - 1] >> 4) & 0xF;
    val = val * 10 + (p[i - 1] & 0xF);
  }
  if ((p[n - 1] >> 4) == 0xF) val = -val;
  return val;
}

long long bcdHex(const uint8_t *p, size_t n) {
  long long val = 0;
  for (size_t i = n; i > 0; i--) val = (val << 8) | p[i - 1];
  return val;
}

// mbus_data_bin_decode: bytes last to first, "%.2X " separated, at most 255 bytes
std::string binDec(const uint8_t *p, size_t n) {
  std::string s;
  for (size_t i = 0; i < n && s.size() + 3 < 768; i++) {
    if (i) s += ' ';
    s += fmt("%.2X", p[n - i - 1]);
  }
  return s;
}

std::string timeDec(const uint8_t *t, size_t n) {
  int sec = 0, min = 0, hour = 0, mday = 0, mon = 0, year = 0;  // year since 1900
  if (n == 6 && !(t[1] & 0x80)) {
    sec = t[0] & 0x3F;
    min = t[1] & 0x3F;
    hour = t[2] & 0x1F;
    mday = t[3] & 0x1F;
    mon = (t[4] & 0x0F) - 1;
    year = 100 + (((t[3] & 0xE0) >> 5) | ((t[4] & 0xF0) >> 1));
  } else if (n == 4 && !(t[0] & 0x80)) {
    min = t[0] & 0x3F;
    hour = t[1] & 0x1F;
    mday = t[2] & 0x1F;
    mon = (t[3] & 0x0F) - 1;
    int y = ((t[2] & 0xE0) >> 5) | ((t[3] & 0xF0) >> 1);
    int hundred = (t[1] & 0x60) >> 5;
    if (hundred == 0 && y <= 80) hundred = 1;
    year = 100 * hundred + y;
  }
  return fmt("%04d-%02d-%02dT%02d:%02d:%02d", year + 1900, mon + 1, mday, hour, min, sec);
}

struct RawRecord {
  uint8_t dif = 0;
  std::vector<uint8_t> dife;
  Vib vib;
  const uint8_t *data = nullptr;
  size_t len = 0;
};

std::string valueOf(const RawRecord &r) {
  const uint8_t *d = r.data;
  uint8_t vif = r.vib.vif & 0x7F;
  uint8_t vife = r.vib.vife.empty() ? 0 : (r.vib.vife[0] & 0x7F);
  bool dateTime = vif == 0x6D || (r.vib.vif == 0xFD && (vife == 0x30 || vife == 0x70));
  bool errorState = (r.dif & 0x30) == 0x30;
  switch (r.dif & 0x0F) {
    case 0x00: return "";
    case 0x01: return std::to_string(intLE(d, 1));
    case 0x02:
      if (vif == 0x6C) {
        if (d[0] == 0xFF && d[1] == 0xFF) return "";
        int mday = d[0] & 0x1F, mon = d[1] & 0x0F;
        int year = 100 + (((d[0] & 0xE0) >> 5) | ((d[1] & 0xF0) >> 1));
        return fmt("%04d-%02d-%02d", year + 1900, mon, mday);
      }
      return std::to_string(intLE(d, 2));
    case 0x03: return std::to_string(intLE(d, 3));
    case 0x04: return dateTime ? timeDec(d, 4) : std::to_string((int32_t)intLE(d, 4));
    case 0x05: {
      float f;
      memcpy(&f, d, 4);
      return fmt("%f", f);
    }
    case 0x06: return dateTime ? timeDec(d, 6) : std::to_string(intLE(d, 6));
    case 0x07: return std::to_string(intLE(d, 8));
    case 0x09:
    case 0x0A:
    case 0x0B:
    case 0x0C: {
      size_t n = DATA_LEN[r.dif & 0x0F];
      return errorState ? fmt("%X", (int)bcdHex(d, n)) : std::to_string((int)bcdDec(d, n));
    }
    case 0x0E: return errorState ? fmt("%llX", bcdHex(d, 6)) : fmt("%lld", bcdDec(d, 6));
    case 0x0F: return binDec(d, r.len);
    case 0x0D:
      if (r.len == 0) return "";
      if (d[0] <= 0xBF) {
        std::string s;
        for (size_t i = r.len - 1; i >= 1; i--) s += (char)d[i];
        return s;
      }
      return binDec(d + 1, r.len - 1);
  }
  return fmt("Unknown DIF (0x%.2x)", r.dif);
}

const char *const FUNCTIONS[] = {"Instantaneous value", "Maximum value", "Minimum value", "Value during error state"};

struct Product {
  const char man[4];
  uint8_t version;
  const char *name;
};
// mbus_data_product_name (without the AMT version ranges)
const Product PRODUCTS[] = {
    {"ABB", 0x02, "ABB Delta-Meter"},
    {"ABB", 0x20, "ABB B21 113-100"},
    {"ACW", 0x09, "Itron CF Echo 2"},
    {"ACW", 0x0A, "Itron CF 51"},
    {"ACW", 0x0B, "Itron CF 55"},
    {"ACW", 0x0E, "Itron BM +m"},
    {"ACW", 0x0F, "Itron CF 800"},
    {"ACW", 0x14, "Itron CYBLE M-Bus 1.4"},
    {"BEC", 0x00, "Berg DCMi"},
    {"BEC", 0x07, "Berg BLMi"},
    {"BEC", 0x71, "Berg BMB-10S0"},
    {"EFE", 0x00, "Engelmann SensoStar 2C"},
    {"EFE", 0x01, "Engelmann SensoStar 2C"},
    {"ELS", 0x02, "Elster TMP-A"},
    {"ELS", 0x0A, "Elster Falcon"},
    {"ELS", 0x2F, "Elster F96 Plus"},
    {"ELV", 0x14, "Elvaco CMa10"},
    {"ELV", 0x15, "Elvaco CMa10"},
    {"ELV", 0x16, "Elvaco CMa10"},
    {"ELV", 0x17, "Elvaco CMa10"},
    {"ELV", 0x18, "Elvaco CMa10"},
    {"ELV", 0x19, "Elvaco CMa10"},
    {"ELV", 0x1A, "Elvaco CMa10"},
    {"ELV", 0x1B, "Elvaco CMa10"},
    {"ELV", 0x1C, "Elvaco CMa10"},
    {"ELV", 0x1D, "Elvaco CMa10"},
    {"ELV", 0x32, "Elvaco CMa11"},
    {"ELV", 0x33, "Elvaco CMa11"},
    {"ELV", 0x34, "Elvaco CMa11"},
    {"ELV", 0x35, "Elvaco CMa11"},
    {"ELV", 0x36, "Elvaco CMa11"},
    {"ELV", 0x37, "Elvaco CMa11"},
    {"ELV", 0x38, "Elvaco CMa11"},
    {"ELV", 0x39, "Elvaco CMa11"},
    {"ELV", 0x3A, "Elvaco CMa11"},
    {"ELV", 0x3B, "Elvaco CMa11"},
    {"EMH", 0x00, "EMH DIZ"},
    {"EMU", 0x10, "EMU Professional 3/75 M-Bus"},
    {"GAV", 0x2D, "Carlo Gavazzi EM24"},
    {"GAV", 0x2E, "Carlo Gavazzi EM24"},
    {"GAV", 0x2F, "Carlo Gavazzi EM24"},
    {"GAV", 0x30, "Carlo Gavazzi EM24"},
    {"GAV", 0x39, "Carlo Gavazzi EM21"},
    {"GAV", 0x3A, "Carlo Gavazzi EM21"},
    {"GAV", 0x40, "Carlo Gavazzi EM33"},
    {"GMC", 0xE6, "GMC-I A230 EMMOD 206"},
    {"KAM", 0x01, "Kamstrup 382 (6850-005)"},
    {"KAM", 0x08, "Kamstrup Multical 601"},
    {"SLB", 0x02, "Allmess Megacontrol CF-50"},
    {"SLB", 0x06, "CF Compact / Integral MK MaXX"},
    {"HYD", 0x28, "ABB F95 Typ US770"},
    {"HYD", 0x2F, "Hydrometer Sharky 775"},
    {"JAN", 0x09, "Janitza UMG 96S"},
    {"LUG", 0x02, "Landis & Gyr Ultraheat 2WR5"},
    {"LUG", 0x03, "Landis & Gyr Ultraheat 2WR6"},
    {"LUG", 0x04, "Landis & Gyr Ultraheat UH50"},
    {"LUG", 0x07, "Landis & Gyr Ultraheat T230"},
    {"LSE", 0x99, "Siemens WFH21"},
    {"NZR", 0x01, "NZR DHZ 5/63"},
    {"NZR", 0x50, "NZR IC-M2"},
    {"RAM", 0x03, "Rossweiner ETK/ETW Modularis"},
    {"REL", 0x08, "Relay PadPuls M1"},
    {"REL", 0x12, "Relay PadPuls M4"},
    {"REL", 0x20, "Relay Padin 4"},
    {"REL", 0x30, "Relay AnDi 4"},
    {"REL", 0x40, "Relay PadPuls M2"},
    {"RKE", 0x69, "Ista sensonic II mbus"},
    {"SBC", 0x10, "Saia-Burgess ALE3"},
    {"SBC", 0x19, "Saia-Burgess ALE3"},
    {"SBC", 0x11, "Saia-Burgess AWD3"},
    {"SEO", 0x30, "Sensoco PT100"},
    {"SEO", 0x41, "Sensoco 2-NTC"},
    {"SEO", 0x45, "Sensoco Laser Light"},
    {"SEO", 0x48, "Sensoco ADIO"},
    {"SEO", 0x51, "Sensoco THU"},
    {"SEO", 0x61, "Sensoco THU"},
    {"SEO", 0x80, "Sensoco PulseCounter for E-Meter"},
    {"SEN", 0x08, "Sensus PolluCom E"},
    {"SEN", 0x19, "Sensus PolluCom E"},
    {"SEN", 0x0B, "Sensus PolluTherm"},
    {"SEN", 0x0E, "Sensus PolluStat E"},
    {"SON", 0x0D, "Sontex Supercal 531"},
    {"SPX", 0x31, "Sensus PolluTherm"},
    {"SPX", 0x34, "Sensus PolluTherm"},
    {"SVM", 0x08, "Elster F2 / Deltamess F2"},
    {"SVM", 0x09, "Elster F4 / Kamstrup SVM F22"},
    {"TCH", 0x26, "Techem m-bus S"},
    {"TCH", 0x40, "Techem ultra S3"},
    {"WZG", 0x03, "Modularis ETW-EAX"},
    {"ZRM", 0x81, "Minol Minocal C2"},
    {"ZRM", 0x82, "Minol Minocal WR3"},
};

const char *const MEDIUM_NAMES[] = {
    "Other", "Oil", "Electricity", "Gas", "Heat: Outlet", "Steam", "Warm water (30-90\xC2\xB0" "C)", "Water",
    "Heat Cost Allocator", "Compressed Air", "Cooling load meter: Outlet", "Cooling load meter: Inlet", "Heat: Inlet",
    "Heat / Cooling load meter", "Bus/System", "Unknown Medium", "Irrigation Water", "Water Logger", "Gas Logger",
    "Gas Converter", "Calorific value", "Hot water (>90\xC2\xB0" "C)", "Cold water", "Dual water", "Pressure",
    "A/D Converter", "Smoke Detector", "Ambient Sensor", "Gas Detector",
};
struct MediumName {
  uint8_t code;
  const char *name;
};
const MediumName MEDIUM_HIGH[] = {
    {0x20, "Breaker: Electricity"}, {0x21, "Valve: Gas or Water"},     {0x25, "Customer Unit: Display Device"},
    {0x28, "Waste Water"},          {0x29, "Garbage"},                 {0x30, "Service Unit"},
    {0x36, "Radio Converter: System"}, {0x37, "Radio Converter: Meter"},
};
// codes libmbus names "Reserved"; everything else unknown is "Unknown medium (0x..)"
const uint8_t MEDIUM_RESERVED[] = {0x22, 0x23, 0x24, 0x26, 0x27, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F,
                                   0x31, 0x32, 0x33, 0x34, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F};

// Splits the user data of one frame into records (mbus_data_variable_parse_internal).
bool splitRecords(const uint8_t *d, size_t n, const std::function<void(const RawRecord &)> &emit, std::string &err) {
  size_t i = 12;  // after the variable data header
  while (i < n) {
    if (d[i] == 0x2F) {  // idle filler
      i++;
      continue;
    }
    RawRecord r;
    r.dif = d[i];
    if (r.dif == 0x0F || r.dif == 0x1F) {
      i++;
      r.data = d + i;
      r.len = n - i;
      emit(r);
      return true;
    }
    r.len = DATA_LEN[r.dif & 0x0F];
    while (i + 1 < n && (d[i] & 0x80)) {
      if (r.dife.size() >= 10) { err = "Too many DIFE."; return false; }
      r.dife.push_back(d[++i]);
    }
    i++;
    if (i >= n) { err = "Premature end of record at DIF."; return false; }
    r.vib.vif = d[i++];
    bool customVif = (r.vib.vif & 0x7F) == 0x7C;
    if (r.vib.vif & 0x80) {
      if (i >= n) { err = "Premature end of record at VIF."; return false; }
      r.vib.vife.push_back(d[i]);
      while (i + 1 < n && (d[i] & 0x80)) {
        if (r.vib.vife.size() >= 10) { err = "Too many VIFE."; return false; }
        r.vib.vife.push_back(d[++i]);
      }
      i++;
    }
    if (customVif) {
      if (i >= n) { err = "Premature end of record at VIF."; return false; }
      size_t l = d[i++];
      if (l >= 128 || i + l > n) { err = "Premature end of record at variable length VIF."; return false; }
      for (size_t k = l; k > 0; k--) r.vib.custom += (char)d[i + k - 1];
      i += l;
    }
    if ((r.dif & 0x0F) == 0x0D) {
      if (i >= n) { err = "Premature end of record at LVAR."; return false; }
      uint8_t lv = d[i];
      size_t l = 0;
      if (lv <= 0xBF) l = lv;
      else if (lv >= 0xC0 && lv <= 0xC9) l = lv - 0xC0;
      else if (lv >= 0xD0 && lv <= 0xD9) l = lv - 0xD0;
      else if (lv >= 0xE0 && lv <= 0xEF) l = lv - 0xE0;
      else if (lv >= 0xF0 && lv <= 0xF4) l = (lv - 0xEC) * 4;
      else if (lv == 0xF5) l = 48;
      else if (lv == 0xF6) l = 64;
      r.len = l + 1;  // the LVAR byte is part of the data
    }
    if (i + r.len > n) { err = "Premature end of record at data."; return false; }
    r.data = d + i;
    i += r.len;
    emit(r);
  }
  return true;
}

}  // namespace

std::string unitPrefix(int exp) {
  struct P {
    int8_t exp;
    const char *text;
  };
  static const P PREFIXES[] = {{0, ""},    {-3, "m"},     {-6, "my"},     {1, "10 "}, {2, "100 "},
                               {3, "k"},   {4, "10 k"},   {5, "100 k"},   {6, "M"},   {9, "G"}};
  for (const auto &p : PREFIXES)
    if (p.exp == exp) return p.text;
  return fmt("1e%d ", exp);
}

std::string mediumName(uint8_t m) {
  if (m < sizeof(MEDIUM_NAMES) / sizeof(MEDIUM_NAMES[0])) return MEDIUM_NAMES[m];
  for (const auto &e : MEDIUM_HIGH)
    if (e.code == m) return e.name;
  for (uint8_t r : MEDIUM_RESERVED)
    if (r == m) return "Reserved";
  return fmt("Unknown medium (0x%.2x)", m);
}

bool parse(const uint8_t *raw, size_t len, Header &h, const std::function<void(const Record &)> &onRecord,
           std::string &err) {
  // count the frames first: libmbus numbers frames only in multi-telegram replies
  size_t frames = 0;
  for (size_t pos = 0; pos + 4 <= len;) {
    size_t n = longFrameLength(raw + pos);
    if (!n || pos + n > len) { err = "bad frame in raw data"; return false; }
    if (!checkLongFrame(raw + pos, n, err)) return false;
    pos += n;
    frames++;
  }
  if (!frames) { err = "no frame"; return false; }
  int recordId = 0, frameNo = 0;
  for (size_t pos = 0; pos + 4 <= len; frameNo++) {
    size_t n = longFrameLength(raw + pos);
    const uint8_t *f = raw + pos;
    pos += n;
    uint8_t ci = f[6];
    if (ci != 0x72 && ci != 0x76) { err = fmt("unsupported CI 0x%.2X", ci); return false; }
    const uint8_t *d = f + 7;
    size_t dn = f[1] - 3;
    if (dn < 12) { err = "Variable header too short."; return false; }
    if (frameNo == 0) {
      h.id = fmt("%llX", bcdHex(d, 4));
      uint16_t m = d[4] | (d[5] << 8);
      h.manufacturer = manufacturerCode(m);
      h.version = d[6];
      h.productName.clear();
      for (const auto &p : PRODUCTS)
        if (p.version == d[6] && h.manufacturer == p.man) { h.productName = p.name; break; }
      h.medium = mediumName(d[7]);
      h.access = d[8];
      h.status = fmt("%.2X", d[9]);
      h.signature = fmt("%.2X%.2X", d[11], d[10]);
    }
    int fno = frames > 1 ? frameNo : -1;
    bool ok = splitRecords(d, dn, [&](const RawRecord &r) {
      Record out;
      out.id = recordId++;
      out.frame = fno;
      out.dif = r.dif;
      out.vif = r.vib.vif;
      out.vife0 = r.vib.vife.empty() ? 0 : r.vib.vife[0];
      if (r.dif == 0x0F || r.dif == 0x1F) {
        out.function = r.dif == 0x0F ? "Manufacturer specific" : "More records follow";
        out.value = binDec(r.data, r.len);
        onRecord(out);
        return;
      }
      out.hasDetails = true;
      out.function = FUNCTIONS[(r.dif >> 4) & 0x03];
      out.storage = (r.dif & 0x40) >> 6;
      int bit = 1;
      for (uint8_t e : r.dife) {
        out.storage |= (long)(e & 0x0F) << bit;
        bit += 4;
      }
      if (!r.dife.empty()) {
        out.tariff = 0;
        out.device = 0;
        for (size_t k = 0; k < r.dife.size(); k++) {
          out.tariff |= (long)((r.dife[k] & 0x30) >> 4) << (2 * k);
          out.device |= ((r.dife[k] & 0x40) >> 6) << k;
        }
      }
      out.unit = unitOf(r.vib);
      out.value = valueOf(r);
      onRecord(out);
    }, err);
    if (!ok) return false;
  }
  return true;
}

namespace {
// mbus_str_xml_encode: control characters become spaces, & < > " entities
std::string xmlEnc(const std::string &in) {
  std::string o;
  for (unsigned char c : in) {
    if (c < 0x20 || c == 0x7F) o += ' ';
    else if (c == '&') o += "&amp;";
    else if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;";
    else o += (char)c;
  }
  return o;
}

// JSON string of the XML-encoded text (only a backslash can still need escaping)
std::string jstr(const std::string &s) {
  std::string e = xmlEnc(s), o = "\"";
  for (char c : e) {
    if (c == '\\') o += "\\\\";
    else o += c;
  }
  return o + "\"";
}
}  // namespace

bool writeJson(const uint8_t *raw, size_t len, time_t readAt, const Sink &sink, std::string &err) {
  auto put = [&](const std::string &s) { sink(s.data(), s.size()); };
  auto field = [&](const char *indent, const char *key, const std::string &v, bool last) {
    put(std::string(indent) + "\"" + key + "\": " + jstr(v) + (last ? "\n" : ",\n"));
  };
  std::string ts;
  if (readAt > 0) {
    struct tm tm;
    gmtime_r(&readAt, &tm);
    char b[24];
    strftime(b, sizeof(b), "%Y-%m-%dT%H:%M:%SZ", &tm);
    ts = b;
  }
  Header h;
  // the header is only known after the first frame: collect records lazily and write the
  // header before the first one (records are written as they come, nothing is buffered)
  bool started = false;
  const char *R = "        ";
  auto start = [&]() {
    if (started) return;
    started = true;
    put("{\n  \"MBusData\": {\n    \"SlaveInformation\": {\n");
    const char *I = "      ";
    field(I, "Id", h.id, false);
    field(I, "Manufacturer", h.manufacturer, false);
    field(I, "Version", std::to_string(h.version), false);
    field(I, "ProductName", h.productName, false);
    field(I, "Medium", h.medium, false);
    field(I, "AccessNumber", std::to_string(h.access), false);
    field(I, "Status", h.status, false);
    field(I, "Signature", h.signature, true);
    put("    },\n    \"DataRecord\": [");
  };
  bool first = true;
  bool ok = parse(raw, len, h, [&](const Record &r) {
    start();
    put(first ? "\n      {\n" : ",\n      {\n");
    first = false;
    field(R, "_id", std::to_string(r.id), false);
    if (r.frame >= 0) field(R, "_frame", std::to_string(r.frame), false);
    field(R, "Function", r.function, false);
    if (r.hasDetails) {
      field(R, "StorageNumber", std::to_string(r.storage), false);
      if (r.tariff >= 0) {
        field(R, "Tariff", std::to_string(r.tariff), false);
        field(R, "Device", std::to_string(r.device), false);
      }
      field(R, "Unit", r.unit, false);
    }
    field(R, "Value", r.value, ts.empty());
    if (!ts.empty()) field(R, "Timestamp", ts, true);
    put("      }");
  }, err);
  if (!ok) return false;
  start();
  put(first ? "]\n  }\n}" : "\n    ]\n  }\n}");
  return true;
}

}  // namespace libmbus
}  // namespace mbus
