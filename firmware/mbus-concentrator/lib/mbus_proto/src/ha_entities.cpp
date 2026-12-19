#include "ha_entities.h"

#include <cmath>
#include <cstdio>

#include "libmbus_fmt.h"

namespace mbus {
namespace ha {

namespace {

struct Kind {
  uint8_t ext;     // 0: primary VIF, 0xFB: first VIFE after VIF FB
  uint8_t lo, hi;  // code range (without extension bit)
  int8_t exp;      // factor = 10^((code - lo) + exp) * mul
  double mul;      // unit conversion (per minute/second -> per hour, J/h -> kW)
  const char *key, *name, *deviceClass, *unit, *stateClass;
};

// EN 13757-3 VIF codes -> HA sensor. Energy in kWh (works in the energy dashboard),
// power in kW, volume in m³.
const Kind KINDS[] = {
    {0, 0x00, 0x07, -6, 1, "energy", "Energy", "energy", "kWh", "total_increasing"},
    {0xFB, 0x00, 0x01, 2, 1, "energy", "Energy", "energy", "kWh", "total_increasing"},
    {0, 0x08, 0x0F, -9, 1, "energy_gj", "Energy", "energy", "GJ", "total_increasing"},
    {0xFB, 0x08, 0x09, -1, 1, "energy_gj", "Energy", "energy", "GJ", "total_increasing"},
    {0, 0x10, 0x17, -6, 1, "volume", "Volume", "volume", "m\xC2\xB3", "total_increasing"},
    {0, 0x28, 0x2F, -6, 1, "power", "Power", "power", "kW", "measurement"},
    {0, 0x30, 0x37, 0, 1 / 3.6e6, "power", "Power", "power", "kW", "measurement"},
    {0, 0x38, 0x3F, -6, 1, "flow", "Volume flow", "volume_flow_rate", "m\xC2\xB3/h", "measurement"},
    {0, 0x40, 0x47, -7, 60, "flow", "Volume flow", "volume_flow_rate", "m\xC2\xB3/h", "measurement"},
    {0, 0x48, 0x4F, -9, 3600, "flow", "Volume flow", "volume_flow_rate", "m\xC2\xB3/h", "measurement"},
    {0, 0x58, 0x5B, -3, 1, "flow_temp", "Flow temperature", "temperature", "\xC2\xB0" "C", "measurement"},
    {0, 0x5C, 0x5F, -3, 1, "return_temp", "Return temperature", "temperature", "\xC2\xB0" "C", "measurement"},
    {0, 0x60, 0x63, -3, 1, "temp_diff", "Temperature difference", nullptr, "K", "measurement"},
    {0, 0x64, 0x67, -3, 1, "ext_temp", "External temperature", "temperature", "\xC2\xB0" "C", "measurement"},
    {0, 0x68, 0x6B, -3, 1, "pressure", "Pressure", "pressure", "bar", "measurement"},
};

const Kind *kindOf(const libmbus::Record &r) {
  bool fb = r.vif == 0xFB;
  uint8_t code = (fb ? r.vife0 : r.vif) & 0x7F;
  if (!fb && (r.vif & 0x7F) >= 0x7B) return nullptr;  // extensions, plain text, manufacturer
  for (const auto &k : KINDS)
    if (k.ext == (fb ? 0xFB : 0) && code >= k.lo && code <= k.hi) return &k;
  return nullptr;
}

}  // namespace

bool entities(const uint8_t *raw, size_t len, std::vector<Entity> &out, std::string &err) {
  out.clear();
  libmbus::Header h;
  return libmbus::parse(raw, len, h, [&](const libmbus::Record &r) {
    // current value only: instantaneous, storage 0, no DIFE (tariff/subunit)
    if (!r.hasDetails || r.function != "Instantaneous value" || r.storage != 0 || r.tariff >= 0) return;
    if (r.vif & 0x80 && r.vif != 0xFB) return;  // orthogonal VIFEs change the meaning
    const Kind *k = kindOf(r);
    if (!k) return;
    for (const auto &e : out)
      if (e.key == k->key || e.libmbusUnit == r.unit) return;  // the first one wins
    uint8_t code = (r.vif == 0xFB ? r.vife0 : r.vif) & 0x7F;
    out.push_back({k->key, k->name, k->deviceClass, k->unit, k->stateClass, r.unit,
                   std::pow(10.0, (code - k->lo) + k->exp) * k->mul});
  }, err);
}

std::string valueTemplate(const Entity &e) {
  char f[24];
  snprintf(f, sizeof(f), "%.12g", e.factor);
  // units in the payload are XML-escaped like everything libmbus prints; none of the
  // selected units contains & < > " or a quote
  return "{{ (value_json.MBusData.DataRecord | selectattr('Unit', 'eq', '" + e.libmbusUnit +
         "') | selectattr('StorageNumber', 'eq', '0') | selectattr('Function', 'eq', 'Instantaneous value')"
         " | rejectattr('Tariff', 'defined') | map(attribute='Value') | first | float(0) * " +
         f + ") | round(6) }}";
}

}  // namespace ha
}  // namespace mbus
