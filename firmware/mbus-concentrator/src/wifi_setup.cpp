#include "wifi_setup.h"

#include <ESPmDNS.h>
#include <ImprovWiFiLibrary.h>
#include <Preferences.h>
#include <WiFi.h>

namespace wifisetup {

static ImprovWiFi improv(&Serial);
static String g_host;
static String g_ssid, g_pass;
static bool mdnsStarted = false;
static uint32_t lastAttempt = 0;
static const uint32_t RETRY_MS = 20000;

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
  Serial.printf("wifi: provisioned via Improv, SSID '%s'\n", ssid);
}
static void onImprovError(ImprovTypes::Error err) { Serial.printf("wifi: Improv error %d\n", (int)err); }

void begin(const char *hostname) {
  g_host = hostname;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(hostname);
  // Default is a fast scan that joins the first AP with a matching SSID (lowest channel),
  // not the strongest one. With several APs on the same SSID that can be a distant one.
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);

  String ssid, pass;
#if defined(ENV_WIFI_SSID) && !defined(RELEASE_BUILD)
  ssid = ENV_WIFI_SSID;
#ifdef ENV_WIFI_PASSWORD
  pass = ENV_WIFI_PASSWORD;
#endif
  Serial.printf("wifi: using credentials from .env (SSID '%s')\n", ssid.c_str());
#endif
  if (ssid.isEmpty()) {
    Preferences p;
    p.begin("wifi", true);
    ssid = p.getString("ssid", "");
    pass = p.getString("pass", "");
    p.end();
    if (ssid.length()) Serial.printf("wifi: using stored credentials (SSID '%s')\n", ssid.c_str());
  }

  improv.setDeviceInfo(ImprovTypes::ChipFamily::CF_ESP32_S2, "mbus-concentrator", FW_VERSION,
                       "M-Bus Concentrator", "http://{LOCAL_IPV4}/");
  improv.onImprovConnected(onImprovConnected);
  improv.onImprovError(onImprovError);
  improv.setCustomConnectWiFi(onImprovConnect);

  g_ssid = ssid;
  g_pass = pass;
  if (ssid.length()) {
    WiFi.setAutoReconnect(true);
    WiFi.begin(ssid.c_str(), pass.c_str());
    lastAttempt = millis();
  } else {
    Serial.println("wifi: no credentials, waiting for Improv provisioning on the serial port");
  }
}

void loop() {
  improv.handleSerial();
  // The first association after a cold boot sometimes fails silently; auto-reconnect
  // only covers a lost connection, so retry explicitly until we are online.
  if (WiFi.status() != WL_CONNECTED && g_ssid.length() && millis() - lastAttempt > RETRY_MS) {
    Serial.printf("wifi: not connected (status %d), retrying\n", (int)WiFi.status());
    WiFi.disconnect();
    WiFi.begin(g_ssid.c_str(), g_pass.c_str());
    lastAttempt = millis();
  }
  if (WiFi.status() == WL_CONNECTED && !mdnsStarted) {
    Serial.printf("wifi: connected, IP %s, http://%s.local/, AP %s ch %d, %d dBm\n", WiFi.localIP().toString().c_str(),
                  g_host.c_str(), WiFi.BSSIDstr().c_str(), (int)WiFi.channel(), (int)WiFi.RSSI());
    if (MDNS.begin(g_host.c_str())) MDNS.addService("http", "tcp", 80);
    mdnsStarted = true;
  }
}

bool connected() { return WiFi.status() == WL_CONNECTED; }
String ssid() { return WiFi.SSID(); }

}  // namespace wifisetup
