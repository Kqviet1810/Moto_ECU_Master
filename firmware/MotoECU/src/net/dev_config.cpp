#include "dev_config.h"
#include <Preferences.h>
#include <bootloader_random.h>
#include <esp_mac.h>
#include <esp_random.h>

namespace moto {

static const char* const kNs = "motonet";
static const char* const kKeyChars = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";   // bỏ I, O, 0, 1 cho dễ đọc
static const char* const kPassChars = "abcdefghijkmnpqrstuvwxyz23456789";

static DevConfig g_cfg;
static bool g_loaded = false;

void devRandomText(char* out, size_t n, const char* alphabet) {
  size_t a = strlen(alphabet);
  for (size_t i = 0; i + 1 < n; i++) out[i] = alphabet[esp_random() % a];
  out[n - 1] = 0;
}

static void freshSecrets(DevConfig& c) {
  bootloader_random_enable();   // chưa bật sóng: cần nguồn nhiễu phần cứng để số thật sự ngẫu nhiên
  devRandomText(c.key, 9, kKeyChars);
  devRandomText(c.apPass, 11, kPassChars);
  devRandomText(c.devToken, 33, "0123456789abcdef");
  bootloader_random_disable();
}

static void readStr(Preferences& p, const char* k, char* out, size_t n) {
  out[0] = 0;
  if (p.isKey(k)) p.getString(k, out, n);
}

DevConfig& devConfig() {
  if (g_loaded) return g_cfg;
  g_loaded = true;
  memset(&g_cfg, 0, sizeof g_cfg);
  Preferences p;
  p.begin(kNs, true);
  g_cfg.ble = p.getBool("ble", true);
  g_cfg.wifi = p.getUChar("wifi", link::NW_OFF);
  g_cfg.usb = p.getUChar("usb", link::NU_SERIAL);
  g_cfg.devlink = p.getBool("devlink", false);
  readStr(p, "key", g_cfg.key, sizeof g_cfg.key);
  readStr(p, "appass", g_cfg.apPass, sizeof g_cfg.apPass);
  readStr(p, "ssid", g_cfg.ssid, sizeof g_cfg.ssid);
  readStr(p, "pass", g_cfg.pass, sizeof g_cfg.pass);
  readStr(p, "devtok", g_cfg.devToken, sizeof g_cfg.devToken);
  p.end();
  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  snprintf(g_cfg.name, sizeof g_cfg.name, "MotoECU-%02X%02X", mac[4], mac[5]);
  if (strlen(g_cfg.key) != 8 || strlen(g_cfg.apPass) < 8 || strlen(g_cfg.devToken) != 32) {
    freshSecrets(g_cfg);
    devConfigSave();
  }
  return g_cfg;
}

void devConfigSave() {
  Preferences p;
  p.begin(kNs, false);
  p.putBool("ble", g_cfg.ble);
  p.putUChar("wifi", g_cfg.wifi);
  p.putUChar("usb", g_cfg.usb);
  p.putBool("devlink", g_cfg.devlink);
  p.putString("key", g_cfg.key);
  p.putString("appass", g_cfg.apPass);
  p.putString("ssid", g_cfg.ssid);
  p.putString("pass", g_cfg.pass);
  p.putString("devtok", g_cfg.devToken);
  p.end();
}

void devConfigNewKey() {
  devConfig();
  freshSecrets(g_cfg);
  devConfigSave();
}

}  // namespace moto
