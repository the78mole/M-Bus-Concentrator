#include "wifi_setup.h"

#include <ESPmDNS.h>
#include <ImprovWiFiLibrary.h>
#include <Preferences.h>
#include <WiFi.h>

namespace wifisetup {

static ImprovWiFi improv(&Serial);
static String g_host;
static bool mdnsStarted = false;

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
  Serial.printf("wifi: provisioned via Improv, SSID '%s'\n", ssid);
}
static void onImprovError(ImprovTypes::Error err) { Serial.printf("wifi: Improv error %d\n", (int)err); }

void begin(const char *hostname) {
  g_host = hostname;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(hostname);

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

  if (ssid.length()) {
    WiFi.setAutoReconnect(true);
    WiFi.begin(ssid.c_str(), pass.c_str());
  } else {
    Serial.println("wifi: no credentials, waiting for Improv provisioning on the serial port");
  }
}

void loop() {
  improv.handleSerial();
  if (WiFi.status() == WL_CONNECTED && !mdnsStarted) {
    Serial.printf("wifi: connected, IP %s, http://%s.local/\n", WiFi.localIP().toString().c_str(), g_host.c_str());
    if (MDNS.begin(g_host.c_str())) MDNS.addService("http", "tcp", 80);
    configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.nist.gov");
    mdnsStarted = true;
  }
}

bool connected() { return WiFi.status() == WL_CONNECTED; }
String ssid() { return WiFi.SSID(); }

}  // namespace wifisetup
