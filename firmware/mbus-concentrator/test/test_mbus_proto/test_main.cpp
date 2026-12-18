// Host unit tests for lib/mbus_proto: pio test -e native
#include <unity.h>

#include <cstdlib>
#include <string>
#include <vector>

#include "mbus_proto.h"
#include "vectors.h"

using namespace mbus;

static std::vector<uint8_t> bytes(const char *hex) {
  std::vector<uint8_t> v;
  const char *p = hex;
  while (*p) {
    while (*p == ' ') p++;
    if (!*p) break;
    char *end;
    v.push_back((uint8_t)strtoul(p, &end, 16));
    p = end;
  }
  return v;
}

// Wraps user data (after CI) into a valid long frame.
static std::vector<uint8_t> frame(uint8_t ci, const std::vector<uint8_t> &data) {
  uint8_t L = (uint8_t)(3 + data.size());
  std::vector<uint8_t> f = {0x68, L, L, 0x68, 0x08, 0x05, ci};
  f.insert(f.end(), data.begin(), data.end());
  uint8_t sum = 0;
  for (size_t i = 4; i < f.size(); i++) sum += f[i];
  f.push_back(sum);
  f.push_back(0x16);
  return f;
}

static const std::vector<uint8_t> HEADER72 = {0x78, 0x56, 0x34, 0x12, 0xA7, 0x32, 0x01, 0x04, 0x10, 0x00, 0x00, 0x00};

static std::vector<Record> records(const std::vector<uint8_t> &data, bool *more = nullptr) {
  std::vector<Record> out;
  bool m = parseRecords(data.data(), data.size(), out);
  if (more) *more = m;
  return out;
}

static void assertNumber(const Record &r, const char *name, double value, const char *unit, uint32_t storage) {
  TEST_ASSERT_EQUAL_STRING(name, r.name.c_str());
  TEST_ASSERT_TRUE_MESSAGE(r.isNumber, name);
  TEST_ASSERT_DOUBLE_WITHIN(1e-6 * (value < 0 ? -value : value) + 1e-9, value, r.value);
  TEST_ASSERT_EQUAL_STRING(unit, r.unit.c_str());
  TEST_ASSERT_EQUAL_UINT32(storage, r.storage);
}

static void assertText(const Record &r, const char *name, const char *text, uint32_t storage) {
  TEST_ASSERT_EQUAL_STRING(name, r.name.c_str());
  TEST_ASSERT_FALSE(r.isNumber);
  TEST_ASSERT_EQUAL_STRING(text, r.text.c_str());
  TEST_ASSERT_EQUAL_UINT32(storage, r.storage);
}

// --- frames -------------------------------------------------------------------

void test_short_frame() {
  uint8_t f[5];
  buildShortFrame(C_REQ_UD2 | FCB, 0x00, f);
  const uint8_t expected[] = {0x10, 0x7B, 0x00, 0x7B, 0x16};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, f, 5);
  buildShortFrame(C_SND_NKE, 0xFE, f);
  const uint8_t nke[] = {0x10, 0x40, 0xFE, 0x3E, 0x16};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(nke, f, 5);
}

void test_long_frame_length() {
  auto f = bytes(ZELSIUS_T1);
  TEST_ASSERT_EQUAL_size_t(f.size(), longFrameLength(f.data()));
  const uint8_t bad[] = {0x68, 0x10, 0x11, 0x68};
  TEST_ASSERT_EQUAL_size_t(0, longFrameLength(bad));
  const uint8_t ack[] = {0xE5, 0, 0, 0};
  TEST_ASSERT_EQUAL_size_t(0, longFrameLength(ack));
}

void test_checksum_ok_for_all_vectors() {
  for (const char *v : {ZELSIUS_T1, ZELSIUS_T2, ZELSIUS_T3, ZELSIUS_T4}) {
    auto f = bytes(v);
    std::string err;
    TEST_ASSERT_TRUE_MESSAGE(checkLongFrame(f.data(), f.size(), err), err.c_str());
  }
}

void test_flipped_byte_fails_checksum() {
  auto f = bytes(ZELSIUS_T1);
  f[30] ^= 0x01;
  std::string err;
  TEST_ASSERT_FALSE(checkLongFrame(f.data(), f.size(), err));
  TEST_ASSERT_EQUAL_STRING("checksum", err.c_str());
}

void test_truncated_frame_fails() {
  auto f = bytes(ZELSIUS_T1);
  f.pop_back();
  std::string err;
  TEST_ASSERT_FALSE(checkLongFrame(f.data(), f.size(), err));
}

void test_wrong_stop_byte_fails() {
  auto f = bytes(ZELSIUS_T1);
  f.back() = 0x17;
  std::string err;
  TEST_ASSERT_FALSE(checkLongFrame(f.data(), f.size(), err));
  TEST_ASSERT_EQUAL_STRING("missing stop byte", err.c_str());
}

void test_unsupported_ci() {
  auto f = frame(0x51, {0x01, 0x02});
  Telegram t;
  bool more;
  std::string err;
  TEST_ASSERT_FALSE(decodeLongFrame(f.data(), f.size(), t, more, err));
  TEST_ASSERT_EQUAL_STRING("unsupported CI 0x51", err.c_str());
}

// --- Zenner zelsius -------------------------------------------------------------

void test_zelsius_header() {
  auto f = bytes(ZELSIUS_T1);
  Telegram t;
  bool more = false;
  std::string err;
  TEST_ASSERT_TRUE_MESSAGE(decodeLongFrame(f.data(), f.size(), t, more, err), err.c_str());
  TEST_ASSERT_TRUE(more);
  TEST_ASSERT_EQUAL_UINT32(35001739, t.id);
  TEST_ASSERT_EQUAL_STRING("ZRI", t.manufacturer.c_str());
  TEST_ASSERT_EQUAL_UINT8(0x88, t.version);
  TEST_ASSERT_EQUAL_UINT8(0x04, t.medium);
  TEST_ASSERT_EQUAL_STRING("Heat (outlet)", mediumName(t.medium));
  TEST_ASSERT_EQUAL_UINT8(0xA1, t.access);
  TEST_ASSERT_EQUAL_UINT8(0x00, t.status);
  TEST_ASSERT_EQUAL_UINT8(1, t.frames);
}

void test_zelsius_telegram1_records() {
  auto f = bytes(ZELSIUS_T1);
  Telegram t;
  bool more;
  std::string err;
  TEST_ASSERT_TRUE(decodeLongFrame(f.data(), f.size(), t, more, err));
  const auto &r = t.records;
  TEST_ASSERT_EQUAL_size_t(16, r.size());
  assertText(r[0], "Fabrication number", "35001739", 0);
  assertNumber(r[1], "Energy", 114513, "kWh", 0);
  assertText(r[2], "Date", "2026-01-01", 8);
  assertText(r[3], "Date", "2025-01-01", 9);
  assertNumber(r[4], "Energy", 114513, "kWh", 8);
  assertNumber(r[5], "Energy", 114513, "kWh", 9);
  assertText(r[6], "Date", "2026-12-01", 20);
  assertNumber(r[7], "Energy", 114513, "kWh", 20);
  assertNumber(r[8], "Volume", 8898.287, "m³", 0);
  assertNumber(r[9], "Flow temperature", 22.61, "°C", 0);
  assertNumber(r[10], "Return temperature", 23.40, "°C", 0);
  assertNumber(r[11], "Temperature difference", 0, "K", 0);
  assertNumber(r[12], "Power", 0, "W", 0);
  assertNumber(r[13], "Volume flow", 0, "m³/h", 0);
  assertText(r[14], "Date/time", "2026-12-18 10:31", 0);
  assertNumber(r[15], "Operating time", 87745, "h", 0);
}

void test_zelsius_multi_telegram() {
  Telegram t;
  const char *vectors[] = {ZELSIUS_T1, ZELSIUS_T2, ZELSIUS_T3, ZELSIUS_T4};
  for (int i = 0; i < 4; i++) {
    auto f = bytes(vectors[i]);
    bool more;
    std::string err;
    TEST_ASSERT_TRUE_MESSAGE(decodeLongFrame(f.data(), f.size(), t, more, err), err.c_str());
    TEST_ASSERT_EQUAL(i < 3, more);
  }
  TEST_ASSERT_EQUAL_UINT8(4, t.frames);
  TEST_ASSERT_EQUAL_UINT8(0xA1, t.access);  // header from the first telegram
  TEST_ASSERT_EQUAL_size_t(91, t.records.size());

  // telegram 2: energy, storage 32..55
  for (int k = 0; k < 24; k++) assertNumber(t.records[17 + k], "Energy", 114513, "kWh", 32 + k);
  // telegram 3: volume, storage 32..55
  for (int k = 0; k < 24; k++) assertNumber(t.records[42 + k], "Volume", 8898.287, "m³", 32 + k);
  // telegram 4: dates, storage 32 = 2026-12-01 ... 55 = 2025-01-01
  assertText(t.records[67], "Date", "2026-12-01", 32);
  assertText(t.records[67 + 11], "Date", "2026-01-01", 43);
  assertText(t.records[67 + 12], "Date", "2025-12-01", 44);
  assertText(t.records[90], "Date", "2025-01-01", 55);

  std::string hex = rawHex(t);
  int lines = 1;
  for (char ch : hex) lines += ch == '\n';
  TEST_ASSERT_EQUAL(4, lines);

  // the stored raw frames decode to the same telegram
  Telegram again;
  std::string err;
  TEST_ASSERT_TRUE_MESSAGE(decodeFrames(t.raw.data(), t.raw.size(), again, err), err.c_str());
  TEST_ASSERT_EQUAL_UINT8(4, again.frames);
  TEST_ASSERT_EQUAL_size_t(t.records.size(), again.records.size());
  TEST_ASSERT_EQUAL_UINT32(t.id, again.id);
  TEST_ASSERT_EQUAL_UINT8(t.address, again.address);
}

// --- synthetic records ---------------------------------------------------------

void test_idle_filler_is_skipped() {
  auto r = records({0x2F, 0x2F, 0x04, 0x06, 0x01, 0x00, 0x00, 0x00, 0x2F});
  TEST_ASSERT_EQUAL_size_t(1, r.size());
  assertNumber(r[0], "Energy", 1, "kWh", 0);
}

void test_bcd_values() {
  // 0C 13: BCD8 volume in litres -> 12345.678 m³
  auto r = records({0x0C, 0x13, 0x78, 0x56, 0x34, 0x12});
  assertNumber(r[0], "Volume", 12345.678, "m³", 0);
  // 0A 5A: BCD4 flow temperature 0.1 °C, 0xF in the top nibble = negative
  r = records({0x0A, 0x5A, 0x34, 0xF1});
  assertNumber(r[0], "Flow temperature", -13.4, "°C", 0);
}

void test_bcd_invalid_digits_give_hex() {
  auto r = records({0x0A, 0x5A, 0xAB, 0x01});
  TEST_ASSERT_FALSE(r[0].isNumber);
  TEST_ASSERT_EQUAL_STRING("AB 01", r[0].text.c_str());
}

void test_signed_integers() {
  // 02 5B: int16 flow temperature in °C, -5
  auto r = records({0x02, 0x5B, 0xFB, 0xFF});
  assertNumber(r[0], "Flow temperature", -5, "°C", 0);
  // 01 FD 3A: int8 dimensionless, 0x80 = -128
  r = records({0x01, 0xFD, 0x3A, 0x80});
  assertNumber(r[0], "Dimensionless", -128, "", 0);
}

void test_real32() {
  // 05 2E: real32 power in kW (VIF 2E = 10^3 W) -> 12.5 kW = 12500 W
  auto r = records({0x05, 0x2E, 0x00, 0x00, 0x48, 0x41});
  assertNumber(r[0], "Power", 12500, "W", 0);
}

void test_variable_length_text() {
  // 0D FD 0E: firmware version as LVAR ASCII, stored last character first
  auto r = records({0x0D, 0xFD, 0x0E, 0x04, '3', '.', '1', 'V'});
  assertText(r[0], "Firmware version", "V1.3", 0);
}

void test_fb_extension_mwh() {
  // 04 FB 00: energy 0.1 MWh units (Landis+Gyr style) -> 1234.5 MWh
  auto r = records({0x04, 0xFB, 0x00, 0x39, 0x30, 0x00, 0x00});
  assertNumber(r[0], "Energy", 1234.5, "MWh", 0);
  // 04 FB 01: 1 MWh units
  r = records({0x04, 0xFB, 0x01, 0x0A, 0x00, 0x00, 0x00});
  assertNumber(r[0], "Energy", 10, "MWh", 0);
}

void test_function_tariff_storage() {
  // DIF 94: max value (function 1), int32; DIFE 21: tariff 2, storage 2 (1<<1)
  auto r = records({0x94, 0x21, 0x2B, 0x10, 0x27, 0x00, 0x00});
  assertNumber(r[0], "Power", 10000, "W", 2);
  TEST_ASSERT_EQUAL_UINT8(1, r[0].function);
  TEST_ASSERT_EQUAL_UINT8(2, r[0].tariff);
}

void test_orthogonal_vife_skipped() {
  // 04 86 3C: energy kWh with VIFE 3C (correction) -> VIFE is skipped, value kept
  auto r = records({0x04, 0x86, 0x3C, 0x05, 0x00, 0x00, 0x00, 0x02, 0x59, 0x10, 0x00});
  TEST_ASSERT_EQUAL_size_t(2, r.size());
  assertNumber(r[0], "Energy", 5, "kWh", 0);
  assertNumber(r[1], "Flow temperature", 0.16, "°C", 0);
}

void test_manufacturer_specific_tail() {
  bool more = true;
  auto r = records({0x04, 0x06, 0x01, 0x00, 0x00, 0x00, 0x0F, 0xAA, 0xBB}, &more);
  TEST_ASSERT_FALSE(more);
  TEST_ASSERT_EQUAL_size_t(2, r.size());
  assertText(r[1], "Manufacturer specific", "AA BB", 0);
}

void test_truncated_record_stops_parsing() {
  // complete energy record, then a volume record with only 2 of 4 data bytes
  auto r = records({0x04, 0x06, 0x01, 0x00, 0x00, 0x00, 0x04, 0x13, 0x01, 0x02});
  TEST_ASSERT_EQUAL_size_t(1, r.size());
  assertNumber(r[0], "Energy", 1, "kWh", 0);
}

void test_ci78_without_header() {
  auto f = frame(0x78, {0x04, 0x06, 0x10, 0x00, 0x00, 0x00});
  Telegram t;
  bool more;
  std::string err;
  TEST_ASSERT_TRUE_MESSAGE(decodeLongFrame(f.data(), f.size(), t, more, err), err.c_str());
  TEST_ASSERT_EQUAL_UINT32(0, t.id);
  TEST_ASSERT_EQUAL_UINT8(5, t.address);
  TEST_ASSERT_EQUAL_size_t(1, t.records.size());
  assertNumber(t.records[0], "Energy", 16, "kWh", 0);
}

void test_synthetic_ci72_landis_gyr() {
  std::vector<uint8_t> data = HEADER72;
  const uint8_t recs[] = {0x04, 0x06, 0x2A, 0x00, 0x00, 0x00};
  data.insert(data.end(), recs, recs + sizeof(recs));
  auto f = frame(0x72, data);
  Telegram t;
  bool more;
  std::string err;
  TEST_ASSERT_TRUE_MESSAGE(decodeLongFrame(f.data(), f.size(), t, more, err), err.c_str());
  TEST_ASSERT_EQUAL_UINT32(12345678, t.id);
  TEST_ASSERT_EQUAL_STRING("LUG", t.manufacturer.c_str());
  TEST_ASSERT_EQUAL_UINT8(0x10, t.access);
  assertNumber(t.records[0], "Energy", 42, "kWh", 0);
}

void test_manufacturer_codes() {
  TEST_ASSERT_EQUAL_STRING("ZRI", manufacturerCode(0x6A49).c_str());
  TEST_ASSERT_EQUAL_STRING("LUG", manufacturerCode(0x32A7).c_str());
}

// ---- secondary addressing

void test_select_frame() {
  SecondaryAddress s;
  TEST_ASSERT_TRUE(parseSecondary("71748504A7320704", s));
  auto f = buildSelectFrame(s);
  const uint8_t exp[] = {0x68, 0x0B, 0x0B, 0x68, 0x53, 0xFD, 0x52, 0x04, 0x85, 0x74,
                         0x71, 0xA7, 0x32, 0x07, 0x04, 0xF4, 0x16};
  TEST_ASSERT_EQUAL_size_t(sizeof exp, f.size());
  TEST_ASSERT_EQUAL_HEX8_ARRAY(exp, f.data(), sizeof exp);
  std::string err;
  TEST_ASSERT_TRUE(checkLongFrame(f.data(), f.size(), err));
}

void test_select_frame_all_wildcards() {
  auto f = buildSelectFrame(SecondaryAddress());
  const uint8_t exp[] = {0x68, 0x0B, 0x0B, 0x68, 0x53, 0xFD, 0x52, 0xFF, 0xFF, 0xFF,
                         0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x9A, 0x16};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(exp, f.data(), sizeof exp);
  TEST_ASSERT_EQUAL_STRING("FFFFFFFFFFFFFFFF", formatSecondary(SecondaryAddress()).c_str());
}

void test_set_primary_frame() {
  auto f = buildSetPrimaryFrame(ADDR_SECONDARY, 5);
  const uint8_t exp[] = {0x68, 0x06, 0x06, 0x68, 0x53, 0xFD, 0x51, 0x01, 0x7A, 0x05, 0x21, 0x16};
  TEST_ASSERT_EQUAL_size_t(sizeof exp, f.size());
  TEST_ASSERT_EQUAL_HEX8_ARRAY(exp, f.data(), sizeof exp);
}

void test_secondary_parse_format() {
  SecondaryAddress s;
  TEST_ASSERT_TRUE(parseSecondary("71748504a7320704", s));
  TEST_ASSERT_EQUAL_HEX32(0x71748504, s.id);
  TEST_ASSERT_EQUAL_HEX16(0x32A7, s.manufacturer);
  TEST_ASSERT_EQUAL_STRING("LUG", manufacturerCode(s.manufacturer).c_str());
  TEST_ASSERT_EQUAL_HEX8(0x07, s.version);
  TEST_ASSERT_EQUAL_HEX8(0x04, s.medium);
  TEST_ASSERT_EQUAL_STRING("71748504A7320704", formatSecondary(s).c_str());
  TEST_ASSERT_TRUE(parseSecondary("7174FFFFFFFFFFFF", s));  // wildcard digits
  TEST_ASSERT_FALSE(parseSecondary("7174850AA7320704", s));  // A is no BCD digit
  TEST_ASSERT_FALSE(parseSecondary("71748504A73207", s));
  TEST_ASSERT_FALSE(parseSecondary("71748504A732070G", s));
}

void test_bcd_to_uint32() {
  TEST_ASSERT_EQUAL_UINT32(71748504, bcdToUint32(0x71748504));
  TEST_ASSERT_EQUAL_UINT32(35001739, bcdToUint32(0x35001739));
}

void test_set_id_digit() {
  SecondaryAddress s;
  setIdDigit(s, 0, 7);
  TEST_ASSERT_EQUAL_STRING("7FFFFFFFFFFFFFFF", formatSecondary(s).c_str());
  setIdDigit(s, 7, 4);
  setIdDigit(s, 1, 1);
  TEST_ASSERT_EQUAL_STRING("71FFFFF4FFFFFFFF", formatSecondary(s).c_str());
  setIdDigit(s, 1, 0xF);
  TEST_ASSERT_EQUAL_STRING("7FFFFFF4FFFFFFFF", formatSecondary(s).c_str());
}

void test_secondary_of_telegram() {
  auto f = bytes(ZELSIUS_T1);
  Telegram t;
  bool more = false;
  std::string err;
  TEST_ASSERT_TRUE(decodeLongFrame(f.data(), f.size(), t, more, err));
  TEST_ASSERT_EQUAL_HEX32(0x35001739, t.idBcd);
  TEST_ASSERT_EQUAL_STRING("35001739496A8804", formatSecondary(secondaryOf(t)).c_str());
}

void setUp() {}
void tearDown() {}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_short_frame);
  RUN_TEST(test_long_frame_length);
  RUN_TEST(test_checksum_ok_for_all_vectors);
  RUN_TEST(test_flipped_byte_fails_checksum);
  RUN_TEST(test_truncated_frame_fails);
  RUN_TEST(test_wrong_stop_byte_fails);
  RUN_TEST(test_unsupported_ci);
  RUN_TEST(test_zelsius_header);
  RUN_TEST(test_zelsius_telegram1_records);
  RUN_TEST(test_zelsius_multi_telegram);
  RUN_TEST(test_idle_filler_is_skipped);
  RUN_TEST(test_bcd_values);
  RUN_TEST(test_bcd_invalid_digits_give_hex);
  RUN_TEST(test_signed_integers);
  RUN_TEST(test_real32);
  RUN_TEST(test_variable_length_text);
  RUN_TEST(test_fb_extension_mwh);
  RUN_TEST(test_function_tariff_storage);
  RUN_TEST(test_orthogonal_vife_skipped);
  RUN_TEST(test_manufacturer_specific_tail);
  RUN_TEST(test_truncated_record_stops_parsing);
  RUN_TEST(test_ci78_without_header);
  RUN_TEST(test_synthetic_ci72_landis_gyr);
  RUN_TEST(test_manufacturer_codes);
  RUN_TEST(test_select_frame);
  RUN_TEST(test_select_frame_all_wildcards);
  RUN_TEST(test_set_primary_frame);
  RUN_TEST(test_secondary_parse_format);
  RUN_TEST(test_bcd_to_uint32);
  RUN_TEST(test_set_id_digit);
  RUN_TEST(test_secondary_of_telegram);
  return UNITY_END();
}
