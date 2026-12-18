#include "wifi_net.h"
#include "console.h"
#include "../config/build_flags.h"

#if FEATURE_WIFI
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <mdns.h>
#include <WiFi.h>

namespace moto {

static const uint32_t kStaWaitMs = 20000;   // không vào được WiFi nhà sau chừng này → bật AP dự phòng
static DNSServer g_dns;
static bool g_on = false, g_ap = false, g_dnsOn = false, g_announced = false, g_wantSta = false, g_bleActive = false;
static uint32_t g_t0 = 0;
static DevConfig g_c;
static bool g_devAdv = false;

static void startAp() {
  WiFi.softAP(g_c.name, g_c.apPass);
  delay(100);
  g_ap = true;
  g_dnsOn = g_dns.start(53, "*", WiFi.softAPIP());   // mọi tên miền → thiết bị: máy vừa vào WiFi tự bật trang
  console().printf("[WIFI] phat \"%s\", dia chi http://%s/\n", g_c.name, WiFi.softAPIP().toString().c_str());
}

static void stopAll() {
  if (g_dnsOn) { g_dns.stop(); g_dnsOn = false; }
  MDNS.end();
  g_devAdv = false;
  WiFi.softAPdisconnect(true);
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
  g_ap = g_on = g_announced = g_wantSta = false;
}

static void advert(bool devlink) {
  if (devlink && !g_devAdv) { MDNS.addService("motodev", "tcp", 3333); g_devAdv = true; }
  else if (!devlink && g_devAdv) { mdns_service_remove("_motodev", "_tcp"); g_devAdv = false; }
}

void wifiSetDevlinkAdvert(bool on) { if (g_on) advert(on); }

void wifiSetBleActive(bool on) {
  g_bleActive = on;
  if (g_on) WiFi.setSleep(on);
}

void wifiStart(const DevConfig& c, bool bleActive) { wifiApply(c, bleActive); }

void wifiApply(const DevConfig& c, bool bleActive) {
  if (g_on) stopAll();
  g_c = c;
  if (c.wifi == link::NW_OFF) {
    console().println("[WIFI] tat");
    return;
  }
  g_on = true;
  g_bleActive = bleActive;
  g_wantSta = c.wifi == link::NW_STA && c.ssid[0];
  WiFi.persistent(false);
  String host = c.name;
  host.toLowerCase();
  WiFi.setHostname(host.c_str());
  WiFi.mode(g_wantSta ? WIFI_STA : WIFI_AP);
  // Chung sóng với Bluetooth thì BẮT BUỘC để WiFi ngủ giữa các nhịp; không có BLE thì tắt ngủ cho độ trễ thấp.
  WiFi.setSleep(bleActive);
  if (g_wantSta) {
    WiFi.setAutoReconnect(true);
    WiFi.begin(c.ssid, c.pass);
    g_t0 = millis();
  } else {
    startAp();
  }
  if (MDNS.begin(host.c_str())) {
    MDNS.addService("http", "tcp", 80);
    advert(c.devlink);
  }
}

void wifiPoll() {
  if (!g_on) return;
  if (g_dnsOn) g_dns.processNextRequest();
  if (!g_wantSta) return;
  if (WiFi.status() == WL_CONNECTED) {
    if (!g_announced) {
      g_announced = true;
      console().printf("[WIFI] da vao \"%s\", dia chi http://%s/ (hoac http://%s.local/)\n", g_c.ssid,
                       WiFi.localIP().toString().c_str(), WiFi.getHostname());
    }
  } else if (!g_ap && millis() - g_t0 > kStaWaitMs) {
    console().println("[WIFI] khong vao duoc WiFi da luu, bat AP du phong");
    WiFi.mode(WIFI_AP_STA);
    WiFi.setSleep(g_bleActive);
    startAp();
  }
}

bool wifiRunning() { return g_on; }
bool wifiApActive() { return g_ap; }
IPAddress wifiApIp() { return g_ap ? WiFi.softAPIP() : IPAddress(); }

void wifiIpText(char* out, size_t n) {
  out[0] = 0;
  if (!g_on) return;
  if (g_wantSta && WiFi.status() == WL_CONNECTED) snprintf(out, n, "%s", WiFi.localIP().toString().c_str());
  else if (g_ap) snprintf(out, n, "%s", WiFi.softAPIP().toString().c_str());
}

int wifiRssi() { return (g_on && g_wantSta && WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : 0; }

uint8_t wifiState() {
  if (!g_on) return 0;
  if (g_wantSta) return WiFi.status() == WL_CONNECTED ? 3 : (g_ap ? 4 : 2);
  return 1;
}

}  // namespace moto

#else
namespace moto {
void wifiStart(const DevConfig&, bool) {}
void wifiApply(const DevConfig&, bool) {}
void wifiSetDevlinkAdvert(bool) {}
void wifiPoll() {}
bool wifiRunning() { return false; }
bool wifiApActive() { return false; }
IPAddress wifiApIp() { return IPAddress(); }
void wifiIpText(char* out, size_t n) { if (n) out[0] = 0; }
int wifiRssi() { return 0; }
uint8_t wifiState() { return 0; }
}  // namespace moto
#endif
