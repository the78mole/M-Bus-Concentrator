// Simple SNTP client. Asks the default gateway first (most routers run an NTP
// server), falls back to pool.ntp.org when the gateway does not answer.
// A server set in the settings replaces the gateway as first choice.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

namespace ntpclient {
void begin();                            // starts the sync task
void setServer(const String &server);    // "" = default gateway
void requestSync();                      // sync now (e.g. after a settings change)
void toJson(JsonObject o);               // state for /api/status
}  // namespace ntpclient
