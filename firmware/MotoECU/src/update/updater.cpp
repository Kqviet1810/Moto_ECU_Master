// updater.cpp - xem updater.h
#include "updater.h"
#include <Arduino.h>
#include <HTTPClient.h>
#include <SD.h>
#include <SPI.h>
#include <WiFiClientSecure.h>
#include <esp_system.h>
#include "../config/board_pins.h"
#include "../net/console.h"
#include "../net/net_service.h"
#include "fw_installer.h"
#include "fw_package.h"

namespace moto {

static const char kBase[] = "https://github.com/Kqviet1810/Moto_ECU_Master/releases/latest/download/";
static const size_t kSdChunk = 8192;

static UpdHooks g_h;
static volatile uint8_t g_state = US_IDLE, g_src = USRC_NONE, g_err = UE_NONE, g_pct = 0;
static char g_cur[12], g_next[12];
static uint32_t g_curVer = 0, g_nextVer = 0;
static char g_file[56];               // tên gói: WiFi = từ latest.json, SD = đường dẫn đầy đủ
static volatile uint8_t g_req = UR_NONE;
static FwInstaller g_inst;
static TaskHandle_t g_task = nullptr;
static bool g_hooked = false;
static uint32_t g_doneAt = 0, g_sdPos = 0;
static uint32_t g_sdTotal = 0;

static void setErr(UpdErr e) { g_err = e; g_state = US_ERROR; }
static UpdErr fromInst(FwInstaller::Err e) {
  switch (e) {
    case FwInstaller::IE_FORMAT: return UE_FORMAT;
    case FwInstaller::IE_SIG: return UE_SIG;
    case FwInstaller::IE_OLD: return UE_OLD;
    case FwInstaller::IE_SIZE: return UE_SIZE;
    case FwInstaller::IE_FLASH: return UE_FLASH;
    case FwInstaller::IE_HASH: return UE_HASH;
    default: return UE_NONE;
  }
}
static void beforeFlashOnce() {
  if (g_hooked) return;
  g_hooked = true;
  if (g_h.beforeFlash) g_h.beforeFlash();
}

void updateInit(const UpdHooks& h) {
  g_h = h;
  g_curVer = fwpkg::parseVersion(h.fw);
  fwpkg::versionStr(g_curVer, g_cur, sizeof g_cur);
  g_next[0] = 0;
}

void updatePost(UpdReq r) { g_req = r; }
bool updateBusy() { return g_state == US_INSTALLING || g_state == US_DONE; }

void updateGet(UpdStatus& s) {
  s.state = g_state;
  s.src = g_src;
  s.err = g_err;
  s.pct = g_pct;
  strlcpy(s.cur, g_cur, sizeof s.cur);
  strlcpy(s.next, g_next, sizeof s.next);
}

// ------------------------------------------------------------------ WiFi (luồng riêng) ----------
static bool wifiUp() {
  NetStatus ns;
  netStatus(ns);
  return ns.wifiState == 3;   // đã vào WiFi nhà
}

static bool httpOpen(HTTPClient& http, WiFiClientSecure& cli, const char* url) {
  cli.setInsecure();   // tính xác thực do chữ ký ECDSA của gói bảo đảm; TLS chỉ che nội dung truyền
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  http.setConnectTimeout(10000);
  http.setTimeout(12000);
  http.setReuse(false);
  return http.begin(cli, url);
}

static void wifiCheck() {
  if (!wifiUp()) { setErr(UE_NO_WIFI); return; }
  if (ESP.getMaxAllocHeap() < 48 * 1024) { setErr(UE_MEM); return; }
  WiFiClientSecure cli;
  HTTPClient http;
  char url[160];
  snprintf(url, sizeof url, "%slatest.json", kBase);
  if (!httpOpen(http, cli, url)) { setErr(UE_NET); return; }
  int code = http.GET();
  if (code != 200) { console().printf("[UPD] latest.json: HTTP %d\n", code); http.end(); setErr(UE_NET); return; }
  String body = http.getString();
  http.end();
  if (body.length() == 0 || body.length() > 2048) { setErr(UE_NET); return; }
  char ver[16], file[56];
  if (!fwpkg::jsonGet(body.c_str(), "version", ver, sizeof ver) || !fwpkg::jsonGet(body.c_str(), "file", file, sizeof file) ||
      !fwpkg::safeFileName(file)) {
    setErr(UE_FORMAT);
    return;
  }
  g_nextVer = fwpkg::parseVersion(ver);
  if (g_nextVer == 0) { setErr(UE_FORMAT); return; }
  fwpkg::versionStr(g_nextVer, g_next, sizeof g_next);
  strlcpy(g_file, file, sizeof g_file);
  console().printf("[UPD] may chu bao ban %s (dang chay %s)\n", g_next, g_cur);
  g_state = g_nextVer > g_curVer ? US_AVAILABLE : US_UPTODATE;
}

static void wifiInstall() {
  if (!wifiUp()) { setErr(UE_NO_WIFI); return; }
  if (ESP.getMaxAllocHeap() < 48 * 1024) { setErr(UE_MEM); return; }
  WiFiClientSecure cli;
  HTTPClient http;
  char url[200];
  snprintf(url, sizeof url, "%s%s", kBase, g_file);
  if (!httpOpen(http, cli, url)) { setErr(UE_NET); return; }
  int code = http.GET();
  if (code != 200) { console().printf("[UPD] tai goi: HTTP %d\n", code); http.end(); setErr(UE_NET); return; }
  const int len = http.getSize();
  g_inst.begin(g_curVer, false);
  beforeFlashOnce();
  static uint8_t buf[2048];
  WiFiClient* st = http.getStreamPtr();
  uint32_t got = 0, lastData = millis();
  bool ok = true;
  while (ok) {
    if (g_req == UR_CANCEL) { g_inst.abort(); http.end(); g_req = UR_NONE; g_state = US_IDLE; g_pct = 0; return; }
    size_t av = st->available();
    if (av) {
      size_t n = st->readBytes(buf, av > sizeof buf ? sizeof buf : av);
      if (!n) continue;
      lastData = millis();
      got += (uint32_t)n;
      ok = g_inst.feed(buf, n);
      if (g_inst.headerOk()) g_pct = (uint8_t)((uint64_t)g_inst.written() * 100 / (g_inst.imageSize() ? g_inst.imageSize() : 1));
      if (ok && g_inst.headerOk() && g_inst.written() == g_inst.imageSize()) break;   // đủ ảnh
    } else {
      if (!st->connected() && !st->available()) break;
      if (millis() - lastData > 15000) { http.end(); g_inst.abort(); setErr(UE_NET); return; }
      vTaskDelay(pdMS_TO_TICKS(5));
    }
  }
  http.end();
  (void)len; (void)got;
  if (!ok) { setErr(fromInst(g_inst.err())); return; }
  if (!g_inst.finish()) { setErr(fromInst(g_inst.err())); return; }
  g_pct = 100;
  g_doneAt = millis();
  g_state = US_DONE;
}

static void wifiTask(void* arg) {
  const uint8_t what = (uint8_t)(uintptr_t)arg;
  if (what == UR_CHECK_WIFI) wifiCheck();
  else wifiInstall();
  g_task = nullptr;
  vTaskDelete(nullptr);
}

static void startTask(UpdReq what) {
  if (g_task) return;
  if (xTaskCreate(wifiTask, "upd", 12288, (void*)(uintptr_t)what, 1, &g_task) != pdPASS) { g_task = nullptr; setErr(UE_MEM); }
}

// ------------------------------------------------------------------ thẻ SD (từng bước trong loop) ----------
static bool sdMount() {
  const uint32_t freqs[2] = {20000000, 4000000};
  for (int i = 0; i < 2; i++) {
    if (SD.begin(PIN_SD_CS, SPI, freqs[i]) && SD.cardType() != CARD_NONE) return true;
    SD.end();
  }
  return false;
}

// Tìm gói .ocfw hợp lệ có số bản cao nhất ở "/" và "/update". Trả UE_NONE nếu thấy (g_file, g_next đã đặt).
static UpdErr sdScan() {
  if (g_h.sdBusEnter) g_h.sdBusEnter();
  UpdErr res = UE_NO_SD;
  if (sdMount()) {
    res = UE_NO_FILE;
    uint32_t best = 0;
    UpdErr firstBad = UE_NONE;
    const char* dirs[2] = {"/update", "/"};
    for (int d = 0; d < 2; d++) {
      File dir = SD.open(dirs[d]);
      if (!dir || !dir.isDirectory()) { if (dir) dir.close(); continue; }
      for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
        if (f.isDirectory()) { f.close(); continue; }
        char nm[48];
        strlcpy(nm, f.name(), sizeof nm);
        const char* base = strrchr(nm, '/');
        base = base ? base + 1 : nm;
        size_t bl = strlen(base);
        bool isPkg = bl > 5 && strcasecmp(base + bl - 5, ".ocfw") == 0;
        uint8_t hdr[fwpkg::kHdrLen];
        if (isPkg && f.read(hdr, sizeof hdr) == (int)sizeof hdr) {
          fwpkg::Header h;
          FwInstaller::Err e = FwInstaller::inspect(hdr, g_curVer, false, h);
          if (e == FwInstaller::IE_NONE) {
            if (h.version > best) {
              best = h.version;
              snprintf(g_file, sizeof g_file, "%s/%s", d == 0 ? "/update" : "", base);
              g_nextVer = h.version;
              g_sdTotal = (uint32_t)(fwpkg::kHdrLen + h.imageSize);
            }
          } else if (firstBad == UE_NONE) {
            firstBad = fromInst(e);
          }
        }
        f.close();
      }
      dir.close();
    }
    if (best) { res = UE_NONE; fwpkg::versionStr(best, g_next, sizeof g_next); }
    else if (firstBad != UE_NONE) res = firstBad;   // thấy tệp .ocfw nhưng không dùng được: nói rõ vì sao
  }
  if (g_h.sdBusLeave) g_h.sdBusLeave();
  return res;
}

static bool sdStep() {   // đọc một đoạn rồi đưa cho bộ cài; false = xong hoặc lỗi
  uint8_t buf[kSdChunk];
  if (g_h.sdBusEnter) g_h.sdBusEnter();
  int n = -1;
  File f = SD.open(g_file, FILE_READ);
  if (f) {
    if (f.seek(g_sdPos)) n = f.read(buf, sizeof buf);
    f.close();
  }
  if (g_h.sdBusLeave) g_h.sdBusLeave();
  if (n <= 0) {
    if (g_sdPos >= g_sdTotal) return false;
    g_inst.abort();
    setErr(UE_SIZE);   // thẻ rút giữa chừng / tệp ngắn hơn đầu gói nói
    return false;
  }
  g_sdPos += (uint32_t)n;
  if (!g_inst.feed(buf, (size_t)n)) { setErr(fromInst(g_inst.err())); return false; }
  if (g_inst.headerOk()) g_pct = (uint8_t)((uint64_t)g_inst.written() * 100 / (g_inst.imageSize() ? g_inst.imageSize() : 1));
  return g_sdPos < g_sdTotal;
}

// ------------------------------------------------------------------ vòng loop ----------
void updateTick(uint32_t now) {
  const uint8_t r = g_req;
  if (r != UR_NONE && r != UR_CANCEL) {   // UR_CANCEL do luồng WiFi tự xử lý khi đang tải; ở các trạng thái khác xử lý dưới
    g_req = UR_NONE;
    switch (r) {
      case UR_CHECK_WIFI:
        if (g_state == US_INSTALLING || g_task) break;
        g_src = USRC_WIFI; g_err = UE_NONE; g_pct = 0; g_next[0] = 0; g_state = US_CHECKING;
        startTask(UR_CHECK_WIFI);
        break;
      case UR_SCAN_SD:
        if (g_state == US_INSTALLING || g_task) break;
        g_src = USRC_SD; g_err = UE_NONE; g_pct = 0; g_next[0] = 0; g_state = US_CHECKING;
        {
          UpdErr e = sdScan();
          if (e == UE_NONE) g_state = US_AVAILABLE;
          else setErr(e);
        }
        break;
      case UR_INSTALL:
        if (g_state != US_AVAILABLE) break;
        g_pct = 0;
        g_err = UE_NONE;
        g_state = US_INSTALLING;
        if (g_src == USRC_WIFI) startTask(UR_INSTALL);
        else {
          g_inst.begin(g_curVer, false);
          g_sdPos = 0;
          beforeFlashOnce();
        }
        break;
      case UR_CLOSE:
        if (g_state != US_INSTALLING && g_state != US_DONE && !g_task) { g_state = US_IDLE; g_src = USRC_NONE; g_err = UE_NONE; g_pct = 0; }
        break;
      default: break;
    }
  } else if (r == UR_CANCEL) {
    if (g_state == US_INSTALLING && g_src == USRC_SD) { g_req = UR_NONE; g_inst.abort(); g_state = US_IDLE; g_pct = 0; }
    else if (g_state != US_INSTALLING) { g_req = UR_NONE; if (!g_task) g_state = US_IDLE; }
    // đang tải qua WiFi: luồng tải tự thấy UR_CANCEL và dừng
  }
  if (g_state == US_INSTALLING && g_src == USRC_SD) {
    if (!sdStep() && g_state == US_INSTALLING) {
      if (g_inst.finish()) { g_pct = 100; g_doneAt = now; g_state = US_DONE; }
      else setErr(fromInst(g_inst.err()));
    }
  }
  if (g_state == US_DONE && now - g_doneAt > 2500) {
    console().println("[UPD] khoi dong lai de chay ban moi");
    delay(100);
    esp_restart();
  }
}

}  // namespace moto
