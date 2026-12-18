// Simple SNTP client. By default it asks the default gateway first (most routers
// run an NTP server) and falls back to the configured server (default
// pool.ntp.org) when the gateway does not answer.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

namespace ntpclient {
void begin();                            // starts the sync task
void configure(bool useGateway, const String &server);  // server may be "" if useGateway
void requestSync();                      // sync now (e.g. after a settings change)
void toJson(JsonObject o);               // state for /api/status
}  // namespace ntpclient
