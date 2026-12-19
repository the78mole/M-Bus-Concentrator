#include "live.h"

#include <ArduinoJson.h>
#include <WebSocketsServer.h>
#include <esp_random.h>

#include "app.h"
#include "auth.h"
#include "dlog.h"

namespace live {
namespace {
constexpr uint32_t LOG_MS = 250;        // batch log lines
constexpr uint32_t STATUS_MS = 10000;   // status heartbeat; changes are pushed at once, the UI counts clocks down locally
constexpr uint32_t TICKET_MS = 30000;   // a ticket must be used within 30 s
constexpr size_t TICKETS = 4;

WebSocketsServer ws(PORT);

struct Client {
  bool on = false;
  uint32_t logSent = 0;  // dlog offset already sent
  bool wantStatus = false;
  bool wantHello = false;
};
Client g_clients[WEBSOCKETS_SERVER_CLIENT_MAX];

struct Ticket {
  char hex[33] = {0};
  uint32_t at = 0;  // 0 = unused
};
Ticket g_tickets[TICKETS];
size_t g_ticketNext = 0;

uint32_t g_lastLog = 0, g_lastStatus = 0, g_lastState = ~0u;
char g_boot[9];  // random id per boot: lets a reconnecting browser resume the log

bool takeTicket(const String &t) {
  if (t.length() != 32) return false;
  for (Ticket &k : g_tickets) {
    if (!k.at || millis() - k.at > TICKET_MS) continue;
    if (t.equalsConstantTime(k.hex)) {
      k.at = 0;
      return true;
    }
  }
  return false;
}

// value of query parameter `key` in the request path, e.g. "/?t=<ticket>&b=<boot>&s=<offset>"
String param(const char *url, const char *key) {
  String u(url), k = String(key) + "=";
  int q = u.indexOf('?');
  if (q < 0) return String();
  for (int i = q + 1; i < (int)u.length();) {
    int amp = u.indexOf('&', i);
    if (amp < 0) amp = u.length();
    if (u.substring(i, i + k.length()) == k) return u.substring(i + k.length(), amp);
    i = amp + 1;
  }
  return String();
}

void onEvent(uint8_t num, WStype_t type, uint8_t *payload, size_t) {
  if (num >= WEBSOCKETS_SERVER_CLIENT_MAX) return;
  if (type == WStype_CONNECTED) {
    const char *url = (const char *)payload;
    if (auth::enabled() && !takeTicket(param(url, "t"))) {
      dlog::printf("live: client %u refused (no valid ticket)\n", num);
      ws.disconnect(num);
      return;
    }
    // same boot: resume the log where the browser left off; otherwise send the whole buffer
    uint32_t since = param(url, "b") == g_boot ? strtoul(param(url, "s").c_str(), nullptr, 10) : 0;
    g_clients[num] = Client{true, since, true, true};
    dlog::printf("live: client %u connected from %s, %d open\n", num, ws.remoteIP(num).toString().c_str(),
                 clients());
  } else if (type == WStype_DISCONNECTED) {
    if (g_clients[num].on) dlog::printf("live: client %u disconnected\n", num);
    g_clients[num].on = false;
  }
}

void send(uint8_t num, JsonDocument &d) {
  String s;
  serializeJson(d, s);
  ws.sendTXT(num, s);
}

void pushLog() {
  for (uint8_t i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) {
    Client &c = g_clients[i];
    if (!c.on) continue;
    uint32_t next;
    bool lost;
    String text = dlog::read(c.logSent, next, lost);
    if (text.isEmpty() && !(lost && c.logSent)) {
      c.logSent = next;
      continue;
    }
    JsonDocument d;
    d["t"] = "log";
    d["text"] = text;
    d["lost"] = lost && c.logSent != 0;  // the first batch is the backlog, not a loss
    d["next"] = next;
    text = String();
    send(i, d);
    c.logSent = next;
  }
}

void pushHello() {
  for (uint8_t i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) {
    Client &c = g_clients[i];
    if (!c.on || !c.wantHello) continue;
    JsonDocument d;
    d["t"] = "hello";
    d["boot"] = g_boot;
    d["version"] = FW_VERSION;
    send(i, d);
    c.wantHello = false;
  }
}

void pushStatus(bool all) {
  String s;
  for (uint8_t i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) {
    Client &c = g_clients[i];
    if (!c.on || !(all || c.wantStatus)) continue;
    if (s.isEmpty()) s = String("{\"t\":\"status\",\"status\":") + app::statusJson() + "}";
    ws.sendTXT(i, s);
    c.wantStatus = false;
  }
}
}  // namespace

void begin() {
  snprintf(g_boot, sizeof g_boot, "%08lx", (unsigned long)esp_random());
  ws.begin();
  ws.onEvent(onEvent);
  // drops browsers that vanished without closing (sleeping laptop, lost WiFi)
  ws.enableHeartbeat(15000, 5000, 2);
  dlog::printf("live: WebSocket on port %u\n", PORT);
}

void loop() {
  ws.loop();
  pushHello();
  uint32_t now = millis();
  uint32_t state = app::stateVersion();
  bool changed = state != g_lastState;
  if (changed || now - g_lastStatus >= STATUS_MS) {
    g_lastState = state;
    g_lastStatus = now;
    pushStatus(true);
  } else {
    pushStatus(false);  // newly connected clients
  }
  if (now - g_lastLog >= LOG_MS) {
    g_lastLog = now;
    pushLog();
  }
}

String newTicket() {
  uint8_t b[16];
  esp_fill_random(b, sizeof b);
  Ticket &k = g_tickets[g_ticketNext++ % TICKETS];
  for (size_t i = 0; i < sizeof b; i++) snprintf(k.hex + 2 * i, 3, "%02x", b[i]);
  k.at = millis() | 1;
  return String(k.hex);
}

void disconnectAll() {
  for (uint8_t i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++)
    if (g_clients[i].on) {
      g_clients[i].on = false;
      ws.disconnect(i);
    }
}

const char *bootId() { return g_boot; }

int clients() {
  int n = 0;
  for (const Client &c : g_clients) n += c.on;
  return n;
}
}  // namespace live
