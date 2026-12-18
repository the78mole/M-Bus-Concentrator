// M-Bus (EN 13757-2/-3) master: frame I/O and variable data structure decoder.
#pragma once
#include <Arduino.h>
#include <vector>

namespace mbus {

struct Record {
  String name;     // e.g. "Energy", "Flow temperature"
  String unit;     // e.g. "kWh", "°C" (empty for text/date values)
  double value;    // scaled numeric value (valid if isNumber)
  bool isNumber;
  String text;     // date, ID, plain text or raw hex for unknown records
  uint32_t storage;
  uint8_t tariff;
  uint8_t subunit;
  uint8_t function;  // 0 = instantaneous, 1 = max, 2 = min, 3 = error
};

struct Telegram {
  uint8_t address = 0;
  uint32_t id = 0;            // identification number (decoded BCD)
  String manufacturer;        // three-letter code, e.g. "LUG", "ZRI"
  uint8_t version = 0;
  uint8_t medium = 0;
  uint8_t access = 0;
  uint8_t status = 0;
  uint8_t frames = 0;         // number of telegrams read (multi-telegram)
  std::vector<Record> records;
  String raw;                 // hex dump of all telegrams, one per line
};

void begin(int rxPin, int txPin);
void setBaud(uint32_t baud);

// SND_NKE, returns true if the slave acknowledged with E5.
bool sndNke(uint8_t address, uint32_t baud);

// SND_NKE + REQ_UD2 (incl. follow-up telegrams). Returns false and sets err on failure.
bool readMeter(uint8_t address, uint32_t baud, Telegram &out, String &err);

const char *mediumName(uint8_t medium);

}  // namespace mbus
