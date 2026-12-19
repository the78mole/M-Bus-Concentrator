// Formats M-Bus variable data exactly like libmbus (rscada/libmbus, mbus_frame_xml):
// same record split, same function/unit/value strings, values unscaled. Used for the
// MQTT payload, so consumers of existing libmbus-based setups keep working unchanged.
// Plain C++17, no Arduino dependencies (host-testable).
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <ctime>
#include <string>

namespace mbus {
namespace libmbus {

struct Header {
  std::string id;            // BCD ID as printed, e.g. "71748504"
  std::string manufacturer;  // "LUG"
  int version = 0;
  std::string productName;   // "" if libmbus does not know the meter
  std::string medium;        // "Heat: Outlet"
  int access = 0;
  std::string status;        // two hex digits
  std::string signature;     // four hex digits
};

struct Record {
  int id = 0;                // running record number over all frames
  int frame = -1;            // frame number in a multi-telegram reply, -1 for a single frame
  std::string function;      // "Instantaneous value", "Manufacturer specific", ...
  bool hasDetails = false;   // StorageNumber/Unit present (false for DIF 0F/1F records)
  long storage = 0;
  long tariff = -1;          // -1: no DIFE (libmbus then omits Tariff and Device)
  int device = 0;
  std::string unit;          // "Energy (kWh)", "Flow temperature (1e-1 deg C)"
  std::string value;         // unscaled, as libmbus prints it
  // raw coding, for consumers that need the meaning (e.g. Home Assistant discovery)
  uint8_t dif = 0;
  uint8_t vif = 0;
  uint8_t vife0 = 0;         // first VIFE, 0 if none
};

// Parses the long frames in raw (back to back, as stored per meter) and calls onRecord
// for every record. Returns false with err set when a frame cannot be parsed.
bool parse(const uint8_t *raw, size_t len, Header &header, const std::function<void(const Record &)> &onRecord,
           std::string &err);

using Sink = std::function<void(const char *, size_t)>;

// Writes the reading as the JSON that existing libmbus setups publish: libmbus' XML
// (mbus_frame_xml) converted to JSON, i.e. XML-escaped strings, attributes as "_id" /
// "_frame", every value a string, pretty-printed with two spaces, no trailing newline.
// readAt is the read time (UTC, "Timestamp" of every record; omitted when 0).
// Output goes to sink in pieces; call it twice to learn the length first.
bool writeJson(const uint8_t *raw, size_t len, time_t readAt, const Sink &sink, std::string &err);

// Pieces exposed for tests.
std::string unitPrefix(int exp);
std::string mediumName(uint8_t medium);

}  // namespace libmbus
}  // namespace mbus
