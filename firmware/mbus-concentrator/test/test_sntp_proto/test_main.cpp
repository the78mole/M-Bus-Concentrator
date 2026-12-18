// Unit tests for the SNTP packet handling (native: pio test -e native).
#include <unity.h>

#include <cstring>

#include "sntp_proto.h"

using namespace sntp;

static const int64_t US = 1000000;

static void put64(uint8_t *p, uint64_t v) {
  for (int i = 7; i >= 0; i--) { p[i] = v & 0xFF; v >>= 8; }
}

// A server reply as sent by an NTP server (stratum 3, refId 192.168.1.1).
static void makeReply(uint8_t *b, uint64_t originate, uint64_t receive, uint64_t transmit) {
  memset(b, 0, PACKET_SIZE);
  b[0] = (0 << 6) | (4 << 3) | 4;
  b[1] = 3;
  b[2] = 6;
  b[3] = (uint8_t)-20;
  b[12] = 192; b[13] = 168; b[14] = 1; b[15] = 1;
  put64(b + 16, transmit - (64ULL << 32));
  put64(b + 24, originate);
  put64(b + 32, receive);
  put64(b + 40, transmit);
}

void test_unix_epoch_conversion() {
  TEST_ASSERT_EQUAL_UINT64(2208988800ULL << 32, unixUsToNtp(0));
  TEST_ASSERT_EQUAL_INT64(0, ntpToUnixUs(2208988800ULL << 32));
}

void test_fraction_roundtrip() {
  // 2026-12-18 11:25:15.123456 UTC
  int64_t t = 1797593115LL * US + 123456;
  uint64_t n = unixUsToNtp(t);
  TEST_ASSERT_EQUAL_UINT32(1797593115UL + 2208988800UL, (uint32_t)(n >> 32));
  TEST_ASSERT_EQUAL_INT64(t, ntpToUnixUs(n));
  // half a second is exactly 0x80000000
  TEST_ASSERT_EQUAL_UINT32(0x80000000UL, (uint32_t)unixUsToNtp(500000));
}

void test_era1_after_2036() {
  // 2036-02-07 06:28:16 UTC: NTP seconds wrap to 0
  int64_t wrap = 2085978496LL * US;
  TEST_ASSERT_EQUAL_UINT64(0, unixUsToNtp(wrap));
  TEST_ASSERT_EQUAL_INT64(wrap, ntpToUnixUs(0));
  TEST_ASSERT_EQUAL_INT64(wrap + 10 * US, ntpToUnixUs(10ULL << 32));
}

void test_build_request() {
  uint8_t b[PACKET_SIZE];
  memset(b, 0xAA, sizeof b);
  uint64_t tx = 0x0123456789ABCDEFULL;
  buildRequest(b, tx);
  TEST_ASSERT_EQUAL_HEX8(0x23, b[0]);  // LI 0, VN 4, mode 3
  for (int i = 1; i < 40; i++) TEST_ASSERT_EQUAL_HEX8(0, b[i]);
  const uint8_t expTx[8] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(expTx, b + 40, 8);
}

void test_parse_valid_reply() {
  uint8_t b[PACKET_SIZE];
  uint64_t org = unixUsToNtp(1797593115LL * US);
  makeReply(b, org, org + (1ULL << 32), org + (2ULL << 32));
  Reply r;
  TEST_ASSERT_EQUAL_INT((int)Error::None, (int)parseReply(b, sizeof b, org, r));
  TEST_ASSERT_EQUAL_UINT8(4, r.version);
  TEST_ASSERT_EQUAL_UINT8(4, r.mode);
  TEST_ASSERT_EQUAL_UINT8(3, r.stratum);
  TEST_ASSERT_EQUAL_INT8(-20, r.precision);
  TEST_ASSERT_EQUAL_HEX32(0xC0A80101, r.refId);
  TEST_ASSERT_EQUAL_UINT64(org + (2ULL << 32), r.transmit);
}

void test_parse_rejects_bad_replies() {
  uint8_t b[PACKET_SIZE];
  Reply r;
  uint64_t org = unixUsToNtp(1797593115LL * US);
  makeReply(b, org, org, org);
  TEST_ASSERT_EQUAL_INT((int)Error::ShortPacket, (int)parseReply(b, 47, org, r));
  TEST_ASSERT_EQUAL_INT((int)Error::OriginMismatch, (int)parseReply(b, sizeof b, org + 1, r));

  makeReply(b, org, org, org);
  b[0] = (b[0] & 0xF8) | 3;  // a client packet, e.g. our own request looped back
  TEST_ASSERT_EQUAL_INT((int)Error::NotServer, (int)parseReply(b, sizeof b, org, r));

  makeReply(b, org, org, org);
  b[1] = 0;
  memcpy(b + 12, "RATE", 4);
  TEST_ASSERT_EQUAL_INT((int)Error::KissOfDeath, (int)parseReply(b, sizeof b, org, r));
  TEST_ASSERT_EQUAL_HEX32(0x52415445, r.refId);

  makeReply(b, org, org, org);
  b[0] |= 0xC0;  // leap indicator 3: alarm, clock not synchronized
  TEST_ASSERT_EQUAL_INT((int)Error::Unsynchronized, (int)parseReply(b, sizeof b, org, r));

  makeReply(b, org, org, org);
  b[1] = 16;
  TEST_ASSERT_EQUAL_INT((int)Error::Unsynchronized, (int)parseReply(b, sizeof b, org, r));

  makeReply(b, org, org, 0);
  TEST_ASSERT_EQUAL_INT((int)Error::ZeroTransmit, (int)parseReply(b, sizeof b, org, r));
}

void test_offset_and_delay() {
  // Client clock is 100 s behind; 20 ms each way, server holds the packet 1 ms.
  int64_t t1 = 1000 * US;
  int64_t t2 = t1 + 100 * US + 20000;
  int64_t t3 = t2 + 1000;
  int64_t t4 = t1 + 41000;
  TEST_ASSERT_EQUAL_INT64(100 * US, offsetUs(t1, t2, t3, t4));
  TEST_ASSERT_EQUAL_INT64(40000, delayUs(t1, t2, t3, t4));
  // Clock still at 1970 before the first sync (ESP after boot)
  t1 = 5 * US;
  t2 = 1797593115LL * US;
  TEST_ASSERT_EQUAL_INT64(t2 - t1, offsetUs(t1, t2, t2, t1));
}

void test_error_texts() {
  TEST_ASSERT_EQUAL_STRING("ok", errorText(Error::None));
  TEST_ASSERT_EQUAL_STRING("kiss-of-death", errorText(Error::KissOfDeath));
}

void setUp() {}
void tearDown() {}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_unix_epoch_conversion);
  RUN_TEST(test_fraction_roundtrip);
  RUN_TEST(test_era1_after_2036);
  RUN_TEST(test_build_request);
  RUN_TEST(test_parse_valid_reply);
  RUN_TEST(test_parse_rejects_bad_replies);
  RUN_TEST(test_offset_and_delay);
  RUN_TEST(test_error_texts);
  return UNITY_END();
}
