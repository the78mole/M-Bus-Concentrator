// Home Assistant MQTT discovery: which values of a meter become sensors, and how HA
// gets them out of the libmbus JSON payload (unscaled strings, scale in the unit text).
// Plain C++17, host-testable.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mbus {
namespace ha {

struct Entity {
  std::string key;          // unique per meter, e.g. "energy", "flow_temp"
  const char *name;         // entity name (the device carries the meter name)
  const char *deviceClass;  // nullptr: none
  const char *unit;         // unit_of_measurement
  const char *stateClass;
  std::string libmbusUnit;  // "Unit" text of the record in the payload
  double factor;            // payload value * factor = value in unit
};

// The current values (storage 0, instantaneous, no tariff) the meter reports, one per
// kind, in telegram order. false with err if the frames cannot be parsed.
bool entities(const uint8_t *raw, size_t len, std::vector<Entity> &out, std::string &err);

// Jinja template that picks the record by its unit text from the libmbus JSON and scales
// it. Selecting by unit (not by index) survives meters that reorder their records.
std::string valueTemplate(const Entity &e);

}  // namespace ha
}  // namespace mbus
