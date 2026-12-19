#include "ntp_client.h"

#include <WiFi.h>
#include <WiFiUdp.h>
#include <sys/time.h>

#include <mutex>

#include "dlog.h"
#include "sntp_proto.h"

namespace ntpclient {

static const char *TZ_INFO = "CET-1CEST,M3.5.0,M10.5.0/3";
static const uint32_t TIMEOUT_MS = 1500;
static const int TRIES = 2;
static const uint32_t SYNC_INTERVAL_S = 3600;
static const uint32_t RETRY_MIN_S = 30, RETRY_MAX_S = 900;

struct State {
  bool useGateway = true;
  String configured = "pool.ntp.org";
  String server;          // server of the last successful sync
  String source;          // "gateway" or "server"
  String lastError;
  uint8_t stratum = 0;
  int64_t offsetMs = 0;
  int32_t delayMs = 0;
  bool stepped = false;   // clock was set from scratch (offset > 1 h, e.g. first sync after boot)
  uint32_t lastSync = 0;  // epoch of last successful sync
  uint32_t lastAttemptMs = 0;
  bool synced = false;
};
static State st;
static std::mutex mtx;
static TaskHandle_t task = nullptr;

static int64_t nowUs() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  return (int64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

// One request/response exchange. Returns true and fills offset/delay/stratum.
static bool query(WiFiUDP &udp, IPAddress ip, int64_t &offset, int64_t &delay, uint8_t &stratum, String &err) {
  for (int attempt = 0; attempt < TRIES; attempt++) {
    while (udp.parsePacket() > 0) udp.flush();  // drop stale replies
    uint8_t buf[sntp::PACKET_SIZE];
    int64_t t1 = nowUs();
    // Random low bits make the originate timestamp unguessable for spoofed replies.
    uint64_t tx = sntp::unixUsToNtp(t1) ^ (esp_random() & 0xFFF);
    sntp::buildRequest(buf, tx);
    if (!udp.beginPacket(ip, sntp::PORT) || udp.write(buf, sizeof buf) != sizeof buf || !udp.endPacket()) {
      err = "send failed";
      continue;
    }
    uint32_t start = millis();
    while (millis() - start < TIMEOUT_MS) {
      int len = udp.parsePacket();
      if (len <= 0) { vTaskDelay(pdMS_TO_TICKS(10)); continue; }
      int64_t t4 = nowUs();
      if (udp.remoteIP() != ip || udp.remotePort() != sntp::PORT) { udp.flush(); continue; }
      uint8_t rx[sntp::PACKET_SIZE];
      int n = udp.read(rx, sizeof rx);
      udp.flush();
      sntp::Reply r;
      sntp::Error e = sntp::parseReply(rx, n < 0 ? 0 : n, tx, r);
      if (e == sntp::Error::OriginMismatch) continue;  // late answer to an earlier try
      if (e != sntp::Error::None) {
        err = sntp::errorText(e);
        if (e == sntp::Error::KissOfDeath) return false;  // server asks us to go away
        break;
      }
      int64_t t2 = sntp::ntpToUnixUs(r.receive), t3 = sntp::ntpToUnixUs(r.transmit);
      offset = sntp::offsetUs(t1, t2, t3, t4);
      delay = sntp::delayUs(t1, t2, t3, t4);
      stratum = r.stratum;
      return true;
    }
    if (millis() - start >= TIMEOUT_MS) err = "timeout";
  }
  return false;
}

static bool syncWith(const String &host, const char *source) {
  IPAddress ip;
  String err;
  if (!ip.fromString(host) && !WiFi.hostByName(host.c_str(), ip)) {
    err = "DNS lookup failed";
  } else if (ip == IPAddress((uint32_t)0)) {
    err = "no address";
  } else {
    WiFiUDP udp;
    if (!udp.begin(0)) {
      err = "no UDP socket";
    } else {
      int64_t offset = 0, delay = 0;
      uint8_t stratum = 0;
      bool ok = query(udp, ip, offset, delay, stratum, err);
      udp.stop();
      if (ok) {
        int64_t t = nowUs() + offset;
        struct timeval tv = {(time_t)(t / 1000000), (suseconds_t)(t % 1000000)};
        settimeofday(&tv, nullptr);
        dlog::printf("ntp: synced with %s (%s, %s), stratum %u, offset %lld ms, delay %lld ms\n", host.c_str(),
                      ip.toString().c_str(), source, stratum, offset / 1000, delay / 1000);
        std::lock_guard<std::mutex> l(mtx);
        st.server = host == ip.toString() ? host : host + " (" + ip.toString() + ")";
        st.source = source;
        st.stratum = stratum;
        st.offsetMs = offset / 1000;
        st.stepped = offset > 3600000000LL || offset < -3600000000LL;
        st.delayMs = (int32_t)(delay / 1000);
        st.lastSync = (uint32_t)tv.tv_sec;
        st.synced = true;
        return true;
      }
    }
  }
  dlog::printf("ntp: %s (%s) failed: %s\n", host.c_str(), source, err.c_str());
  std::lock_guard<std::mutex> l(mtx);
  st.lastError = host + ": " + err;
  return false;
}

static bool syncOnce() {
  String configured;
  bool useGateway;
  {
    std::lock_guard<std::mutex> l(mtx);
    configured = st.configured;
    useGateway = st.useGateway;
    st.lastAttemptMs = millis();
    st.lastError = "";  // a gateway error stays visible if the server answers
  }
  if (useGateway) {
    IPAddress gw = WiFi.gatewayIP();
    if (gw != IPAddress((uint32_t)0) && syncWith(gw.toString(), "gateway")) return true;
  }
  return configured.length() && syncWith(configured, "server");
}

static void taskFn(void *) {
  uint32_t retry = RETRY_MIN_S;
  for (;;) {
    while (WiFi.status() != WL_CONNECTED) vTaskDelay(pdMS_TO_TICKS(1000));
    uint32_t waitS;
    if (syncOnce()) {
      retry = RETRY_MIN_S;
      waitS = SYNC_INTERVAL_S;
    } else {
      waitS = retry;
      retry = retry * 2 > RETRY_MAX_S ? RETRY_MAX_S : retry * 2;
    }
    // Sleep, but wake early on requestSync().
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(waitS * 1000UL));
  }
}

void begin() {
  setenv("TZ", TZ_INFO, 1);
  tzset();
  if (!task) xTaskCreate(taskFn, "ntp", 4096, nullptr, 1, &task);
}

void configure(bool useGateway, const String &server) {
  String s = server;
  s.trim();
  if (!useGateway && s.isEmpty()) s = "pool.ntp.org";
  bool changed;
  {
    std::lock_guard<std::mutex> l(mtx);
    // Before the first attempt the task syncs anyway; only wake it for later changes.
    changed = (s != st.configured || useGateway != st.useGateway) && st.lastAttemptMs;
    st.configured = s;
    st.useGateway = useGateway;
  }
  if (changed && task) requestSync();
}

void requestSync() {
  if (task) xTaskNotifyGive(task);
}

void toJson(JsonObject o) {
  std::lock_guard<std::mutex> l(mtx);
  o["useGateway"] = st.useGateway;
  o["configured"] = st.configured;
  o["synced"] = st.synced;
  if (st.synced) {
    o["server"] = st.server;
    o["source"] = st.source;
    o["stratum"] = st.stratum;
    if (st.stepped) o["stepped"] = true;
    else o["offsetMs"] = st.offsetMs;
    o["delayMs"] = st.delayMs;
    o["lastSync"] = st.lastSync;
  }
  if (st.lastError.length()) o["error"] = st.lastError;
}

}  // namespace ntpclient
