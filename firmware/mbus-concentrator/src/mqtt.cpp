#include "mqtt.h"

#include <Preferences.h>
#include <PubSubClient.h>
#include <WiFi.h>

#include <algorithm>
#include <vector>

#include "app.h"
#include "dlog.h"
#include "ha_entities.h"
#include "libmbus_fmt.h"

namespace mqtt {

namespace {

struct Settings {
  bool enabled = false;
  String host;
  uint16_t port = 1883;
  String user;
  String password;
  String clientId;
  String baseTopic = "mbusmeters";
  bool retain = false;
  bool discovery = true;               // Home Assistant MQTT discovery
  String discoveryPrefix = "homeassistant";
};

const char *NS = "mqtt";
constexpr uint32_t RETRY_MIN_MS = 5000;
constexpr uint32_t RETRY_MAX_MS = 300000;
constexpr size_t MAX_METERS = 32;

SemaphoreHandle_t g_mtx;
Settings g_set;          // guarded by g_mtx
uint32_t g_setVersion;   // bumped on every change, makes the task reconnect
String g_host;           // hostname, default client id

// state for /api/mqtt (written by the task, read by the web server)
volatile int g_state = 0;         // PubSubClient state, see stateText()
volatile bool g_connected = false;
volatile uint32_t g_published = 0;
volatile time_t g_lastPublish = 0;
String g_lastError;               // guarded by g_mtx

WiFiClient g_net;
PubSubClient g_client(g_net);
volatile bool g_pollCmd = false;

struct StateText {
  int code;
  const char *text;
};
const StateText STATE_TEXTS[] = {
    {MQTT_CONNECTION_TIMEOUT, "timeout"},
    {MQTT_CONNECTION_LOST, "connection lost"},
    {MQTT_CONNECT_FAILED, "broker not reachable"},
    {MQTT_DISCONNECTED, "disconnected"},
    {MQTT_CONNECTED, "connected"},
    {MQTT_CONNECT_BAD_PROTOCOL, "bad protocol"},
    {MQTT_CONNECT_BAD_CLIENT_ID, "client id rejected"},
    {MQTT_CONNECT_UNAVAILABLE, "broker unavailable"},
    {MQTT_CONNECT_BAD_CREDENTIALS, "wrong user or password"},
    {MQTT_CONNECT_UNAUTHORIZED, "not authorized"},
};
const char *stateText(int s) {
  for (const auto &t : STATE_TEXTS)
    if (t.code == s) return t.text;
  return "unknown";
}

Settings copySettings(uint32_t &version) {
  xSemaphoreTake(g_mtx, portMAX_DELAY);
  Settings s = g_set;
  version = g_setVersion;
  xSemaphoreGive(g_mtx);
  if (s.clientId.isEmpty()) s.clientId = g_host;
  return s;
}

void load() {
  Preferences p;
  Settings s;
#if defined(ENV_MQTT_HOST) && !defined(RELEASE_BUILD)
  // dev builds: .env provides the defaults until settings are saved on the device
  s.enabled = true;
  s.host = ENV_MQTT_HOST;
#ifdef ENV_MQTT_PORT
  s.port = atoi(ENV_MQTT_PORT);
#endif
#ifdef ENV_MQTT_USER
  s.user = ENV_MQTT_USER;
#endif
#ifdef ENV_MQTT_PASSWORD
  s.password = ENV_MQTT_PASSWORD;
#endif
#ifdef ENV_MQTT_BASE_TOPIC
  s.baseTopic = ENV_MQTT_BASE_TOPIC;
#endif
#endif
  if (p.begin(NS, true)) {
    if (p.isKey("host")) {
      s.enabled = p.getBool("on", false);
      s.host = p.getString("host", "");
      s.port = p.getUShort("port", 1883);
      s.user = p.getString("user", "");
      s.password = p.getString("pass", "");
      s.clientId = p.getString("cid", "");
      s.baseTopic = p.getString("base", "mbusmeters");
      s.retain = p.getBool("retain", false);
      s.discovery = p.getBool("disc", true);
      s.discoveryPrefix = p.getString("dpre", "homeassistant");
    }
    p.end();
  }
  g_set = s;
}

void store(const Settings &s) {
  Preferences p;
  if (!p.begin(NS, false)) return;
  p.putBool("on", s.enabled);
  p.putString("host", s.host);
  p.putUShort("port", s.port);
  p.putString("user", s.user);
  p.putString("pass", s.password);
  p.putString("cid", s.clientId);
  p.putString("base", s.baseTopic);
  p.putBool("retain", s.retain);
  p.putBool("disc", s.discovery);
  p.putString("dpre", s.discoveryPrefix);
  p.end();
}

// Topic suffix as used by libmbus-based setups: the 16 hex digit secondary address
// (ID as printed, manufacturer bytes in wire order, version, medium).
String secondaryOf(const std::vector<uint8_t> &raw) {
  const uint8_t *d = raw.data() + 7;  // user data of the first long frame
  char b[17];
  snprintf(b, sizeof(b), "%02X%02X%02X%02X%02X%02X%02X%02X", d[3], d[2], d[1], d[0], d[4], d[5], d[6], d[7]);
  return b;
}

void setError(const String &e) {
  xSemaphoreTake(g_mtx, portMAX_DELAY);
  g_lastError = e;
  xSemaphoreGive(g_mtx);
}

// Streams the payload twice: once to count its length (MQTT needs it up front), once to
// send. Avoids holding a 5-15 kB string per meter in RAM.
bool publishMeter(const Settings &s, const std::vector<uint8_t> &raw, time_t at) {
  if (raw.size() < 7 + 12) return false;
  String topic = s.baseTopic + "/" + secondaryOf(raw);
  std::string err;
  size_t len = 0;
  if (!mbus::libmbus::writeJson(raw.data(), raw.size(), at, [&](const char *, size_t n) { len += n; }, err)) {
    dlog::printf("mqtt: %s: %s\n", topic.c_str(), err.c_str());
    return false;
  }
  if (!g_client.beginPublish(topic.c_str(), len, s.retain)) return false;
  // the formatter emits many small pieces: collect them into TCP-sized chunks
  static uint8_t chunk[512];
  size_t fill = 0, sent = 0;
  auto flush = [&]() {
    sent += g_client.write(chunk, fill);
    fill = 0;
  };
  mbus::libmbus::writeJson(raw.data(), raw.size(), at, [&](const char *p, size_t n) {
    while (n) {
      size_t k = std::min(n, sizeof(chunk) - fill);
      memcpy(chunk + fill, p, k);
      fill += k;
      p += k;
      n -= k;
      if (fill == sizeof(chunk)) flush();
    }
  }, err);
  if (fill) flush();
  bool ok = g_client.endPublish() && sent == len;
  if (ok) {
    g_published = g_published + 1;
    g_lastPublish = time(nullptr);
  } else {
    dlog::printf("mqtt: publish to %s failed (%u of %u bytes)\n", topic.c_str(), (unsigned)sent, (unsigned)len);
  }
  return ok;
}

bool publishText(const String &topic, const String &payload, bool retain) {
  if (!g_client.beginPublish(topic.c_str(), payload.length(), retain)) return false;
  size_t n = g_client.write((const uint8_t *)payload.c_str(), payload.length());
  return g_client.endPublish() && n == payload.length();
}

String concentratorId(const Settings &s) { return "mbus_concentrator_" + s.clientId; }

void addOrigin(JsonDocument &d) {
  JsonObject o = d["origin"].to<JsonObject>();
  o["name"] = "M-Bus Concentrator";
  o["sw_version"] = FW_VERSION;
  o["support_url"] = "https://github.com/the78mole/M-Bus-Concentrator";
}

// The concentrator itself: one connectivity sensor on the status topic. The meters
// reference it as via_device.
bool discoverConcentrator(const Settings &s) {
  JsonDocument d;
  String id = concentratorId(s);
  d["name"] = "Status";
  d["unique_id"] = id + "_status";
  d["device_class"] = "connectivity";
  d["entity_category"] = "diagnostic";
  d["state_topic"] = s.clientId + "/status";
  d["payload_on"] = "online";
  d["payload_off"] = "offline";
  JsonObject dev = d["device"].to<JsonObject>();
  dev["identifiers"].to<JsonArray>().add(id);
  dev["name"] = "M-Bus Concentrator";
  dev["model"] = "ESP32-S2 M-Bus master";
  dev["sw_version"] = FW_VERSION;
  dev["configuration_url"] = "http://" + WiFi.localIP().toString() + "/";
  addOrigin(d);
  String out;
  serializeJson(d, out);
  return publishText(s.discoveryPrefix + "/binary_sensor/" + id + "/status/config", out, true);
}

// What a meter announces: its secondary address, name and value keys. A change in any
// of them sends the configs again.
String discoverySig(const std::vector<uint8_t> &raw, const String &meterName,
                    const std::vector<mbus::ha::Entity> &es) {
  String sig = secondaryOf(raw) + "|" + meterName;
  for (const auto &e : es) sig += String("|") + e.key.c_str();
  return sig;
}

String meterConfigTopic(const Settings &s, const String &sec, const mbus::ha::Entity &e) {
  return s.discoveryPrefix + "/sensor/mbus_" + sec + "/" + e.key.c_str() + "/config";
}

// One HA device per meter, one sensor per current value. Retained, so HA has them
// after its own restart; the readings themselves only need to arrive afterwards.
bool discoverMeter(const Settings &s, const std::vector<uint8_t> &raw, const String &meterName,
                   const std::vector<mbus::ha::Entity> &es) {
  std::string err;
  mbus::libmbus::Header h;
  mbus::libmbus::parse(raw.data(), raw.size(), h, [](const mbus::libmbus::Record &) {}, err);
  String sec = secondaryOf(raw), dev = "mbus_" + sec;
  bool ok = true;
  for (const auto &e : es) {
    JsonDocument d;
    d["name"] = e.name;
    d["unique_id"] = dev + "_" + e.key.c_str();
    d["state_topic"] = s.baseTopic + "/" + sec;
    d["value_template"] = mbus::ha::valueTemplate(e);
    if (e.deviceClass) d["device_class"] = e.deviceClass;
    d["unit_of_measurement"] = e.unit;
    d["state_class"] = e.stateClass;
    d["availability_topic"] = s.clientId + "/status";
    JsonObject dv = d["device"].to<JsonObject>();
    dv["identifiers"].to<JsonArray>().add(dev);
    dv["name"] = meterName;
    dv["manufacturer"] = h.manufacturer;
    dv["model"] = h.productName.empty() ? h.medium : h.productName;
    dv["serial_number"] = h.id;
    dv["via_device"] = concentratorId(s);
    addOrigin(d);
    String out;
    serializeJson(d, out);
    ok &= publishText(meterConfigTopic(s, sec, e), out, true);
  }
  dlog::printf("mqtt: discovery for %s (%s): %u sensors%s\n", meterName.c_str(), sec.c_str(), (unsigned)es.size(),
               ok ? "" : ", publish failed");
  return ok;
}

// Discovery switched off, or prefix/client id changed: empty retained configs make HA
// drop the entities announced under the old settings (for the meters known now).
void undiscover(const Settings &old) {
  publishText(old.discoveryPrefix + "/binary_sensor/" + concentratorId(old) + "/status/config", "", true);
  size_t n = std::min(app::meterCount(), MAX_METERS);
  for (size_t i = 0; i < n; i++) {
    std::vector<uint8_t> raw;
    time_t at;
    uint32_t seq;
    std::vector<mbus::ha::Entity> es;
    std::string err;
    if (!app::lastRaw(i, raw, at, seq) || !mbus::ha::entities(raw.data(), raw.size(), es, err)) continue;
    String sec = secondaryOf(raw);
    for (const auto &e : es) publishText(meterConfigTopic(old, sec, e), "", true);
  }
  dlog::println("mqtt: discovery configs removed");
}

void onMessage(char *topic, byte *, unsigned int) {
  if (String(topic).endsWith("/cmd/poll")) g_pollCmd = true;
}

void task(void *) {
  uint32_t version = 0, connectedVersion = UINT32_MAX;
  uint32_t retryMs = RETRY_MIN_MS, nextTry = 0;
  uint32_t sentSeq[MAX_METERS] = {};
  String discovered[MAX_METERS];  // discoverySig() announced since the last connect, "" = pending
  String discName[MAX_METERS];    // meter name at the last discovery check
  bool concDiscovered = false;
  uint32_t discRetryAt = 0;       // failed or empty discoveries are retried every 30 s
  g_client.setCallback(onMessage);
  g_client.setSocketTimeout(5);
  g_client.setKeepAlive(60);
  g_client.setBufferSize(512);  // only for subscriptions and small publishes; meters are streamed
  Settings s, conn;  // conn: the settings of the current connection
  String willTopic, host;
  for (;;) {
    s = copySettings(version);
    if (version != connectedVersion && g_client.connected()) {
      if (conn.discovery && (!s.discovery || s.discoveryPrefix != conn.discoveryPrefix || s.clientId != conn.clientId))
        undiscover(conn);
      g_client.publish(willTopic.c_str(), "offline", true);
      g_client.disconnect();
      dlog::println("mqtt: settings changed, reconnecting");
    }
    if (!s.enabled || s.host.isEmpty() || !WiFi.isConnected()) {
      if (g_client.connected()) g_client.disconnect();
      g_connected = false;
      g_state = MQTT_DISCONNECTED;
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }
    if (!g_client.connected()) {
      g_connected = false;
      if ((int32_t)(millis() - nextTry) < 0) {
        vTaskDelay(pdMS_TO_TICKS(200));
        continue;
      }
      host = s.host;  // PubSubClient keeps the pointer
      willTopic = s.clientId + "/status";
      g_client.setServer(host.c_str(), s.port);
      bool ok = g_client.connect(s.clientId.c_str(), s.user.length() ? s.user.c_str() : nullptr,
                                 s.user.length() ? s.password.c_str() : nullptr, willTopic.c_str(), 0, true, "offline");
      g_state = g_client.state();
      connectedVersion = version;
      if (!ok) {
        String e = String(stateText(g_state));
        dlog::printf("mqtt: connect to %s:%u failed: %s, retry in %lu s\n", host.c_str(), s.port, e.c_str(),
                     (unsigned long)(retryMs / 1000));
        setError(e);
        nextTry = millis() + retryMs;
        retryMs = std::min(retryMs * 2, RETRY_MAX_MS);
        continue;
      }
      retryMs = RETRY_MIN_MS;
      setError("");
      g_connected = true;
      g_client.publish(willTopic.c_str(), "online", true);
      g_client.subscribe((s.clientId + "/cmd/poll").c_str());
      conn = s;
      for (auto &d : discovered) d = "";
      concDiscovered = false;
      discRetryAt = millis();
      dlog::printf("mqtt: connected to %s:%u as %s\n", host.c_str(), s.port, s.clientId.c_str());
    }
    g_client.loop();
    g_state = g_client.state();
    if (g_pollCmd) {
      g_pollCmd = false;
      dlog::println("mqtt: poll requested");
      app::requestPoll();
    }
    bool retryDue = s.discovery && (int32_t)(millis() - discRetryAt) >= 0;
    if (retryDue) discRetryAt = millis() + 30000;
    if (retryDue && !concDiscovered && g_client.connected()) concDiscovered = discoverConcentrator(s);
    size_t n = std::min(app::meterCount(), MAX_METERS);
    for (size_t i = 0; i < n && g_client.connected(); i++) {
      String name;
      uint32_t seq = app::lastSeq(i, &name);
      if (!seq) continue;
      bool fresh = seq != sentSeq[i];
      // a new reading or a renamed meter is checked now, a pending discovery on retry
      bool discDue = s.discovery && (fresh || name != discName[i] || (discovered[i].isEmpty() && retryDue));
      if (!fresh && !discDue) continue;
      std::vector<uint8_t> raw;
      time_t at = 0;
      if (!app::lastRaw(i, raw, at, seq, &name)) continue;  // frames and name from one snapshot
      if (discDue) {
        discName[i] = name;
        std::vector<mbus::ha::Entity> es;
        std::string err;
        if (mbus::ha::entities(raw.data(), raw.size(), es, err) && !es.empty()) {
          String sig = discoverySig(raw, name, es);
          if (sig != discovered[i]) discovered[i] = discoverMeter(s, raw, name, es) ? sig : String();
        }
      }
      if (fresh) {
        sentSeq[i] = seq;  // a failed publish is not repeated: the next read follows anyway
        publishMeter(s, raw, at);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

}  // namespace

void begin(const char *hostname) {
  g_host = hostname;
  g_mtx = xSemaphoreCreateMutex();
  load();
  xTaskCreate(task, "mqtt", 6144, nullptr, 1, nullptr);
}

void toJson(JsonObject o) {
  xSemaphoreTake(g_mtx, portMAX_DELAY);
  o["enabled"] = g_set.enabled;
  o["host"] = g_set.host;
  o["port"] = g_set.port;
  o["user"] = g_set.user;
  o["hasPassword"] = g_set.password.length() > 0;
  o["clientId"] = g_set.clientId;
  o["defaultClientId"] = g_host;
  o["baseTopic"] = g_set.baseTopic;
  o["retain"] = g_set.retain;
  o["discovery"] = g_set.discovery;
  o["discoveryPrefix"] = g_set.discoveryPrefix;
  o["error"] = g_lastError;
  xSemaphoreGive(g_mtx);
  o["connected"] = (bool)g_connected;
  o["state"] = stateText(g_state);
  o["published"] = (uint32_t)g_published;
  if (g_lastPublish > 1700000000) o["lastPublish"] = (uint32_t)g_lastPublish;
}

bool update(JsonObjectConst in, String &err) {
  xSemaphoreTake(g_mtx, portMAX_DELAY);
  Settings s = g_set;
  xSemaphoreGive(g_mtx);
  if (in["enabled"].is<bool>()) s.enabled = in["enabled"];
  if (in["host"].is<const char *>()) s.host = in["host"].as<const char *>();
  if (in["port"].is<int>()) {
    int p = in["port"];
    if (p < 1 || p > 65535) { err = "invalid port"; return false; }
    s.port = p;
  }
  if (in["user"].is<const char *>()) s.user = in["user"].as<const char *>();
  if (in["password"].is<const char *>() && strlen(in["password"]) > 0) s.password = in["password"].as<const char *>();
  if (in["clearPassword"] | false) s.password = "";
  if (in["clientId"].is<const char *>()) s.clientId = in["clientId"].as<const char *>();
  if (in["baseTopic"].is<const char *>()) s.baseTopic = in["baseTopic"].as<const char *>();
  if (in["retain"].is<bool>()) s.retain = in["retain"];
  if (in["discovery"].is<bool>()) s.discovery = in["discovery"];
  if (in["discoveryPrefix"].is<const char *>()) s.discoveryPrefix = in["discoveryPrefix"].as<const char *>();
  s.host.trim();
  s.clientId.trim();
  s.baseTopic.trim();
  s.discoveryPrefix.trim();
  while (s.discoveryPrefix.endsWith("/")) s.discoveryPrefix.remove(s.discoveryPrefix.length() - 1);
  while (s.discoveryPrefix.startsWith("/")) s.discoveryPrefix.remove(0, 1);
  if (s.discoveryPrefix.isEmpty()) s.discoveryPrefix = "homeassistant";
  if (s.discoveryPrefix.indexOf('#') >= 0 || s.discoveryPrefix.indexOf('+') >= 0) {
    err = "invalid discovery prefix";
    return false;
  }
  while (s.baseTopic.endsWith("/")) s.baseTopic.remove(s.baseTopic.length() - 1);
  if (s.enabled && s.host.isEmpty()) { err = "host required"; return false; }
  if (s.host.length() > 63 || s.host.indexOf(' ') >= 0) { err = "invalid host"; return false; }
  if (s.baseTopic.isEmpty() || s.baseTopic.indexOf('#') >= 0 || s.baseTopic.indexOf('+') >= 0) {
    err = "invalid base topic";
    return false;
  }
  if (s.clientId.indexOf('#') >= 0 || s.clientId.indexOf('+') >= 0 || s.clientId.indexOf('/') >= 0) {
    err = "invalid client id";
    return false;
  }
  store(s);
  xSemaphoreTake(g_mtx, portMAX_DELAY);
  g_set = s;
  g_setVersion++;
  xSemaphoreGive(g_mtx);
  dlog::printf("mqtt: settings saved (%s, %s:%u)\n", s.enabled ? "on" : "off", s.host.c_str(), s.port);
  return true;
}

}  // namespace mqtt
