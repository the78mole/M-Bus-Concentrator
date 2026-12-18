// SNTP v4 (RFC 4330) client packet handling. Pure C++, no platform dependencies,
// so it is unit-tested natively (pio test -e native).
#pragma once
#include <cstddef>
#include <cstdint>

namespace sntp {

constexpr size_t PACKET_SIZE = 48;
constexpr uint16_t PORT = 123;

// NTP timestamp: 32.32 fixed point seconds since 1900-01-01 (era 0).
uint64_t unixUsToNtp(int64_t unixUs);
// Converts back; timestamps with the top bit clear are taken as era 1 (2036..2104).
int64_t ntpToUnixUs(uint64_t ntp);

// Client request (LI=0, VN=4, Mode=3). The transmit timestamp is what the server
// echoes back as originate timestamp, so we use it to match the reply.
void buildRequest(uint8_t out[PACKET_SIZE], uint64_t transmitNtp);

struct Reply {
  uint8_t leap = 0, version = 0, mode = 0, stratum = 0;
  int8_t poll = 0, precision = 0;
  uint32_t refId = 0;
  uint64_t reference = 0, originate = 0, receive = 0, transmit = 0;
};

enum class Error {
  None,
  ShortPacket,     // fewer than 48 bytes
  NotServer,       // mode is not 4 (server)
  KissOfDeath,     // stratum 0 (refId holds the kiss code, e.g. "RATE")
  Unsynchronized,  // leap indicator 3 or stratum > 15
  OriginMismatch,  // reply does not belong to our request
  ZeroTransmit,    // server sent no time
};
const char *errorText(Error e);

Error parseReply(const uint8_t *buf, size_t len, uint64_t expectedOriginate, Reply &out);

// Clock offset and round-trip delay from the four timestamps (all unix µs):
// t1 request sent (client), t2 request received (server), t3 reply sent (server),
// t4 reply received (client).
int64_t offsetUs(int64_t t1, int64_t t2, int64_t t3, int64_t t4);
int64_t delayUs(int64_t t1, int64_t t2, int64_t t3, int64_t t4);

}  // namespace sntp
