// Live push channel for the web UI: one WebSocket per browser (port 81) carrying
// log lines and status updates, so the page does not poll. REST stays for actions,
// configuration and the readings themselves (fetched when the status reports a new poll).
#pragma once
#include <Arduino.h>

namespace live {
constexpr uint16_t PORT = 81;
void begin();
void loop();
// One-time ticket for opening the socket while a web password is set
// (browsers cannot send Basic Auth on a WebSocket to another port).
String newTicket();
int clients();
// Closes all live connections, e.g. after the web password changed (they re-authenticate).
void disconnectAll();
// Random id of this boot; the log offsets of /api/log and the socket belong to it.
const char *bootId();
}  // namespace live
