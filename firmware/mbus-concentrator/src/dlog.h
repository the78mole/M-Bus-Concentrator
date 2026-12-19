#pragma once
#include <Arduino.h>

// Log lines go to the serial port as before and into a small RAM ring buffer,
// which the web UI's "Log" tab reads through GET /api/log?since=<offset>.
namespace dlog {
constexpr size_t CAPACITY = 6144;  // bytes of recent log text kept in RAM

void printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void println(const char *s);

// Text written after byte offset `since` (offsets count all bytes ever logged).
// Sets `next` to the offset after the returned text. If older text was already
// overwritten, returns from the oldest complete line and sets `lost`.
String read(uint32_t since, uint32_t &next, bool &lost);
}  // namespace dlog
