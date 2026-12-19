// MQTT publisher (plain TCP, user/password; no TLS: a handshake needs ~40 kB RAM).
// After every successful meter read it publishes the reading in the libmbus JSON
// format to <base topic>/<secondary address>, like existing libmbus-based setups.
// Availability: <client id>/status = online/offline (last will, retained).
// Command: publishing anything to <client id>/cmd/poll polls all meters now.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

namespace mqtt {
void begin(const char *hostname);  // loads the settings, starts the MQTT task
// Settings without the password (hasPassword instead), plus the connection state.
void toJson(JsonObject o);
// Partial update: only the given keys change; "password" is write-only, "" keeps it.
bool update(JsonObjectConst in, String &err);
}  // namespace mqtt
