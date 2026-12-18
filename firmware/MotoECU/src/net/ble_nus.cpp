#include "ble_nus.h"
#include "../config/build_flags.h"

#if FEATURE_BLE && __has_include(<NimBLEDevice.h>)
#include <NimBLEDevice.h>

namespace moto {

static const char* const kService = "6e400001-b5a3-f393-e0a9-e50e24dcca9e";
static const char* const kRx = "6e400002-b5a3-f393-e0a9-e50e24dcca9e";
static const char* const kTx = "6e400003-b5a3-f393-e0a9-e50e24dcca9e";

static BleEvents g_ev;
static NimBLECharacteristic* g_tx = nullptr;
static volatile bool g_up = false, g_adv = false;   // g_adv: đang muốn quảng bá (tắt BLE thì không tự quảng bá lại khi máy ngắt)
static volatile uint16_t g_mtu = 23, g_conn = 0;

class ServerCb : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* s, ble_gap_conn_desc* d) override {
    g_conn = d->conn_handle;
    g_mtu = 23;
    g_up = true;
    s->updateConnParams(d->conn_handle, 6, 12, 0, 200);   // 7,5-15 ms: độ trễ thấp
    g_ev.open();
  }
  void onDisconnect(NimBLEServer*) override {
    g_up = false;
    g_ev.closed();
    if (g_adv) NimBLEDevice::startAdvertising();
  }
  void onMTUChange(uint16_t mtu, ble_gap_conn_desc*) override { g_mtu = mtu; }
};

class RxCb : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c) override {
    std::string v = c->getValue();
    if (!v.empty()) g_ev.data((const uint8_t*)v.data(), v.size());
  }
};

bool bleStart(const char* name, const BleEvents& ev) {
  g_ev = ev;
  if (NimBLEDevice::getInitialized()) {   // đã dựng ngăn xếp từ trước (đã từng bật): chỉ quảng bá lại
    g_adv = true;
    NimBLEDevice::getAdvertising()->start();
    return true;
  }
  NimBLEDevice::init(name);
  NimBLEDevice::setMTU(517);
  NimBLEDevice::setPower(ESP_PWR_LVL_P6);
  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerCb());
  NimBLEService* svc = server->createService(kService);
  g_tx = svc->createCharacteristic(kTx, NIMBLE_PROPERTY::NOTIFY);
  NimBLECharacteristic* rx = svc->createCharacteristic(kRx, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
  rx->setCallbacks(new RxCb());
  svc->start();
  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(kService);
  adv->setScanResponse(true);   // tên nằm ở gói trả lời vì UUID 128 bit đã chiếm chỗ
  g_adv = true;
  adv->start();
  return true;
}

void bleDisconnectAll() {
  if (!NimBLEDevice::getInitialized()) return;
  NimBLEServer* s = NimBLEDevice::getServer();
  if (!s) return;
  for (uint16_t id : s->getPeerDevices()) s->disconnect(id);
}

void bleStop() {
  if (!NimBLEDevice::getInitialized()) return;
  g_adv = false;   // trước khi ngắt, để onDisconnect không quảng bá lại
  NimBLEDevice::getAdvertising()->stop();
  bleDisconnectAll();
}

bool bleSend(const uint8_t* d, size_t n) {
  if (!g_up || !g_tx || !g_tx->getSubscribedCount()) return false;
  size_t chunk = g_mtu > 23 ? (size_t)g_mtu - 3 : 20;
  for (size_t i = 0; i < n; i += chunk) {
    size_t c = n - i < chunk ? n - i : chunk;
    // Hàng đợi BLE đầy thì chờ một nhịp ngắn; vẫn đầy thì thôi (khung sau sẽ mới hơn).
    for (int tries = 0; os_msys_num_free() < 3; tries++) {
      if (tries > 10 || !g_up) return false;
      vTaskDelay(pdMS_TO_TICKS(3));
    }
    g_tx->setValue(d + i, c);
    g_tx->notify();
  }
  return true;
}

}  // namespace moto

#else
namespace moto {
bool bleStart(const char*, const BleEvents&) { return false; }
bool bleSend(const uint8_t*, size_t) { return false; }
void bleStop() {}
void bleDisconnectAll() {}
}  // namespace moto
#endif
