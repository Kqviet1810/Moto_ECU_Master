#include "usb_gadget.h"
#include "../config/build_flags.h"
#include "../link/link_server.h"

#if (FEATURE_USB_NET || FEATURE_USB_MIDI) && CONFIG_TINYUSB_ENABLED
#include <USB.h>
#include <USBCDC.h>
#include <esp32-hal-tinyusb.h>
#include <esp_mac.h>
#include <tusb.h>
#include "usb_ncm.h"

namespace moto {

static USBCDC g_cdc;

#if FEATURE_USB_MIDI
static bool g_midi = false;
static uint16_t midiDescriptor(uint8_t* dst, uint8_t* itf) {
  uint8_t str = tinyusb_add_string_descriptor("MotoECU MIDI");
  uint8_t ep = tinyusb_get_free_duplex_endpoint();
  if (!ep) return 0;
  uint8_t d[TUD_MIDI_DESC_LEN] = {TUD_MIDI_DESCRIPTOR(*itf, str, ep, (uint8_t)(0x80 | ep), 64)};
  *itf += 2;
  memcpy(dst, d, TUD_MIDI_DESC_LEN);
  return TUD_MIDI_DESC_LEN;
}
#endif

Stream* usbGadgetStart(uint8_t mode) {
  bool net = FEATURE_USB_NET && mode == link::NU_NET;
  bool midi = FEATURE_USB_MIDI && mode == link::NU_MIDI;
  if (!net && !midi) return nullptr;
  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  static char serial[13];
  snprintf(serial, sizeof serial, "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  g_cdc.setTxTimeoutMs(5);
  g_cdc.begin(115200);
  USB.productName("MotoECU");
  USB.manufacturerName("Moto ECU Master");
  USB.serialNumber(serial);
#if FEATURE_USB_NET
  if (net) usbNcmRegister(mac);
#endif
#if FEATURE_USB_MIDI
  if (midi) g_midi = tinyusb_enable_interface(USB_INTERFACE_MIDI, TUD_MIDI_DESC_LEN, midiDescriptor) == ESP_OK;
#endif
  USB.begin();
#if FEATURE_USB_NET
  if (net) usbNcmStartNetif();
#endif
  return &g_cdc;
}

uint32_t usbNetIp() {
#if FEATURE_USB_NET
  return usbNcmIp();
#else
  return 0;
#endif
}

#if FEATURE_USB_MIDI
// Gói: F0 7D <7 byte dữ liệu -> 1 byte bit cao + 7 byte 7 bit> F7 (trùng web/js/transports/midi.js).
bool usbMidiConnected() { return g_midi && tud_midi_mounted(); }

bool usbMidiSend(const uint8_t* d, size_t n) {
  static uint8_t out[900];
  if (!usbMidiConnected() || n > 760) return false;
  size_t o = 0;
  out[o++] = 0xF0;
  out[o++] = 0x7D;
  for (size_t i = 0; i < n; i += 7) {
    size_t c = n - i < 7 ? n - i : 7;
    uint8_t high = 0;
    for (size_t k = 0; k < c; k++) high |= (uint8_t)((d[i + k] >> 7) << k);
    out[o++] = high;
    for (size_t k = 0; k < c; k++) out[o++] = d[i + k] & 0x7F;
  }
  out[o++] = 0xF7;
  size_t sent = 0;
  for (int tries = 0; sent < o && tries < 20; tries++) {
    sent += tud_midi_stream_write(0, out + sent, o - sent);
    if (sent < o) vTaskDelay(1);
  }
  return sent == o;
}

int usbMidiRead(uint8_t* out, size_t max) {
  static uint8_t pend[320];
  static size_t len = 0;
  static bool in = false;
  if (!usbMidiConnected()) return 0;
  uint8_t b;
  while (tud_midi_available() && tud_midi_stream_read(&b, 1) == 1) {
    if (b == 0xF0) { in = true; len = 0; }
    else if (b == 0xF7 && in) {
      in = false;
      if (len < 1 || pend[0] != 0x7D) continue;
      size_t o = 0;
      for (size_t i = 1; i < len; i += 8) {
        uint8_t high = pend[i];
        for (size_t k = 1; k < 8 && i + k < len && o < max; k++) out[o++] = (uint8_t)(pend[i + k] | (((high >> (k - 1)) & 1) << 7));
      }
      return (int)o;
    } else if (b < 0x80 && in) {
      if (len < sizeof pend) pend[len++] = b;
      else in = false;
    }
  }
  return 0;
}
#else
bool usbMidiConnected() { return false; }
bool usbMidiSend(const uint8_t*, size_t) { return false; }
int usbMidiRead(uint8_t*, size_t) { return 0; }
#endif

}  // namespace moto

#else
namespace moto {
Stream* usbGadgetStart(uint8_t) { return nullptr; }
uint32_t usbNetIp() { return 0; }
int usbMidiRead(uint8_t*, size_t) { return 0; }
bool usbMidiSend(const uint8_t*, size_t) { return false; }
bool usbMidiConnected() { return false; }
}  // namespace moto
#endif
