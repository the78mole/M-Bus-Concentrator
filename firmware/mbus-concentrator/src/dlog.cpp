#include "dlog.h"

#include <stdarg.h>
#include <memory>
#include <new>
#include <time.h>

namespace dlog {
namespace {
char g_buf[CAPACITY];
uint32_t g_total = 0;  // bytes ever written; g_buf holds the last min(g_total, CAPACITY)
portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;

void append(const char *s, size_t n) {
  portENTER_CRITICAL(&g_mux);
  for (size_t i = 0; i < n; i++) g_buf[(g_total + i) % CAPACITY] = s[i];
  g_total += n;
  portEXIT_CRITICAL(&g_mux);
}

// "HH:MM:SS " local time once the clock is set, else "+<uptime>s "
size_t stamp(char *out, size_t len) {
  time_t now = time(nullptr);
  if (now > 1700000000) {
    struct tm tm;
    localtime_r(&now, &tm);
    return strftime(out, len, "%H:%M:%S ", &tm);
  }
  return snprintf(out, len, "+%lus ", (unsigned long)(millis() / 1000));
}

void line(const char *msg) {
  while (*msg == '\n') msg++;  // leading blank lines only make sense on a terminal
  size_t n = strlen(msg);
  while (n && (msg[n - 1] == '\n' || msg[n - 1] == '\r')) n--;
  // stamp + message + newline in one buffer: one append (atomic under the lock) and one
  // serial write, so lines from different tasks never interleave
  char buf[16 + 256 + 1];
  size_t ts = stamp(buf, 16);
  if (n > sizeof(buf) - ts - 1) n = sizeof(buf) - ts - 1;
  memcpy(buf + ts, msg, n);
  buf[ts + n] = '\n';
  Serial.write((const uint8_t *)buf + ts, n + 1);
  append(buf, ts + n + 1);
}
}  // namespace

void printf(const char *fmt, ...) {
  char msg[256];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof msg, fmt, ap);
  va_end(ap);
  line(msg);
}

void println(const char *s) { line(s); }

String read(uint32_t since, uint32_t &next, bool &lost) {
  // copy under the lock into a buffer allocated beforehand (no malloc inside a critical section)
  std::unique_ptr<char[]> tmp(new (std::nothrow) char[CAPACITY]);
  if (!tmp) { next = since; lost = false; return String(); }
  portENTER_CRITICAL(&g_mux);
  uint32_t total = g_total;
  uint32_t oldest = total > CAPACITY ? total - CAPACITY : 0;
  // a client offset beyond the end means the device restarted: send everything we have
  if (since > total) since = oldest;
  lost = since < oldest;
  uint32_t from = lost ? oldest : since;
  size_t n = total - from;
  for (size_t i = 0; i < n; i++) tmp[i] = g_buf[(from + i) % CAPACITY];
  portEXIT_CRITICAL(&g_mux);
  next = total;
  const char *p = tmp.get(), *end = p + n;
  if (lost) {  // the oldest line is cut off: start after its newline
    const char *nl = (const char *)memchr(p, '\n', n);
    p = nl ? nl + 1 : end;
  }
  String out;
  out.concat(p, end - p);
  return out;
}
}  // namespace dlog
