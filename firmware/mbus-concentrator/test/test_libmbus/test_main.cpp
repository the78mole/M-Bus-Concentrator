// Host unit tests for the libmbus-compatible formatter: pio test -e native
#include <unity.h>

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../test_mbus_proto/vectors.h"
#include "lg_vector.h"
#include "ha_entities.h"
#include "libmbus_fmt.h"

using namespace mbus::libmbus;

static void addHex(std::vector<uint8_t> &v, const char *hex) {
  const char *p = hex;
  while (*p) {
    while (*p == ' ') p++;
    if (!*p) break;
    char *end;
    v.push_back((uint8_t)strtoul(p, &end, 16));
    p = end;
  }
}

static std::vector<uint8_t> zelsius() {
  std::vector<uint8_t> raw;
  for (const char *t : {ZELSIUS_T1, ZELSIUS_T2, ZELSIUS_T3, ZELSIUS_T4}) addHex(raw, t);
  return raw;
}

static std::string json(const std::vector<uint8_t> &raw, time_t at) {
  std::string out, err;
  TEST_ASSERT_TRUE_MESSAGE(writeJson(raw.data(), raw.size(), at, [&](const char *p, size_t n) { out.append(p, n); }, err),
                           err.c_str());
  return out;
}

// The rebuilt Landis+Gyr telegram must give byte for byte the message of the user's
// existing libmbus setup (XML-escaped strings, "_id", two-space indentation).
void test_landis_gyr_matches_libmbus_message() {
  std::vector<uint8_t> raw;
  addHex(raw, LG_FRAME);
  TEST_ASSERT_EQUAL_STRING(LG_JSON, json(raw, LG_READ_AT).c_str());
}

void test_length_pass_matches_output() {
  std::vector<uint8_t> raw = zelsius();
  size_t len = 0;
  std::string err;
  TEST_ASSERT_TRUE(writeJson(raw.data(), raw.size(), 1766148064, [&](const char *, size_t n) { len += n; }, err));
  TEST_ASSERT_EQUAL(json(raw, 1766148064).size(), len);
}

void test_zelsius_multi_telegram() {
  std::vector<uint8_t> raw = zelsius();
  Header h;
  std::vector<Record> recs;
  std::string err;
  TEST_ASSERT_TRUE(parse(raw.data(), raw.size(), h, [&](const Record &r) { recs.push_back(r); }, err));
  TEST_ASSERT_EQUAL_STRING("35001739", h.id.c_str());
  TEST_ASSERT_EQUAL_STRING("ZRI", h.manufacturer.c_str());
  TEST_ASSERT_EQUAL_STRING("Heat: Outlet", h.medium.c_str());
  TEST_ASSERT_EQUAL(94, recs.size());  // libmbus keeps the "More records follow" records
  TEST_ASSERT_EQUAL(0, recs[0].frame);
  TEST_ASSERT_EQUAL(1, recs[17].frame);
  TEST_ASSERT_EQUAL_STRING("Energy (kWh)", recs[1].unit.c_str());
  TEST_ASSERT_EQUAL_STRING("114513", recs[1].value.c_str());
  TEST_ASSERT_EQUAL_STRING("Volume (m m^3)", recs[8].unit.c_str());
  TEST_ASSERT_EQUAL_STRING("Temperature Difference (1e-2  deg C)", recs[11].unit.c_str());
  TEST_ASSERT_EQUAL_STRING("Time Point (date)", recs[2].unit.c_str());
  TEST_ASSERT_EQUAL_STRING("2026-01-01", recs[2].value.c_str());
  TEST_ASSERT_EQUAL(8, recs[2].storage);
  TEST_ASSERT_EQUAL(0, recs[2].tariff);
  TEST_ASSERT_EQUAL_STRING("More records follow", recs[16].function.c_str());
  TEST_ASSERT_FALSE(recs[16].hasDetails);
  std::string j = json(raw, 0);
  TEST_ASSERT_NOT_NULL(strstr(j.c_str(), "\"_frame\": \"3\""));
  TEST_ASSERT_NULL(strstr(j.c_str(), "Timestamp"));  // no read time known
}

void test_prefix_and_medium() {
  TEST_ASSERT_EQUAL_STRING("", unitPrefix(0).c_str());
  TEST_ASSERT_EQUAL_STRING("m", unitPrefix(-3).c_str());
  TEST_ASSERT_EQUAL_STRING("100 ", unitPrefix(2).c_str());
  TEST_ASSERT_EQUAL_STRING("1e-2 ", unitPrefix(-2).c_str());
  TEST_ASSERT_EQUAL_STRING("Water", mediumName(0x07).c_str());
  TEST_ASSERT_EQUAL_STRING("Radio Converter: Meter", mediumName(0x37).c_str());
  TEST_ASSERT_EQUAL_STRING("Reserved", mediumName(0x22).c_str());
  TEST_ASSERT_EQUAL_STRING("Unknown medium (0x40)", mediumName(0x40).c_str());
}

void test_bad_frame_is_rejected() {
  std::vector<uint8_t> raw;
  addHex(raw, LG_FRAME);
  raw[raw.size() - 2] ^= 0xFF;  // checksum
  std::string err;
  Header h;
  TEST_ASSERT_FALSE(parse(raw.data(), raw.size(), h, [](const Record &) {}, err));
}

void test_ha_entities_landis_gyr() {
  std::vector<uint8_t> raw;
  addHex(raw, LG_FRAME);
  std::vector<mbus::ha::Entity> es;
  std::string err;
  TEST_ASSERT_TRUE(mbus::ha::entities(raw.data(), raw.size(), es, err));
  const char *keys[] = {"energy", "volume", "power", "flow", "flow_temp", "return_temp", "temp_diff"};
  TEST_ASSERT_EQUAL(7, es.size());
  for (size_t i = 0; i < 7; i++) TEST_ASSERT_EQUAL_STRING(keys[i], es[i].key.c_str());
  TEST_ASSERT_EQUAL_STRING("Energy (kWh)", es[0].libmbusUnit.c_str());
  TEST_ASSERT_TRUE(fabs(es[0].factor - 1) < 1e-12);      // kWh
  TEST_ASSERT_TRUE(fabs(es[1].factor - 0.01) < 1e-12);   // 1e-2 m^3
  TEST_ASSERT_TRUE(fabs(es[2].factor - 0.1) < 1e-12);    // 100 W -> kW
  TEST_ASSERT_TRUE(fabs(es[3].factor - 0.001) < 1e-12);  // m m^3/h
  TEST_ASSERT_TRUE(fabs(es[4].factor - 0.1) < 1e-12);    // 1e-1 deg C
  TEST_ASSERT_EQUAL_STRING(
      "{{ (value_json.MBusData.DataRecord | selectattr('Unit', 'eq', 'Power (100 W)') | selectattr('StorageNumber', "
      "'eq', '0') | selectattr('Function', 'eq', 'Instantaneous value') | rejectattr('Tariff', 'defined') | "
      "map(attribute='Value') | first | float(0) * 0.1) | round(6) }}",
      mbus::ha::valueTemplate(es[2]).c_str());
}

// Synthetic long frame with the less common unit codings: 1 GJ (VIF FB 09), m^3/min,
// J/h. Header: ID 12345678, manufacturer bytes 0x2C2D, heat.
static std::vector<uint8_t> unitFrame() {
  std::vector<uint8_t> ud = {0x08, 0x01, 0x72, 0x78, 0x56, 0x34, 0x12, 0x2D, 0x2C, 0x01, 0x04, 0x05, 0x00, 0x00, 0x00,
                             0x0C, 0xFB, 0x09, 0x34, 0x12, 0x00, 0x00,   // 1234 GJ
                             0x0B, 0x41, 0x50, 0x02, 0x00,               // 250 * 1e-6 m^3/min
                             0x0B, 0x33, 0x00, 0x60, 0x03};              // 36000 * 1e3 J/h
  std::vector<uint8_t> f = {0x68, (uint8_t)ud.size(), (uint8_t)ud.size(), 0x68};
  uint8_t cs = 0;
  for (uint8_t b : ud) cs += b;
  f.insert(f.end(), ud.begin(), ud.end());
  f.push_back(cs);
  f.push_back(0x16);
  return f;
}

void test_ha_entities_other_units() {
  std::vector<uint8_t> raw = unitFrame();
  std::vector<mbus::ha::Entity> es;
  std::string err;
  TEST_ASSERT_TRUE_MESSAGE(mbus::ha::entities(raw.data(), raw.size(), es, err), err.c_str());
  TEST_ASSERT_EQUAL(3, es.size());
  TEST_ASSERT_EQUAL_STRING("energy_gj", es[0].key.c_str());
  TEST_ASSERT_TRUE(fabs(es[0].factor - 1) < 1e-12);         // GJ
  TEST_ASSERT_EQUAL_STRING("flow", es[1].key.c_str());
  TEST_ASSERT_TRUE(fabs(es[1].factor - 6e-5) < 1e-15);      // 1e-6 m^3/min -> m^3/h
  TEST_ASSERT_EQUAL_STRING("power", es[2].key.c_str());
  TEST_ASSERT_TRUE(fabs(es[2].factor - 1 / 3.6e3) < 1e-12);  // kJ/h -> kW
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_landis_gyr_matches_libmbus_message);
  RUN_TEST(test_length_pass_matches_output);
  RUN_TEST(test_zelsius_multi_telegram);
  RUN_TEST(test_prefix_and_medium);
  RUN_TEST(test_bad_frame_is_rejected);
  RUN_TEST(test_ha_entities_landis_gyr);
  RUN_TEST(test_ha_entities_other_units);
  return UNITY_END();
}
