// M-Bus (EN 13757-2/-3) protocol helpers: frame building, long frame
// validation and decoding of the variable data structure (CI 0x72/0x76/0x78).
// Plain C++17, no Arduino dependencies, so it can be unit-tested on the host.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mbus {

// C field values
constexpr uint8_t C_SND_NKE = 0x40;
constexpr uint8_t C_REQ_UD2 = 0x5B;  // FCV=1, FCB=0
constexpr uint8_t FCB = 0x20;
constexpr uint8_t ACK = 0xE5;
constexpr uint8_t ADDR_BROADCAST_REPLY = 0xFE;  // 254
constexpr uint8_t ADDR_SECONDARY = 0xFD;        // 253: the meter selected by secondary address
constexpr uint8_t C_SND_UD = 0x53;              // FCV=1, FCB=0
constexpr uint8_t CI_DATA_SEND = 0x51;
constexpr uint8_t CI_SELECT = 0x52;
constexpr uint8_t MAX_PRIMARY_ADDRESS = 250;

// Secondary address (EN 13757-3): ID (8 BCD digits), manufacturer, version, medium.
// Digits and bytes may be wildcards: an ID nibble 0xF, 0xFFFF / 0xFF for the rest.
// String form as used by libmbus: 16 hex chars "IIIIIIII MMMM VV MM" without spaces,
// ID as printed digits, manufacturer bytes in wire order, e.g. "71748504A7320704".
struct SecondaryAddress {
  uint32_t id = 0xFFFFFFFF;  // BCD nibbles, most significant digit first (as printed)
  uint16_t manufacturer = 0xFFFF;
  uint8_t version = 0xFF;
  uint8_t medium = 0xFF;
};
std::string formatSecondary(const SecondaryAddress &s);
bool parseSecondary(const std::string &str, SecondaryAddress &out);
// Sets digit pos (0 = first printed digit) of the ID to value (0..9, 0xF = wildcard).
void setIdDigit(SecondaryAddress &s, int pos, uint8_t value);
// 0x71748504 -> 71748504 (BCD nibbles as printed to a number)
uint32_t bcdToUint32(uint32_t bcd);

struct Record {
  std::string name;      // e.g. "Energy", "Flow temperature"
  std::string unit;      // e.g. "kWh", "°C" (empty for text/date values)
  double value = 0;      // scaled numeric value (valid if isNumber)
  bool isNumber = false;
  std::string text;      // date, ID, plain text or raw hex for unknown records
  uint32_t storage = 0;
  uint8_t tariff = 0;
  uint16_t subunit = 0;
  uint8_t function = 0;  // 0 = instantaneous, 1 = max, 2 = min, 3 = error
};

struct Telegram {
  uint8_t address = 0;        // A field of the first response (the meter's primary address)
  uint32_t id = 0;            // identification number (decoded BCD)
  uint32_t idBcd = 0;         // identification number as raw BCD nibbles
  uint16_t manufacturerId = 0;
  std::string manufacturer;   // three-letter code, e.g. "LUG", "ZRI"
  uint8_t version = 0;
  uint8_t medium = 0;
  uint8_t access = 0;
  uint8_t status = 0;
  uint8_t frames = 0;         // number of telegrams decoded (multi-telegram)
  std::vector<Record> records;
  std::vector<uint8_t> raw;   // all received long frames, back to back
};

// Builds a short frame (10 C A CS 16) into out[5].
void buildShortFrame(uint8_t c, uint8_t a, uint8_t out[5]);

// Builds a long frame 68 L L 68 C A CI data CS 16.
std::vector<uint8_t> buildLongFrame(uint8_t c, uint8_t a, uint8_t ci, const uint8_t *data, size_t n);
// SND_UD to 253 with CI 0x52: selects the meter(s) matching the (wildcard) address.
std::vector<uint8_t> buildSelectFrame(const SecondaryAddress &s);
// SND_UD with CI 0x51, DIF 01 VIF 7A: writes a new primary address.
std::vector<uint8_t> buildSetPrimaryFrame(uint8_t address, uint8_t newAddress);
// Secondary address of a decoded telegram (needs CI 0x72/0x76).
SecondaryAddress secondaryOf(const Telegram &t);

// Number of bytes a long frame starting with 68 L L 68 occupies, or 0 if the
// four header bytes are not a valid long frame header.
size_t longFrameLength(const uint8_t *hdr4);

// Checks start/stop bytes, length fields and checksum of a complete long frame.
bool checkLongFrame(const uint8_t *buf, size_t len, std::string &err);

// Decodes one RSP_UD long frame and appends it to t. The fixed header (ID,
// manufacturer, ...) is taken from the first frame (t.frames == 0).
// `more` is set if the frame ends with DIF 0x1F (more data in the next telegram).
bool decodeLongFrame(const uint8_t *buf, size_t len, Telegram &t, bool &more, std::string &err);

// Decodes variable data records. Returns true if DIF 0x1F was seen.
bool parseRecords(const uint8_t *d, size_t n, std::vector<Record> &out);

// Decodes a sequence of long frames (as in Telegram::raw) into t.
bool decodeFrames(const uint8_t *buf, size_t len, Telegram &t, std::string &err);
// Hex dump of t.raw, one line per frame.
std::string rawHex(const Telegram &t);

std::string manufacturerCode(uint16_t m);
const char *mediumName(uint8_t medium);
std::string toHex(const uint8_t *p, size_t n);

}  // namespace mbus
