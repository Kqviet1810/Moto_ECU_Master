// storage_service.cpp - xem storage_service.h
#include "storage_service.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <new>
#if FEATURE_SD_STORE
#include <SD.h>
#include <SPI.h>
#endif
#include "../config/board_pins.h"
#include "../config/build_flags.h"
#include "../net/console.h"
#include "arduino_fs.h"

namespace moto {

static const size_t kHeadBytes = 96 * 1024;   // đoạn chat lúc dò (PSRAM)
static const size_t kTailBytes = 32 * 1024;   // đoạn chat cuối phiên (PSRAM)

static StorageInit g_in;
static store::ArduinoFs* g_fs = nullptr;
static store::Store* g_store = nullptr;
static store::Recorder* g_rec = nullptr;
static store::StorageApi* g_api = nullptr;
static bool g_onSd = false, g_ready = false, g_busHeld = false;

static void busEnterOnce() {
  if (g_busHeld || !g_in.busEnter) return;
  g_busHeld = true;
  g_in.busEnter();
}

#if FEATURE_SD_STORE
static uint64_t sdTotal() { return SD.totalBytes(); }
static uint64_t sdUsed() { return SD.usedBytes(); }
#endif
static uint64_t flashTotal() { return LittleFS.totalBytes(); }
static uint64_t flashUsed() { return LittleFS.usedBytes(); }

static void simToggled(void*, bool on) {
  if (g_in.onSimToggle) g_in.onSimToggle(on);
}

bool storageBegin(const StorageInit& in) {
  g_in = in;
  void* hp = ps_malloc(kHeadBytes);
  void* tp = ps_malloc(kTailBytes);
  if (!hp || !tp) {
    console().println("[STORE] khong du PSRAM cho bo dem chat: khong ghi phien");
    return false;
  }
  store::Limits lim;
  bool sd = false;
#if FEATURE_SD_STORE
  if (in.busEnter) {
    busEnterOnce();
    const uint32_t freqs[2] = {20000000, 4000000};
    for (int i = 0; i < 2 && !sd; i++) {
      sd = SD.begin(PIN_SD_CS, SPI, freqs[i]) && SD.cardType() != CARD_NONE;
      if (!sd) SD.end();
    }
    if (sd) console().printf("[STORE] the SD %llu MB (CHUA thu tren board that: kiem tra man hinh / cam ung con dung khong)\n", SD.cardSize() >> 20);
    else console().println("[STORE] khong thay the SD: luu vao flash (LittleFS)");
    if (!sd) { g_in.busLeave(); g_busHeld = false; }
  }
#endif
  if (sd) {
#if FEATURE_SD_STORE
    g_fs = new store::ArduinoFs(SD, sdTotal, sdUsed, busEnterOnce);
#endif
  } else {
    // 320 KB flash dùng chung với /rawlog.txt: giữ ít phiên, đoạn chat ngắn, chừa chỗ trống
    lim.minFreeBytes = 96u * 1024u;
    lim.keepFull = 3;
    lim.chatCap = 24u * 1024u;
    lim.unmatchedKeep = 3;
    g_fs = new store::ArduinoFs(LittleFS, flashTotal, flashUsed, nullptr);
  }
  g_onSd = sd;
  g_store = new store::Store(*g_fs, lim);
  if (!g_store->begin()) {
    console().println("[STORE] khong dung duoc cay thu muc: khong ghi phien");
    storageFrameEnd();
    g_ready = false;
    return false;
  }
  g_rec = new store::Recorder(*g_store, (char*)hp, kHeadBytes, (char*)tp, kTailBytes);
  g_rec->setVersions(in.fw, in.decoder);
  g_rec->setRecordSim(in.recSim);
  g_api = new store::StorageApi(*g_store, g_rec);
  g_api->setMedia(sd ? "sd" : "flash");
  g_api->setSimHook(simToggled, nullptr);
  g_ready = true;
  console().printf("[STORE] san sang (%s), phien tiep theo #%lu\n", sd ? "SD" : "flash", (unsigned long)g_store->lastSeq() + 1);
  storageFrameEnd();
  return true;
}

bool storageReady() { return g_ready; }
bool storageOnSd() { return g_onSd; }
store::Store* storageStore() { return g_store; }
store::Recorder* storageRecorder() { return g_rec; }
store::StorageApi* storageApi() { return g_api; }

void storageLoopTick() {
  if (g_api) g_api->run();
}
void storageFrameEnd() {
  if (!g_busHeld) return;
  g_busHeld = false;
  if (g_in.busLeave) g_in.busLeave();
}

bool storageSubmit(int client, const char* line) { return g_api && g_api->submit(client, line); }
int storagePoll(int* client, char* out, size_t cap) { return g_api ? g_api->poll(client, out, cap) : 0; }
bool storageDevSubmit(const char* line) { return g_api && g_api->submit(store::kDevClient, line); }
int storageDevPoll(char* out, size_t cap) { return g_api ? g_api->pollDev(out, cap) : 0; }

}  // namespace moto
