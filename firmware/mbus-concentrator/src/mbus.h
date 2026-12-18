// M-Bus master frame I/O on UART1. Decoding lives in lib/mbus_proto.
#pragma once
#include <Arduino.h>

#include "mbus_proto.h"

namespace mbus {

void begin(int rxPin, int txPin);
void setBaud(uint32_t baud);

// SND_NKE, returns true if the slave acknowledged with E5.
bool sndNke(uint8_t address, uint32_t baud);

// SND_NKE + REQ_UD2 (incl. follow-up telegrams). Returns false and sets err on failure.
bool readMeter(uint8_t address, uint32_t baud, Telegram &out, String &err);

}  // namespace mbus
