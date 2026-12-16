// usb_ncm.cpp - Arduino core 2.0.17 không biên dịch sẵn lớp NCM của TinyUSB, nên lớp đó nằm ở tinyusb_ncm.c
// (mã MIT của TinyUSB 0.16.0) và được gắn vào ngăn xếp qua usbd_app_driver_get_cb().
// CHƯA THỬ trên phần cứng/điện thoại.
#include "usb_ncm.h"
#include "console.h"
#include "../config/build_flags.h"
#include "sdkconfig.h"

#if FEATURE_USB_NET && CONFIG_TINYUSB_ENABLED
#define CFG_TUD_NCM 1
#include <Arduino.h>
#include <WiFi.h>
#include <esp32-hal-tinyusb.h>
#include <esp_netif.h>
#include <tusb.h>
#include <class/net/net_device.h>
#include <device/usbd_pvt.h>

bool tcpipInit();   // của thư viện WiFi: khởi tạo lwIP + vòng sự kiện đúng một lần, dùng chung với WiFi

// Địa chỉ MAC phía MÁY CHỦ (báo trong mô tả USB); netif trong chip dùng địa chỉ khác một bit.
extern "C" {
uint8_t tud_network_mac_address[6] = {0x02, 0x4D, 0x45, 0, 0, 1};
}

namespace moto {

static esp_netif_t* g_netif = nullptr;
static bool g_registered = false;
static char g_macText[13];
static uint8_t g_txBuf[CFG_TUD_NET_MTU];
static uint16_t g_txLen = 0;
static SemaphoreHandle_t g_txFree = nullptr;

static uint16_t ncmDescriptor(uint8_t* dst, uint8_t* itf) {
  uint8_t strItf = tinyusb_add_string_descriptor("MotoECU Network");
  uint8_t strMac = tinyusb_add_string_descriptor(g_macText);
  uint8_t epNotif = tinyusb_get_free_in_endpoint();
  uint8_t epData = tinyusb_get_free_duplex_endpoint();
  if (!epNotif || !epData) return 0;
  uint8_t d[TUD_CDC_NCM_DESC_LEN] = {TUD_CDC_NCM_DESCRIPTOR(*itf, strItf, strMac, (uint8_t)(0x80 | epNotif), 64, epData,
                                                           (uint8_t)(0x80 | epData), 64, CFG_TUD_NET_MTU)};
  *itf += 2;
  memcpy(dst, d, TUD_CDC_NCM_DESC_LEN);
  return TUD_CDC_NCM_DESC_LEN;
}

void usbNcmRegister(const uint8_t mac[6]) {
  memcpy(tud_network_mac_address + 3, mac + 3, 3);
  snprintf(g_macText, sizeof g_macText, "%02X%02X%02X%02X%02X%02X", tud_network_mac_address[0], tud_network_mac_address[1],
           tud_network_mac_address[2], tud_network_mac_address[3], tud_network_mac_address[4], tud_network_mac_address[5]);
  g_txFree = xSemaphoreCreateBinary();
  xSemaphoreGive(g_txFree);
  g_registered = tinyusb_enable_interface(USB_INTERFACE_CUSTOM, TUD_CDC_NCM_DESC_LEN, ncmDescriptor) == ESP_OK;
}

// Chạy trong luồng TinyUSB (NCM không an toàn đa luồng).
static void txInUsbTask(void*) {
  if (tud_ready() && tud_network_can_xmit(g_txLen)) tud_network_xmit(g_txBuf, g_txLen);
  xSemaphoreGive(g_txFree);
}

static esp_err_t netifTransmit(void*, void* buffer, size_t len) {
  if (!tud_ready() || len > sizeof g_txBuf) return ESP_FAIL;
  if (xSemaphoreTake(g_txFree, pdMS_TO_TICKS(20)) != pdTRUE) return ESP_ERR_TIMEOUT;
  memcpy(g_txBuf, buffer, len);
  g_txLen = (uint16_t)len;
  usbd_defer_func(txInUsbTask, nullptr, false);
  return ESP_OK;
}

static void netifFreeRx(void*, void* buffer) { free(buffer); }

void usbNcmStartNetif() {
  if (!g_registered) return;
  if (!tcpipInit()) return;            // lwIP/netif phải chạy kể cả khi không dùng WiFi

  static esp_netif_ip_info_t ip;
  IP4_ADDR(&ip.ip, 192, 168, 7, 1);
  IP4_ADDR(&ip.gw, 192, 168, 7, 1);
  IP4_ADDR(&ip.netmask, 255, 255, 255, 0);

  static esp_netif_inherent_config_t base = {};
  base.flags = (esp_netif_flags_t)(ESP_NETIF_DHCP_SERVER | ESP_NETIF_FLAG_AUTOUP);
  base.ip_info = &ip;
  base.if_key = "usbncm";
  base.if_desc = "usb ncm";
  base.route_prio = 10;                // thấp: không tranh đường ra mạng với WiFi

  static esp_netif_driver_ifconfig_t drv = {};
  drv.handle = (void*)1;
  drv.transmit = netifTransmit;
  drv.driver_free_rx_buffer = netifFreeRx;

  esp_netif_config_t cfg = {};
  cfg.base = &base;
  cfg.driver = &drv;
  cfg.stack = ESP_NETIF_NETSTACK_DEFAULT_ETH;
  g_netif = esp_netif_new(&cfg);
  if (!g_netif) return;

  uint8_t mine[6];
  memcpy(mine, tud_network_mac_address, 6);
  mine[5] ^= 0x01;
  esp_netif_set_mac(g_netif, mine);
  // Không quảng bá "cổng ra Internet": điện thoại vẫn dùng 4G/WiFi cho mọi thứ khác.
  uint8_t offerRouter = 0;
  esp_netif_dhcps_option(g_netif, ESP_NETIF_OP_SET, ESP_NETIF_ROUTER_SOLICITATION_ADDRESS, &offerRouter, sizeof offerRouter);
  esp_netif_action_start(g_netif, 0, 0, 0);
  esp_netif_action_connected(g_netif, 0, 0, 0);
  console().println("[USB] che do mang: mo http://192.168.7.1/");
}

uint32_t usbNcmIp() { return g_netif ? (uint32_t)IPAddress(192, 168, 7, 1) : 0; }

}  // namespace moto

// ---- móc nối với TinyUSB ----
extern "C" {

bool tud_network_recv_cb(const uint8_t* src, uint16_t size) {
  if (moto::g_netif && size) {
    void* copy = malloc(size);
    if (copy) {
      memcpy(copy, src, size);
      if (esp_netif_receive(moto::g_netif, copy, size, copy) != ESP_OK) free(copy);
    }
  }
  tud_network_recv_renew();
  return true;
}

uint16_t tud_network_xmit_cb(uint8_t* dst, void* ref, uint16_t arg) {
  memcpy(dst, ref, arg);
  return arg;
}

void tud_network_init_cb(void) {}

usbd_class_driver_t const* usbd_app_driver_get_cb(uint8_t* count) {
  static const usbd_class_driver_t ncm = {
#if CFG_TUSB_DEBUG >= 2
      "NCM",
#endif
      netd_init, netd_reset, netd_open, netd_control_xfer_cb, netd_xfer_cb, nullptr};
  *count = 1;
  return &ncm;
}

}  // extern "C"

#else
namespace moto {
void usbNcmRegister(const uint8_t*) {}
void usbNcmStartNetif() {}
uint32_t usbNcmIp() { return 0; }
}  // namespace moto
#endif
