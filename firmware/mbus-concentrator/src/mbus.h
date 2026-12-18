// M-Bus master frame I/O on UART1. Decoding lives in lib/mbus_proto.
#pragma once
#include <Arduino.h>

#include "mbus_proto.h"

namespace mbus {

void begin(int rxPin, int txPin);
void setBaud(uint32_t baud);
// millis() of the last byte sent or received (for the activity LED)
uint32_t lastActivityMs();

// SND_NKE, returns true if the slave acknowledged with E5.
bool sndNke(uint8_t address, uint32_t baud);

// SND_NKE + REQ_UD2 (incl. follow-up telegrams). Returns false and sets err on failure.
// out.address is the A field the meter answered with.
bool readMeter(uint8_t address, uint32_t baud, Telegram &out, String &err);

// --- secondary addressing (EN 13757-3) ---
enum class Probe { None, Single, Collision };
// Selects the meter(s) matching a (wildcard) secondary address. Single = one clean E5.
Probe select(const SecondaryAddress &s, uint32_t baud);
// Select + REQ_UD2 to address 253 (incl. follow-up telegrams), deselects afterwards.
bool readMeterSecondary(const SecondaryAddress &s, uint32_t baud, Telegram &out, String &err);
// Wildcard search over the ID digits. onFound is called for every meter read;
// onProgress with the current mask; abort is polled between steps.
struct SecondaryScanCallbacks {
  void (*onFound)(const Telegram &t, void *ctx);
  void (*onProgress)(const SecondaryAddress &mask, void *ctx);
  volatile bool *abort;
  void *ctx;
};
void scanSecondary(uint32_t baud, const SecondaryScanCallbacks &cb);
// Writes a new primary address into the meter with this secondary address and
// verifies it by reading the meter at the new address.
bool setPrimaryAddress(const SecondaryAddress &s, uint8_t newAddress, uint32_t baud, String &err);

}  // namespace mbus
