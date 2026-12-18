#include "sntp_proto.h"

namespace sntp {

static constexpr int64_t UNIX_EPOCH_IN_NTP = 2208988800LL;  // 1970-01-01 in NTP era 0 seconds
static constexpr int64_t ERA = 4294967296LL;                // 2^32 seconds

uint64_t unixUsToNtp(int64_t unixUs) {
  int64_t secs = unixUs / 1000000;
  int64_t us = unixUs % 1000000;
  if (us < 0) { us += 1000000; secs--; }
  uint64_t ntpSecs = (uint64_t)(secs + UNIX_EPOCH_IN_NTP) & 0xFFFFFFFFULL;
  uint64_t frac = ((uint64_t)us << 32) / 1000000;
  return (ntpSecs << 32) | frac;
}

int64_t ntpToUnixUs(uint64_t ntp) {
  int64_t secs = (int64_t)(ntp >> 32);
  if (secs < 0x80000000LL) secs += ERA;  // era 1 (from 2036-02-07)
  uint64_t frac = ntp & 0xFFFFFFFFULL;
  int64_t us = (int64_t)((frac * 1000000 + 0x80000000ULL) >> 32);
  return (secs - UNIX_EPOCH_IN_NTP) * 1000000 + us;
}

static void put64(uint8_t *p, uint64_t v) {
  for (int i = 7; i >= 0; i--) { p[i] = v & 0xFF; v >>= 8; }
}
static uint64_t get64(const uint8_t *p) {
  uint64_t v = 0;
  for (int i = 0; i < 8; i++) v = (v << 8) | p[i];
  return v;
}
static uint32_t get32(const uint8_t *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

void buildRequest(uint8_t out[PACKET_SIZE], uint64_t transmitNtp) {
  for (size_t i = 0; i < PACKET_SIZE; i++) out[i] = 0;
  out[0] = (0 << 6) | (4 << 3) | 3;  // LI 0, VN 4, mode 3 (client)
  put64(out + 40, transmitNtp);
}

struct ErrorText {
  Error error;
  const char *text;
};

static const ErrorText ERROR_TEXTS[] = {
    {Error::None, "ok"},
    {Error::ShortPacket, "short packet"},
    {Error::NotServer, "not a server reply"},
    {Error::KissOfDeath, "kiss-of-death"},
    {Error::Unsynchronized, "server not synchronized"},
    {Error::OriginMismatch, "reply does not match request"},
    {Error::ZeroTransmit, "no transmit time"},
};

const char *errorText(Error e) {
  for (const auto &t : ERROR_TEXTS)
    if (t.error == e) return t.text;
  return "?";
}

Error parseReply(const uint8_t *buf, size_t len, uint64_t expectedOriginate, Reply &r) {
  if (len < PACKET_SIZE) return Error::ShortPacket;
  r.leap = buf[0] >> 6;
  r.version = (buf[0] >> 3) & 7;
  r.mode = buf[0] & 7;
  r.stratum = buf[1];
  r.poll = (int8_t)buf[2];
  r.precision = (int8_t)buf[3];
  r.refId = get32(buf + 12);
  r.reference = get64(buf + 16);
  r.originate = get64(buf + 24);
  r.receive = get64(buf + 32);
  r.transmit = get64(buf + 40);
  if (r.mode != 4) return Error::NotServer;
  if (r.originate != expectedOriginate) return Error::OriginMismatch;
  if (r.stratum == 0) return Error::KissOfDeath;
  if (r.leap == 3 || r.stratum > 15) return Error::Unsynchronized;
  if (r.transmit == 0) return Error::ZeroTransmit;
  return Error::None;
}

int64_t offsetUs(int64_t t1, int64_t t2, int64_t t3, int64_t t4) { return ((t2 - t1) + (t3 - t4)) / 2; }
int64_t delayUs(int64_t t1, int64_t t2, int64_t t3, int64_t t4) { return (t4 - t1) - (t3 - t2); }

}  // namespace sntp
