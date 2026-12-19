#include "wifi_setup.h"
#include "dlog.h"

#include <ESPmDNS.h>
#include <ImprovWiFiLibrary.h>
#include <Preferences.h>
#include <WiFi.h>
#include <ping/ping_sock.h>

#include <algorithm>
#include <vector>

namespace wifisetup {

static ImprovWiFi improv(&Serial);
static String g_host;
static String g_ssid, g_pass;
static bool mdnsStarted = false;
static uint32_t lastAttempt = 0;
static const uint32_t RETRY_MS = 20000;
static const wifi_power_t TX_POWER = WIFI_POWER_8_5dBm;

struct ApInfo {
  String bssid;
  int32_t channel;
  int32_t rssi;
};
static std::vector<ApInfo> g_aps;
static bool apScanRunning = false, apScanPending = false;
static uint32_t apScanAt = 0;  // millis of the last finished scan, 0 = none
static uint32_t reconnectAt = 0;  // millis of a pending reconnect request, 0 = none

// Copies the scan results for our SSID into g_aps (strongest first) and frees the scan list.
static void takeScanResults(int16_t n) {
  g_aps.clear();
  String own = g_ssid.length() ? g_ssid : WiFi.SSID();
  for (int16_t i = 0; i < n; i++)
    if (WiFi.SSID(i) == own) g_aps.push_back({WiFi.BSSIDstr(i), WiFi.channel(i), WiFi.RSSI(i)});
  WiFi.scanDelete();
  std::sort(g_aps.begin(), g_aps.end(), [](const ApInfo &a, const ApInfo &b) { return a.rssi > b.rssi; });
  apScanAt = millis() | 1;
  dlog::printf("wifi: AP scan found %u AP(s) for the SSID\n", (unsigned)g_aps.size());
}

static bool parseBssid(const String &s, uint8_t out[6]) {
  unsigned v[6];
  if (sscanf(s.c_str(), "%x:%x:%x:%x:%x:%x", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return false;
  for (int i = 0; i < 6; i++) out[i] = (uint8_t)v[i];
  return true;
}

// The IDF's "sort by signal" did not reliably pick the nearest AP (seen on the user's
// two-AP network), so scan ourselves and connect to the strongest BSSID explicitly.
// Blocks for the scan (~2-3 s); only called while not connected / on request.
static void connectStrongest() {
  WiFi.disconnect();
  int16_t n = WiFi.scanNetworks(false, false);
  takeScanResults(n < 0 ? 0 : n);
  uint8_t bssid[6];
  if (!g_aps.empty() && parseBssid(g_aps[0].bssid, bssid)) {
    dlog::printf("wifi: connecting to %s ch %d (%d dBm)\n", g_aps[0].bssid.c_str(), (int)g_aps[0].channel,
                  (int)g_aps[0].rssi);
    WiFi.begin(g_ssid.c_str(), g_pass.c_str(), g_aps[0].channel, bssid);
  } else {
    WiFi.begin(g_ssid.c_str(), g_pass.c_str());
  }
  lastAttempt = millis();
}

static void storeCredentials(const char *ssid, const char *pass) {
  Preferences p;
  p.begin("wifi", false);
  p.putString("ssid", ssid);
  p.putString("pass", pass);
  p.end();
}

static bool connectBlocking(const char *ssid, const char *pass) {
  WiFi.disconnect();
  WiFi.begin(ssid, pass);
  for (int i = 0; i < 150 && WiFi.status() != WL_CONNECTED; i++) delay(100);
  return WiFi.status() == WL_CONNECTED;
}

// Improv callbacks
static bool onImprovConnect(const char *ssid, const char *pass) { return connectBlocking(ssid, pass); }
static void onImprovConnected(const char *ssid, const char *pass) {
  storeCredentials(ssid, pass);
  g_ssid = ssid;
  g_pass = pass;
  dlog::printf("wifi: provisioned via Improv, SSID '%s'\n", ssid);
}
static void onImprovError(ImprovTypes::Error err) { dlog::printf("wifi: Improv error %d\n", (int)err); }

void begin(const char *hostname) {
  g_host = hostname;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(hostname);
  // Modem sleep makes the station miss frames on some APs (web server reachable by ping,
  // but HTTP answers stall). We run from USB/mains, so keep the radio awake.
  WiFi.setSleep(false);
  // Full 20 dBm overdrives the link on this board: at 3 m from a UniFi U6-Pro the AP rated
  // the "AP/client signal balance" poor, fell back to 1 Mbps towards the ESP, and replies
  // from the ESP stalled (headers arrived, bodies not). Reduced power is plenty indoors.
  WiFi.setTxPower(TX_POWER);
  // Default is a fast scan that joins the first AP with a matching SSID (lowest channel).
  // Used for auto-reconnects; our own connects pick the BSSID explicitly (connectStrongest).
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);

  String ssid, pass;
#if defined(ENV_WIFI_SSID) && !defined(RELEASE_BUILD)
  ssid = ENV_WIFI_SSID;
#ifdef ENV_WIFI_PASSWORD
  pass = ENV_WIFI_PASSWORD;
#endif
  dlog::printf("wifi: using credentials from .env (SSID '%s')\n", ssid.c_str());
  {
    // Also store them, so a release build installed later via OTA (which ignores .env)
    // still finds the WiFi.
    Preferences p;
    p.begin("wifi", true);
    bool same = p.getString("ssid", "") == ssid && p.getString("pass", "") == pass;
    p.end();
    if (!same) storeCredentials(ssid.c_str(), pass.c_str());
  }
#endif
  if (ssid.isEmpty()) {
    Preferences p;
    p.begin("wifi", true);
    ssid = p.getString("ssid", "");
    pass = p.getString("pass", "");
    p.end();
    if (ssid.length()) dlog::printf("wifi: using stored credentials (SSID '%s')\n", ssid.c_str());
  }

  improv.setDeviceInfo(ImprovTypes::ChipFamily::CF_ESP32_S2, "mbus-concentrator", FW_VERSION,
                       "M-Bus Concentrator", "http://{LOCAL_IPV4}/");
  improv.onImprovConnected(onImprovConnected);
  improv.onImprovError(onImprovError);
  improv.setCustomConnectWiFi(onImprovConnect);

  // Log association changes (reason codes: esp_wifi_types.h, e.g. 8 = left, 200 = beacon timeout).
  WiFi.onEvent([](arduino_event_id_t event, arduino_event_info_t info) {
    if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED)
      dlog::printf("wifi: disconnected, reason %u\n", (unsigned)info.wifi_sta_disconnected.reason);
    else if (event == ARDUINO_EVENT_WIFI_STA_CONNECTED)
      dlog::printf("wifi: associated, channel %u, tx power %.1f dBm\n", (unsigned)info.wifi_sta_connected.channel,
                    WiFi.getTxPower() / 4.0);
    else if (event == ARDUINO_EVENT_WIFI_STA_START)
      WiFi.setTxPower(TX_POWER);
    else if (event == ARDUINO_EVENT_WIFI_STA_LOST_IP)
      dlog::println("wifi: lost IP");
  });
  g_ssid = ssid;
  g_pass = pass;
  if (ssid.length()) {
    WiFi.setAutoReconnect(true);
    connectStrongest();
  } else {
    dlog::println("wifi: no credentials, waiting for Improv provisioning on the serial port");
  }
}

// --- link watchdog ---------------------------------------------------------------
// Seen with a UniFi U6-Pro at 3 m: the ESP stays associated (AP shows it connected), but
// stops receiving (no ARP, no ping, AP falls back to 1 Mbps), and never notices. Every
// 30 s the gateway is pinged; after 3 failed rounds in a row the link is rebuilt. Only
// armed once the gateway has answered, so a gateway that ignores ping changes nothing.
static const uint32_t PING_EVERY_MS = 30000;
static const uint8_t PING_MAX_FAILS = 3;
static esp_ping_handle_t pingSession = nullptr;
static volatile int32_t pingReplies = -1;  // result of the finished session, -1 = running/none
static uint32_t lastPing = 0;
static uint8_t pingFails = 0;
static bool gatewayAnswers = false;

static void onPingEnd(esp_ping_handle_t h, void *) {
  uint32_t replies = 0;
  esp_ping_get_profile(h, ESP_PING_PROF_REPLY, &replies, sizeof(replies));
  pingReplies = replies;
}

static void watchLink() {
  if (pingSession && pingReplies >= 0) {
    esp_ping_delete_session(pingSession);
    pingSession = nullptr;
    if (pingReplies > 0) {
      gatewayAnswers = true;
      pingFails = 0;
    } else if (gatewayAnswers && ++pingFails >= PING_MAX_FAILS) {
      dlog::println("wifi: gateway unreachable for 90 s while associated, rebuilding the link");
      pingFails = 0;
      gatewayAnswers = false;
      WiFi.disconnect();
      connectStrongest();
    } else if (gatewayAnswers) {
      dlog::printf("wifi: gateway did not answer (%u/%u)\n", pingFails, PING_MAX_FAILS);
    }
    pingReplies = -1;
  }
  if (pingSession || WiFi.status() != WL_CONNECTED || millis() - lastPing < PING_EVERY_MS) return;
  lastPing = millis();
  IPAddress gw = WiFi.gatewayIP();
  esp_ping_config_t cfg = ESP_PING_DEFAULT_CONFIG();
  IP_ADDR4(&cfg.target_addr, gw[0], gw[1], gw[2], gw[3]);
  cfg.count = 3;
  cfg.interval_ms = 300;
  cfg.timeout_ms = 1000;
  esp_ping_callbacks_t cbs = {};
  cbs.on_ping_end = onPingEnd;
  if (esp_ping_new_session(&cfg, &cbs, &pingSession) != ESP_OK) {
    pingSession = nullptr;
    return;
  }
  esp_ping_start(pingSession);
}

void loop() {
  improv.handleSerial();
  watchLink();
  if (reconnectAt && millis() - reconnectAt > 500 && !apScanRunning) {
    reconnectAt = 0;
    dlog::println("wifi: reconnecting to the strongest AP");
    connectStrongest();
  }
  // The first association after a cold boot sometimes fails silently; auto-reconnect
  // only covers a lost connection, so retry explicitly until we are online.
  if (WiFi.status() != WL_CONNECTED && g_ssid.length() && millis() - lastAttempt > RETRY_MS) {
    dlog::printf("wifi: not connected (status %d), retrying\n", (int)WiFi.status());
    connectStrongest();
  }
  if (WiFi.status() == WL_CONNECTED && !mdnsStarted) {
    dlog::printf("wifi: connected, IP %s, http://%s.local/, AP %s ch %d, %d dBm\n", WiFi.localIP().toString().c_str(),
                  g_host.c_str(), WiFi.BSSIDstr().c_str(), (int)WiFi.channel(), (int)WiFi.RSSI());
    if (MDNS.begin(g_host.c_str())) MDNS.addService("http", "tcp", 80);
    mdnsStarted = true;
    if (!apScanAt) apScanPending = true;  // fill the AP list if the connect did not scan
  }
  if (apScanPending && WiFi.status() == WL_CONNECTED && !apScanRunning) {
    apScanPending = false;
    startApScan();
  }
  if (apScanRunning) {
    int16_t n = WiFi.scanComplete();
    if (n != WIFI_SCAN_RUNNING) {
      apScanRunning = false;
      takeScanResults(n);
    }
  }
}

bool startApScan() {
  if (apScanRunning) return true;
  if (WiFi.scanNetworks(true, false) != WIFI_SCAN_RUNNING) return false;
  apScanRunning = true;
  return true;
}

void apsJson(JsonObject out) {
  out["scanning"] = apScanRunning;
  if (apScanAt) out["age"] = (millis() - apScanAt) / 1000;
  String cur = WiFi.status() == WL_CONNECTED ? WiFi.BSSIDstr() : String();
  JsonArray a = out["aps"].to<JsonArray>();
  for (const auto &ap : g_aps) {
    JsonObject o = a.add<JsonObject>();
    o["bssid"] = ap.bssid;
    o["channel"] = ap.channel;
    o["rssi"] = ap.rssi;
    o["connected"] = ap.bssid == cur;
  }
}

void reconnect() {
  if (g_ssid.isEmpty()) return;
  reconnectAt = millis() | 1;  // done in loop(), after the HTTP response has gone out
}

bool connected() { return WiFi.status() == WL_CONNECTED; }

void restart() {
  WiFi.disconnect(false, false);  // sends the deauth, keeps the radio on until the reset
  delay(200);
  ESP.restart();
  for (;;) {}
}
String ssid() { return WiFi.SSID(); }

}  // namespace wifisetup
