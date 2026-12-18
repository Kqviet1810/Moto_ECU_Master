// Giao diện cảm ứng ECU MONITOR (480x320, nằm ngang) – dành cho LovyanGFX.
//
//  * Không dùng gì của Arduino (millis, Preferences, ...) → build thử được trên PC (xem tools/ui_preview).
//  * Vẽ vào bất kỳ lgfx::LovyanGFX* nào (sprite trong PSRAM hoặc thẳng ra panel).
//  * Chữ tiếng Việt, icon, số lớn, hình xe nằm trong assets.h (sinh bởi tools/ui_preview/gen_ui_assets.py).
#pragma once
#include <LovyanGFX.hpp>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "assets.h"
#include "brand_assets.h"
#include "inflate.h"
#include "ecu_data.h"

namespace ui {

static_assert(M_COUNT == assets::METRIC_COUNT_ASSETS, "enum Metric lệch với gen_ui_assets.py");

constexpr int SCR_W = 480;
constexpr int SCR_H = 320;
constexpr int PW = 320, PH = 480;   // bản màn hình dọc
constexpr int NSLOT = 7;  // 2 trái + 2 phải + 3 dưới

// ------------------------------------------------------------------------------------------------
// Màu (RGB888)
// ------------------------------------------------------------------------------------------------
// Hai bộ màu: tối (mặc định) và sáng. Là biến chứ không phải hằng để đổi được lúc chạy (Cài đặt → Giao diện); mọi chỗ vẽ đọc màu
// lúc vẽ, không giữ bản sao tĩnh (đừng khai báo "static const" chứa col::... vì nó chỉ khởi tạo một lần).
namespace col {
// Bảng màu MOTRIX: đen / trắng / xanh lơ 00C9FD (lấy từ logo). ACCENT là xanh lơ thương hiệu; SIL là màu bóng xe mờ trong logo.
inline uint32_t BG = 0x07090D, CARD = 0x131A24, CARD_TOP = 0x1D2633, CARD_PRESS = 0x26323F, BORDER = 0x2A3544;
inline uint32_t TEXT = 0xF4F6F8, MUTED = 0xB4BFCC, DIM = 0x7A8799;
inline uint32_t ACCENT = 0x00C9FD, GOOD = 0x2FD68F, WARN = 0xFFB02E, BAD = 0xFF5C61;  // ACCENT: chỉ cho điều khiển
inline uint32_t TRACK = 0x1C2531, RED_ZONE = 0x4A1F2B, SEG_ON = 0x19D2FF, SIL = 0x414B57;
inline uint32_t ON_ACCENT = 0x00141F;   // màu chữ trên nút ACCENT
inline bool isLight = false;
inline void apply(bool light) {
  isLight = light;
  if (!light) {
    BG = 0x07090D; CARD = 0x131A24; CARD_TOP = 0x1D2633; CARD_PRESS = 0x26323F; BORDER = 0x2A3544;
    TEXT = 0xF4F6F8; MUTED = 0xB4BFCC; DIM = 0x7A8799;
    ACCENT = 0x00C9FD; GOOD = 0x2FD68F; WARN = 0xFFB02E; BAD = 0xFF5C61;
    TRACK = 0x1C2531; RED_ZONE = 0x4A1F2B; SEG_ON = 0x19D2FF; SIL = 0x414B57; ON_ACCENT = 0x00141F;
  } else {
    BG = 0xEEF2F6; CARD = 0xFFFFFF; CARD_TOP = 0xF6F9FC; CARD_PRESS = 0xDDE6EF; BORDER = 0xCCD6E1;
    TEXT = 0x0B1220; MUTED = 0x435065; DIM = 0x6D7B8F;
    ACCENT = 0x0089C9; GOOD = 0x0E9F6E; WARN = 0xC77700; BAD = 0xE03B43;
    TRACK = 0xDCE4EE; RED_ZONE = 0xF7D5D8; SEG_ON = 0x0AA0E0; SIL = 0xB9C4D2; ON_ACCENT = 0xFFFFFF;
  }
}
}  // namespace col

// ------------------------------------------------------------------------------------------------
// Cấu hình người dùng (lưu bằng Preferences trong file .ino)
// ------------------------------------------------------------------------------------------------
struct Alarm {
  float warnHi, alarmHi, warnLo, alarmLo;  // NAN = tắt
};

struct Config {
  uint8_t ver;
  uint8_t brightness;      // 10..100 (%)
  uint8_t demo;            // 1 = dữ liệu mô phỏng
  uint8_t fahrenheit;      // 0 = °C, 1 = °F
  uint8_t mph;             // 0 = km/h, 1 = mph
  uint8_t slot[NSLOT];     // thông số hiển thị ở từng ô
  uint16_t rpmMax;         // 8000 / 9000 / 10000 / 12000
  uint16_t rpmRed;         // vạch đỏ
  uint16_t clockMin;       // phút trong ngày tại lúc cài
  float tpsV0, tpsV1;      // điện áp TPS lúc đóng / mở hết
  uint16_t hintYear;       // 0 = tự động; 2015..2026 = gợi ý đời xe cho lần dò sau (chỉ đổi THỨ TỰ thử, không bỏ qua gì)
  uint8_t realKline;       // 0 = ECU mô phỏng trong chip, 1 = K-line thật (UART1 + L9637D) cho lần kết nối sau
  uint8_t techMode;        // 1 = chế độ kỹ thuật: quét bảng 0x00..0xFF ở lần dò sau (vẫn chỉ phát lệnh đọc)
  uint8_t hintModel;       // 0 = tự nhận diện, 1 = Air Blade, 2 = Vision, 3 = khác (chỉ để ghi nhãn; đời xe mới đổi thứ tự dò)
  Alarm alarm[M_COUNT];
  uint8_t termsVer;        // phiên bản điều khoản đã đồng ý (0 = chưa đồng ý → hiện điều khoản khi mở máy)
  uint8_t consent;         // 0 chưa hỏi, 1 chỉ kết nối (không gửi gì), 2 đồng ý đóng góp dữ liệu ẩn danh
  uint8_t consentVer;      // phiên bản cam kết lúc chọn
  uint16_t termsMin, consentMin;   // đồng hồ máy (phút trong ngày) lúc đồng ý; thiết bị chưa có ngày thật
  uint8_t light;           // 0 = giao diện tối, 1 = giao diện sáng
  uint8_t showClock;       // 1 = hiện giờ ở thanh trên (giờ lấy từ mạng qua WiFi nhà; mặc định tắt)
  uint8_t port;            // 0 = màn hình ngang (mặc định), 1 = màn hình dọc (các trang có bản dọc; trang kỹ thuật tự chuyển sang ngang)
  uint8_t rot;             // 0 = thường, 1 = lật 180° (đổi chiều lắp màn hình; hiệu chuẩn cảm ứng riêng cho từng chiều)

  static constexpr uint8_t VERSION = 8;
  void defaults();
};

struct MInfo {
  float mn, mx, step;
  uint8_t dec;
};
// mn/mx: dải thanh tiến trình, biểu đồ và giới hạn khi chỉnh cảnh báo (đơn vị chuẩn)
static const MInfo INFO[M_COUNT] = {
    {0, 12000, 100, 0},   // RPM
    {0, 150, 5, 0},       // ECT
    {-10, 100, 5, 0},     // IAT
    {0, 100, 5, 0},       // TPS
    {0, 110, 5, 0},       // MAP
    {0, 1.0f, 0.05f, 2},  // O2
    {8, 16, 0.1f, 1},     // BATT
    {0, 120, 5, 0},       // SPEED
    {0, 10, 0.1f, 2},     // INJ
    {-10, 50, 1, 1},      // IGN
    {0, 10, 1, 0},        // DTC
};

inline void Config::defaults() {
  ver = VERSION;
  brightness = 80;
  demo = 0;        // luôn tắt khi khởi động: máy chỉ dò ECU khi người dùng nhấn BẮT ĐẦU
  fahrenheit = 0;
  mph = 0;
  const uint8_t s[NSLOT] = {M_ECT, M_TPS, M_IAT, M_O2, M_BATT, M_DTC, M_SPEED};
  for (int i = 0; i < NSLOT; i++) slot[i] = s[i];
  rpmMax = 10000;
  rpmRed = 8500;
  clockMin = 8 * 60;
  tpsV0 = 0.5f;  // giả định điển hình 0.5..4.5 V – cần hiệu chuẩn lại trên xe
  tpsV1 = 4.5f;
  hintYear = 0;
  techMode = 0;
  realKline = 1;   // xe thật; ECU mô phỏng chọn ở màn hình mở đầu
  hintModel = 0;
  termsVer = 0;
  consent = 0;
  consentVer = 0;
  termsMin = 0;
  consentMin = 0;
  light = 0;
  rot = 0;
  port = 0;
  showClock = 0;
  for (int i = 0; i < M_COUNT; i++) alarm[i] = {NAN, NAN, NAN, NAN};
  // Ngưỡng mặc định mang tính tham khảo, chỉnh được trong tab "Cảnh báo".
  alarm[M_ECT] = {105, 115, NAN, NAN};
  alarm[M_IAT] = {60, 80, NAN, NAN};
  alarm[M_BATT] = {15.0f, 15.5f, 12.0f, 11.5f};
  alarm[M_DTC] = {0.5f, NAN, NAN, NAN};
}

// Byte `rot` nằm trong phần đệm cuối cấu trúc: kích thước không đổi nên cấu hình đã lưu vẫn đọc được (byte đệm cũ = 0).
static_assert(sizeof(Config) == 224, "Config đổi kích thước: cấu hình đã lưu sẽ bị bỏ (xem loadConfig)");

inline uint8_t levelOf(const Config& c, Metric m, float v) {
  if (m == M_RPM) return v >= c.rpmRed ? 2 : (v >= c.rpmRed - 300 ? 1 : 0);
  const Alarm& a = c.alarm[m];
  if (!isnan(a.alarmHi) && v >= a.alarmHi) return 2;
  if (!isnan(a.alarmLo) && v <= a.alarmLo) return 2;
  if (!isnan(a.warnHi) && v >= a.warnHi) return 1;
  if (!isnan(a.warnLo) && v <= a.warnLo) return 1;
  return 0;
}

// ------------------------------------------------------------------------------------------------
// Hình chữ nhật + vẽ mặt nạ alpha
// ------------------------------------------------------------------------------------------------
struct Rect {
  int16_t x, y, w, h;
  bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

#ifdef UI_AUDIT
void uiAuditHook(int x, int y, int w, int h, int kind);   // chỉ có khi dựng bản kiểm tra bố cục (tools/ui_preview/sim_shot.cpp)
#endif

namespace draw {

inline uint16_t to565(uint32_t c) {
  return (uint16_t)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F));
}

inline uint16_t blend565(uint32_t fg, uint32_t bg, uint8_t a) {
  if (a == 0) return to565(bg);
  if (a == 255) return to565(fg);
  uint32_t r = (((fg >> 16) & 255) * a + ((bg >> 16) & 255) * (255 - a)) / 255;
  uint32_t g = (((fg >> 8) & 255) * a + ((bg >> 8) & 255) * (255 - a)) / 255;
  uint32_t b = ((fg & 255) * a + (bg & 255) * (255 - a)) / 255;
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

inline uint32_t mix888(uint32_t fg, uint32_t bg, float a) {
  if (a <= 0.0f) return bg;
  if (a >= 1.0f) return fg;
  uint32_t r = (uint32_t)(((fg >> 16) & 255) * a + ((bg >> 16) & 255) * (1.0f - a) + 0.5f);
  uint32_t g = (uint32_t)(((fg >> 8) & 255) * a + ((bg >> 8) & 255) * (1.0f - a) + 0.5f);
  uint32_t b = (uint32_t)((fg & 255) * a + (bg & 255) * (1.0f - a) + 0.5f);
  return (r << 16) | (g << 8) | b;
}

// Vẽ mặt nạ alpha (nhãn/icon/số) lên nền phẳng màu bg.
// Vùng giải nén dùng chung cho nhãn chữ và các dải logo (đều lưu nén trong flash): một bản duy nhất, không tốn thêm RAM.
constexpr size_t UNZ_BYTES = assets::LABEL_MAX_BYTES > brand::BAND_MAX_BYTES ? assets::LABEL_MAX_BYTES : brand::BAND_MAX_BYTES;
inline uint8_t* unzBuf() {
  static uint8_t b[UNZ_BYTES];
  return b;
}
inline uint16_t* pixBuf() {   // vùng đệm điểm ảnh dùng chung (8 KB): mask() và cimg() không bao giờ chạy cùng lúc
  static uint16_t b[4096];
  return b;
}

inline void mask(lgfx::LovyanGFX* g, const assets::Mask& m, int x, int y, uint32_t fg, uint32_t bg) {
  uint16_t* buf = pixBuf();
  uint8_t* unz = unzBuf();
  if (m.w == 0 || m.h == 0) return;
#ifdef UI_AUDIT
  uiAuditHook(x, y, m.w, m.h, 0);
#endif
  const uint8_t* alpha = m.a;
  if (m.z) {
    if (inf::inflateRaw(m.a, m.z, unz, UNZ_BYTES) != (int)m.w * m.h) return;   // dữ liệu hỏng: bỏ qua, không vẽ rác
    alpha = unz;
  }
  int rows = 4096 / m.w;
  if (rows < 1) rows = 1;
  for (int r0 = 0; r0 < m.h; r0 += rows) {
    int n = (m.h - r0 < rows) ? (m.h - r0) : rows;
    const uint8_t* src = alpha + (size_t)r0 * m.w;
    for (int i = 0; i < n * m.w; i++) buf[i] = blend565(fg, bg, src[i]);
    g->pushImage(x, y + r0, m.w, n, reinterpret_cast<const lgfx::rgb565_t*>(buf));  // rgb565 "thường" (không đảo byte)
  }
}

// Vẽ ảnh logo 4 lớp màu (brand_assets.h) lên nền phẳng bg; cols[0..3] = màu của từng lớp.
inline void cimg(lgfx::LovyanGFX* g, const brand::Img& im, int x, int y, const uint32_t* cols, uint32_t bg) {
  uint16_t* buf = pixBuf();
  uint8_t* unz = unzBuf();
  uint16_t c565[4];
  for (int i = 0; i < 4; i++) c565[i] = to565(cols[i]);
  const uint16_t bg565 = to565(bg);
  for (int b = 0; b < im.nb; b++) {
    const brand::Band& bd = im.b[b];
    const uint8_t* src = bd.a;
    if (bd.z) {
      if (inf::inflateRaw(bd.a, bd.z, unz, UNZ_BYTES) != (int)im.w * bd.h) continue;
      src = unz;
    }
    int rows = 4096 / im.w;
    if (rows < 1) rows = 1;
    for (int r0 = 0; r0 < bd.h; r0 += rows) {
      int n = (bd.h - r0 < rows) ? (bd.h - r0) : rows;
      const uint8_t* s = src + (size_t)r0 * im.w;
      for (int i = 0; i < n * im.w; i++) {
        uint8_t v = s[i], a = v & 63;
        buf[i] = !a ? bg565 : (a == 63 ? c565[v >> 6] : blend565(cols[v >> 6], bg, (uint8_t)((a << 2) | (a >> 4))));
      }
      g->pushImage(x, y + bd.y + r0, im.w, n, reinterpret_cast<const lgfx::rgb565_t*>(buf));
    }
  }
}

inline const assets::Mask& label(uint16_t id) { return assets::LABELS[id]; }
inline const assets::Mask& icon(uint8_t id) { return assets::ICONS[id]; }

inline void labelAt(lgfx::LovyanGFX* g, uint16_t id, int x, int y, uint32_t fg, uint32_t bg) {
  mask(g, label(id), x, y, fg, bg);
}
inline void labelC(lgfx::LovyanGFX* g, uint16_t id, int cx, int y, uint32_t fg, uint32_t bg) {
  mask(g, label(id), cx - label(id).w / 2, y, fg, bg);
}
// căn giữa cả theo chiều dọc trong hình chữ nhật
inline void labelIn(lgfx::LovyanGFX* g, uint16_t id, const Rect& r, uint32_t fg, uint32_t bg) {
  const assets::Mask& m = label(id);
  mask(g, m, r.x + (r.w - m.w) / 2, r.y + (r.h - m.h) / 2, fg, bg);
}
inline void iconAt(lgfx::LovyanGFX* g, uint8_t id, int x, int y, uint32_t fg, uint32_t bg) {
  mask(g, icon(id), x, y, fg, bg);
}

inline int numIdx(char c) {
  const char* p = strchr(assets::NUM_CHARS, c);
  return (p && c) ? (int)(p - assets::NUM_CHARS) : -1;
}
inline int numWidth(const assets::NumFont& f, const char* s) {
  int w = 0;
  for (; *s; s++) {
    int i = numIdx(*s);
    if (i >= 0) w += f.adv[i];
  }
  return w;
}
inline void num(lgfx::LovyanGFX* g, const assets::NumFont& f, const char* s, int x, int y, uint32_t fg,
                uint32_t bg) {
  for (; *s; s++) {
    int i = numIdx(*s);
    if (i < 0) continue;
    const assets::Mask& m = f.g[i];
    mask(g, m, x + (f.adv[i] - m.w) / 2, y, fg, bg);
    x += f.adv[i];
  }
}
inline void numC(lgfx::LovyanGFX* g, const assets::NumFont& f, const char* s, int cx, int y, uint32_t fg,
                 uint32_t bg) {
  num(g, f, s, cx - numWidth(f, s) / 2, y, fg, bg);
}
inline void numR(lgfx::LovyanGFX* g, const assets::NumFont& f, const char* s, int rx, int y, uint32_t fg,
                 uint32_t bg) {
  num(g, f, s, rx - numWidth(f, s), y, fg, bg);
}

// Chữ ASCII (id, mã hex, số) từ phông dựng sẵn; ký tự ngoài 0x20..0x7E vẽ thành '?'.
inline int asciiW(const assets::AscFont& f, const char* s) {
  int w = 0;
  for (; *s; s++) {
    unsigned c = (uint8_t)*s;
    if (c < 0x20 || c > 0x7E) c = '?';
    w += f.g[c - 0x20].w;
  }
  return w;
}
inline void ascii(lgfx::LovyanGFX* g, const assets::AscFont& f, const char* s, int x, int y, uint32_t fg, uint32_t bg) {
  for (; *s; s++) {
    unsigned c = (uint8_t)*s;
    if (c < 0x20 || c > 0x7E) c = '?';
    const assets::Mask& m = f.g[c - 0x20];
    if (c != ' ') mask(g, m, x, y, fg, bg);
    else g->fillRect(x, y, m.w, m.h, bg);
    x += m.w;
  }
}
inline void asciiC(lgfx::LovyanGFX* g, const assets::AscFont& f, const char* s, int cx, int y, uint32_t fg, uint32_t bg) {
  ascii(g, f, s, cx - asciiW(f, s) / 2, y, fg, bg);
}
inline void asciiR(lgfx::LovyanGFX* g, const assets::AscFont& f, const char* s, int rx, int y, uint32_t fg, uint32_t bg) {
  ascii(g, f, s, rx - asciiW(f, s), y, fg, bg);
}

}  // namespace draw

// ------------------------------------------------------------------------------------------------
// Ứng dụng
// ------------------------------------------------------------------------------------------------
class App {
 public:
  enum Page : uint8_t { P_DASH, P_SET, P_DETAIL, P_LINK, P_HOME, P_VEH, P_NET, P_KEYS, P_TERMS, P_CONSENT, P_SPLASH };
  // T_NET không có nội dung riêng: chạm vào là sang trang Thiết bị và kết nối (P_NET)
  enum Cat : uint8_t { C_SCREEN, C_GENERAL, C_SLOTS, C_ALARM, C_GAUGE, C_SENSOR, C_NET, C_INFO, C_COUNT };
  enum NetTab : uint8_t { NT_LINKS, NT_WIFI, NT_PAIR, NT_INFO, NT_STORE, NT_COUNT };
  enum LinkTab : uint8_t { LT_OVER, LT_TABLES, LT_LAYOUT, LT_DTC, LT_ANALYZE, LT_COUNT };
  // Yêu cầu từ trang Kết nối ECU gửi cho file .ino / tác vụ ECU (lấy bằng takeLinkRequest)
  enum LinkReq : uint8_t { LR_NONE, LR_CONNECT, LR_CANCEL, LR_REFRESH_DTC, LR_CAL_START, LR_CAL_STOP, LR_LOG_SAVE, LR_LOG_DUMP, LR_DISCONNECT };
  // Mã thông báo ngắn hiện ở trang Kết nối ECU (setLinkToast)
  enum Toast : uint8_t { TOAST_NONE, TOAST_LOG_SAVED, TOAST_LOG_FAIL, TOAST_LOG_SENT };

  Config cfg;

  // ---- vòng đời ----
  // start = trang đầu tiên: màn hình mở đầu (P_HOME) trên board; công cụ kiểm tra có thể bắt đầu ở P_DASH
  void begin(lgfx::LovyanGFX* target, uint32_t now, Page start = P_HOME) {
    g_ = target;
    clockBase_ = now;
    nowMs_ = now;
    for (int m = 0; m < M_COUNT; m++)
      for (int i = 0; i < HIST; i++) hist_[m][i] = NAN;
    sp_ = 0;
    startPage(start);
  }
  // mở máy: màn chào (chạm để bỏ qua) → màn hình mở đầu; chưa đồng ý điều khoản thì hộp nhắc nổi lên sau chừng 0,7 giây
  void startPage(Page p) {
    termsFirst_ = false;
    if (p == P_HOME) { splashAt_ = nowMs_; splashFrameAt_ = 0; splashDone_ = false; gotoPage(P_SPLASH); }
    else gotoPage(p);
  }
  bool termsOk() const { return cfg.termsVer == TERMS_VER; }
  static constexpr uint8_t TERMS_VER = 1, CONSENT_VER = 1;
  bool takeFactoryReset() { bool r = factoryPending_; factoryPending_ = false; return r; }
  // sau khi thiết bị khởi động lại (mô phỏng): về màn hình mở đầu, giữ cấu hình
  void afterReboot() {
    rebooting_ = false;
    autoDash_ = false;
    sp_ = 0;
    startPage(P_HOME);
  }
  void showRebooting() { rebooting_ = true; needFull_ = true; }
  void applyRejected() { rebooting_ = false; needFull_ = true; }   // firmware không nhận cấu hình (không hợp lệ): ở lại trang này
  void setTarget(lgfx::LovyanGFX* t) { g_ = t; }
  void sanitize() {  // gọi sau khi nạp cấu hình từ flash
    if (cfg.ver != Config::VERSION) cfg.defaults();
    if (cfg.brightness < 10 || cfg.brightness > 100) cfg.brightness = 80;
    bool okMax = false;
    for (uint16_t v : RPM_MAX_LIST) okMax |= (cfg.rpmMax == v);
    if (!okMax) cfg.rpmMax = 10000;
    if (cfg.rpmRed < 3000 || cfg.rpmRed > cfg.rpmMax) cfg.rpmRed = cfg.rpmMax - 1500;
    for (int i = 0; i < NSLOT; i++)
      if (cfg.slot[i] >= M_COUNT || cfg.slot[i] == M_RPM) cfg.slot[i] = M_ECT;
    if (cfg.clockMin >= 1440) cfg.clockMin = 8 * 60;
    if (cfg.hintYear != 0 && (cfg.hintYear < 2015 || cfg.hintYear > 2026)) cfg.hintYear = 0;
    if (cfg.techMode > 1) cfg.techMode = 0;
    if (cfg.realKline > 1) cfg.realKline = 1;
    if (cfg.hintModel > 3) cfg.hintModel = 0;
    if (cfg.consent > 2) cfg.consent = 0;
    if (cfg.rot > 1) cfg.rot = 0;
    if (cfg.port > 1) cfg.port = 0;
    if (cfg.showClock > 1) cfg.showClock = 0;
    cfg.demo = 0;   // DEMO không lưu lại giữa các lần bật máy
  }

  // ---- dữ liệu vào ----
  void feed(const Data& d) {
    data_ = d;
    if (!isnan(d.tpsRaw) && fabsf(cfg.tpsV1 - cfg.tpsV0) > 0.05f) {
      float p = (d.tpsRaw - cfg.tpsV0) / (cfg.tpsV1 - cfg.tpsV0) * 100.0f;
      data_.v[M_TPS] = p < 0 ? 0 : (p > 100 ? 100 : p);
      data_.valid[M_TPS] = true;
    }
  }

  // thông tin phiên ECU (gọi mỗi vòng cùng với feed); không đổi thì không vẽ lại
  void feedLink(const LinkInfo& l) {
    link_ = l;
    // vừa bấm BẮT ĐẦU: dò xong thì tự sang màn hình số liệu; thất bại hoặc không nhận dạng được bố cục thì ở lại trang Kết nối để đọc lý do
    if (autoDash_ && page_ == P_LINK && l.present) {
      if (l.state == LS_CONNECTED && l.verdict != LV_NONE) { autoDash_ = false; sp_ = 0; gotoPage(P_DASH); }
      else if (l.state == LS_CONNECTED || l.state == LS_FAILED) autoDash_ = false;
    }
  }
  // thông tin liên lạc của thiết bị (gọi vài lần mỗi giây) và các việc người dùng yêu cầu ở trang Thiết bị và kết nối
  void feedNet(const NetInfo& n) { net_ = n; }
  const NetInfo& netInfo() const { return net_; }
  bool takeNetApply(NetEdit& out) {
    if (!netApplyPending_) return false;
    netApplyPending_ = false;
    out = netOut_;
    return true;
  }
  bool takeNetNewKey() { bool r = netNewKeyPending_; netNewKeyPending_ = false; return r; }
  // trang Lưu trữ: .ino đưa bản chụp vào (vài lần mỗi giây) và lấy yêu cầu người dùng ra
  void feedStore(const StoreView& v) { stv_ = v; }
  bool takeStoreReq(StoreReq& out) {
    if (!stPending_) return false;
    stPending_ = false;
    out = stReq_;
    return true;
  }
  const LinkInfo& linkInfo() const { return link_; }
  // yêu cầu người dùng bấm ở trang Kết nối ECU (hàng đợi nhỏ; LR_NONE nếu trống)
  LinkReq takeLinkRequest() {
    if (nlreq_ == 0) return LR_NONE;
    LinkReq r = (LinkReq)lreq_[0];
    for (int i = 1; i < nlreq_; i++) lreq_[i - 1] = lreq_[i];
    nlreq_--;
    return r;
  }
  void setLinkToast(Toast t) {
    toast_ = t;
    toastUntil_ = nowMs_ + 2500;
    if (page_ == P_LINK) needFull_ = true;
  }

  // ---- cờ cho file .ino ----
  bool takeBrightnessChanged() { bool r = brightDirty_; brightDirty_ = false; return r; }
  bool takeRotChanged() { bool r = rotDirty_; rotDirty_ = false; return r; }   // đổi chiều màn hình: .ino đặt lại rotation + hiệu chuẩn
  int settingsCat() const { return cat_; }
  // ---- chiều màn hình: ngang 480x320 hoặc dọc 320x480. Trang chưa có bản dọc tự chuyển sang ngang (xem pagePortrait) ----
  int curW() const { return portrait_ ? PW : SCR_W; }
  int curH() const { return portrait_ ? PH : SCR_H; }
  bool isPortrait() const { return portrait_; }
  // rotation của LovyanGFX: 0/2 = dọc (hướng gốc của tấm cảm ứng), 1/3 = ngang
  int lcdRotation() const { return portrait_ ? (cfg.rot ? 2 : 0) : (cfg.rot ? 3 : 1); }
  // lúc mở máy (trước begin): màn chào theo cấu hình
  void initOrient() { portrait_ = cfg.port != 0; orientApplied_ = portrait_; }
  // .ino gọi mỗi vòng, trước khi vẽ: true = chiều đã đổi, cần đặt lại rotation + bộ đệm hình rồi vẽ lại cả trang
  bool syncOrient() {
    if (portrait_ == orientApplied_) return false;
    orientApplied_ = portrait_;
    needFull_ = true;
    return true;
  }
  void feedWallClock(int minuteOfDay, int sec) { setWallClock(minuteOfDay, sec); }   // giờ thật từ mạng (SNTP) do .ino đưa vào
  bool takeCalibrateRequest() { bool r = wantCalib_; wantCalib_ = false; return r; }
  bool takeDemoChanged() { bool r = demoDirty_; demoDirty_ = false; return r; }
  // true nếu cấu hình đã đổi và yên ổn >1 s → nên lưu
  bool takeSaveRequest(uint32_t now) {
    if (cfgDirty_ && now - cfgChangeMs_ > 1000) { cfgDirty_ = false; return true; }
    return false;
  }
  void forceFull() { needFull_ = true; }
  Page page() const { return page_; }

  // ---- nhịp thời gian (mỗi vòng loop) ----
  void tick(uint32_t now) {
    nowMs_ = now;
    if (now - lastSample_ >= 1000) {
      lastSample_ += 1000;
      if (now - lastSample_ > 2000) lastSample_ = now;
      for (int m = 0; m < M_COUNT; m++) {
        hist_[m][histHead_] = data_.valid[m] ? data_.v[m] : NAN;
      }
      histHead_ = (histHead_ + 1) % HIST;
      if (histN_ < HIST) histN_++;
      sampleSeq_++;
    }
    if (page_ == P_NET && netTab_ == NT_STORE && stv_.present && now - stQueryAt_ >= 3000) stQuery(SQ_QUERY);   // làm tươi định kỳ
    if (page_ == P_SPLASH && now - splashAt_ >= SPLASH_MS) { sp_ = 0; gotoPage(P_HOME); }
    if (page_ != P_HOME || termsOk()) sheetLatch_ = false;
    else if (!sheetLatch_ && now - homeEnterMs_ >= 700) sheetLatch_ = true;
    if (!nudgeEligible()) nudgeLatch_ = false;
    else if (!nudgeLatch_ && now - homeIdleMs_ >= 3000) nudgeLatch_ = true;
    if (msgUntil_ && now > msgUntil_) { msgUntil_ = 0; if (page_ == P_SET) needFull_ = true; }
    if (toastUntil_ && now > toastUntil_) { toastUntil_ = 0; toast_ = TOAST_NONE; if (page_ == P_LINK) needFull_ = true; }
  }

  // ---- cảm ứng: gọi mỗi vòng loop ----
  void touch(bool down, int x, int y, uint32_t now) {
    nowMs_ = now;
    if (page_ == P_SPLASH) {   // chạm để bỏ qua màn chào
      if (down && !prevDown_) { sp_ = 0; gotoPage(P_HOME); }
      prevDown_ = down;
      return;
    }
    if (down && !prevDown_) {  // vừa chạm
      homeIdleMs_ = now;
      pressPage_ = page_;
      Hit* h = findHit(x, y);
      phv_ = (h != nullptr);
      if (h) ph_ = *h;
      pressSlot_ = -1;
      if (page_ == P_DASH) {
        if (phv_) pressSlot_ = (ph_.act == A_SETTINGS) ? -2 : (ph_.act == A_LINK ? -3 : ph_.arg);
      } else if (page_ != P_DETAIL && !rebooting_ && phv_) {
        act(ph_, x, now);
        if (isRepeat(ph_.act)) repeatAt_ = now + 420;
      }
    } else if (down && prevDown_) {  // đang giữ
      if (page_ == P_DASH) {
        if (phv_ && !ph_.r.contains(x, y)) { phv_ = false; pressSlot_ = -1; }
      } else if (page_ != P_DETAIL && !rebooting_ && phv_) {
        if (ph_.act == A_BRIGHT) act(ph_, x, now);
        else if (isRepeat(ph_.act) && now >= repeatAt_) { act(ph_, x, now); repeatAt_ = now + 110; }
      }
    } else if (!down && prevDown_) {  // vừa nhả
      if (pressPage_ == page_) {
        if (page_ == P_DASH && phv_ && ph_.r.contains(x, y)) act(ph_, x, now);
        else if (page_ == P_DETAIL) gotoPage(P_DASH);
      }
      phv_ = false;
      pressSlot_ = -1;
    }
    prevDown_ = down;
  }

  // ---- vẽ những gì đã thay đổi; sau đó đọc dirty() để đẩy ra panel ----
  void render() {
    if (!g_) return;
    nd_ = 0;
    if (col::isLight != (cfg.light != 0)) { col::apply(cfg.light != 0); needFull_ = true; }   // đổi giao diện sáng/tối
    if (rebooting_) {   // đã bấm Áp dụng: màn hình đứng yên tới khi thiết bị khởi động lại
      if (needFull_) { needFull_ = false; drawReboot(); addDirty({0, 0, (int16_t)curW(), (int16_t)curH()}); }
      return;
    }
    if (needFull_) {
      needFull_ = false;
      switch (page_) {
        case P_DASH: drawDashboardAll(); break;
        case P_SET: drawSettings(); break;
        case P_DETAIL: drawDetail(); break;
        case P_LINK: drawLink(); break;
        case P_HOME: drawHome(); break;
        case P_VEH: drawVehicle(); break;
        case P_NET: drawNet(); break;
        case P_KEYS: drawKeys(); break;
        case P_TERMS: drawTerms(); break;
        case P_CONSENT: drawConsent(); break;
        case P_SPLASH: drawSplash(); break;
      }
      netDrawnSig_ = netSig();
      stDrawnSig_ = stSig();
      homeSig_ = homeSig();
      addDirty({0, 0, (int16_t)curW(), (int16_t)curH()});
      lastDetailSeq_ = sampleSeq_;
      lastRenderMs_ = nowMs_;
      return;
    }
    if (page_ == P_SPLASH) { renderSplash(); return; }
    if (page_ == P_DASH) {
      renderDashboardParts();
    } else if (nowMs_ - lastRenderMs_ >= 120) {
      // Trang chi tiết / cảm biến cần cập nhật số liệu sống
      bool live = false;
      if (page_ == P_DETAIL) live = (sampleSeq_ != lastDetailSeq_) || detailTxtChanged();
      if (page_ == P_SET && cat_ == C_SENSOR) live = sensorTxtChanged();
      if (page_ == P_SET && cat_ == C_GENERAL) live = (clkSig() != clkSigDrawn_);
      if (page_ == P_LINK && nowMs_ - lastRenderMs_ >= 250) live = (memcmp(&link_, &linkDrawn_, sizeof link_) != 0);
      if (page_ == P_HOME) live = (homeSig() != homeSig_);
      if (page_ == P_NET) live = (netSig() != netDrawnSig_) || (netTab_ == NT_STORE && stSig() != stDrawnSig_);
      if (live) {
        if (page_ == P_DETAIL) drawDetail();
        else if (page_ == P_LINK) drawLink();
        else if (page_ == P_HOME) drawHome();
        else if (page_ == P_NET) drawNet();
        else drawSettings();
        netDrawnSig_ = netSig();
        stDrawnSig_ = stSig();
        homeSig_ = homeSig();
        addDirty({0, 0, (int16_t)curW(), (int16_t)curH()});
        lastDetailSeq_ = sampleSeq_;
        lastRenderMs_ = nowMs_;
      }
    }
  }

  int dirtyCount() const { return nd_; }
  Rect dirty(int i) const { return dirty_[i]; }

 private:
  // ---- hằng ----
  static constexpr int HIST = 60;
  static constexpr uint16_t RPM_MAX_LIST[4] = {8000, 9000, 10000, 12000};
  enum Act : uint8_t {
    A_NONE, A_SETTINGS, A_BACK, A_DETAIL, A_CAT, A_BRIGHT, A_DEMO, A_TEMPU, A_SPEEDU, A_SHOWCLK,
    A_CALIB, A_SLOT, A_AL_SEL, A_AL_ADJ, A_AL_TOGGLE, A_AL_RESET, A_RPMMAX, A_REDLINE, A_TPS0, A_TPS1,
    A_LINK, A_LTAB, A_LCONNECT, A_LCANCEL, A_LREAD, A_LCAL, A_LLOGSAVE, A_LLOGDUMP, A_YEAR, A_TECH, A_SRC,
    A_START, A_DEMOGO, A_VEH_OPEN, A_VEH_AUTO, A_VEH_MODEL, A_VEH_YEAR, A_NET_OPEN, A_NTAB, A_N_BLE, A_N_WIFI, A_N_USB,
    A_N_DEV, A_N_APPLY, A_N_REVERT, A_N_NEWKEY, A_WF_SSID, A_WF_PASS, A_KEY, A_KEY_BS, A_KEY_SHIFT, A_KEY_SYM, A_KEY_OK,
    A_KEY_SHOW, A_LDISC, A_LSHOW, A_LHOME,
    A_ST_OPEN, A_ST_BACK, A_ST_PG, A_ST_PIN, A_ST_DEL, A_ST_DELVEH, A_ST_FMT, A_ST_SIM, A_ST_YES, A_ST_NO,
    A_TERMS_OPEN, A_TERMS_PG, A_TERMS_OK, A_NUDGE_GO, A_NUDGE_LATER, A_CONSENT_TICK, A_CONSENT_GO, A_CONSENT_LATER,
    A_THEME, A_RESET_ASK, A_RESET_YES, A_RESET_NO, A_SHEET_READ, A_CONSENT_MORE, A_CONSENT_MORE_OK,
    A_ROT, A_PORT
  };
  struct Hit {
    Rect r;
    uint8_t act;
    int16_t arg;
  };
  static bool isRepeat(uint8_t a) { return a == A_AL_ADJ || a == A_REDLINE || a == A_KEY_BS; }

  // ---- trạng thái ----
  lgfx::LovyanGFX* g_ = nullptr;
  Data data_;
  Page page_ = P_DASH;
  int8_t cat_ = -1;  // -1 = lưới Cài đặt; 0.. = trang của một nhóm
  uint8_t detailMetric_ = M_RPM;
  uint8_t alMetric_ = M_ECT;
  bool needFull_ = true;
  bool portrait_ = false, orientApplied_ = false;
  uint32_t nowMs_ = 0, clockBase_ = 0, lastRenderMs_ = 0, lastSample_ = 0, cfgChangeMs_ = 0;
  uint32_t repeatAt_ = 0, msgUntil_ = 0;
  bool cfgDirty_ = false, brightDirty_ = false, wantCalib_ = false, demoDirty_ = false, rotDirty_ = false;
  bool prevDown_ = false;
  Page pressPage_ = P_DASH;
  Hit ph_ = {{0, 0, 0, 0}, 0, 0};
  bool phv_ = false;
  // thanh nhắc WiFi: đủ điều kiện = ở màn hình mở đầu, đã đồng ý điều khoản, chưa bấm Để sau, chưa vào WiFi, không đang dò/nối ECU.
  // Hiện ra sau khi nhàn rỗi >= 3 giây; đã hiện thì giữ nguyên (chạm màn hình không làm nó biến mất) cho tới khi hết đủ điều kiện.
  bool nudgeEligible() const {
    if (page_ != P_HOME || !termsOk() || nudgeOff_ || !net_.present || net_.wifiState == NWS_OK) return false;
    return !(link_.present && (link_.state == LS_CONNECTED || link_.state == LS_PROBING));
  }
  bool nudgeVisible() const { return nudgeLatch_; }
  bool sheetVisible() const { return sheetLatch_; }
  bool nudgeLatch_ = false;
  int pressSlot_ = -1;
  uint8_t msgWhich_ = 0;
  LinkInfo link_, linkDrawn_;
  LinkTab ltab_ = LT_OVER;
  uint8_t lreq_[4];
  int nlreq_ = 0;
  Toast toast_ = TOAST_NONE;
  uint32_t toastUntil_ = 0;
  // điều hướng nhiều tầng (Mở đầu → Cài đặt → Thiết bị → Bàn phím ...): Quay lại về đúng trang trước
  Page stack_[5];
  uint8_t sp_ = 0;
  bool autoDash_ = false, rebooting_ = false, netApplyPending_ = false, netNewKeyPending_ = false, pairConfirm_ = false;
  NetInfo net_;
  NetEdit netOut_;
  uint8_t netTab_ = NT_LINKS;
  uint8_t termsPg_ = 0;           // trang Điều khoản (0..2)
  uint8_t termsSeen_ = 0;         // trang xa nhất đã xem (lần đầu: phải xem tới trang cuối mới bấm đồng ý được)
  bool termsFirst_ = false;       // đang ở màn hình điều khoản lần mở máy đầu (không có nút Quay lại)
  bool nudgeOff_ = false;         // đã bấm "Để sau": không nhắc WiFi nữa cho tới lần khởi động sau
  bool consentTick_ = false, resetAsk_ = false, factoryPending_ = false, consentMore_ = false;
  bool sheetLatch_ = false;       // hộp nhắc điều khoản đã nổi lên trên màn hình mở đầu
  static constexpr uint32_t SPLASH_MS = 2800;   // màn chào MOTRIX: thanh tiến trình chạy ~2,3 giây rồi giữ một nhịp
  uint32_t splashAt_ = 0, splashFrameAt_ = 0, homeEnterMs_ = 0;
  bool splashDone_ = false;
  uint32_t applyAt_ = 0;          // lúc bấm Áp dụng (áp dụng ngay, không khởi động lại): chờ trạng thái thật cập nhật rồi mới tính "đã đổi"
  uint32_t homeIdleMs_ = 0;       // lần chạm cuối / lúc vào màn hình mở đầu (nhắc WiFi chỉ hiện sau khi nhàn rỗi 3 giây)
  // trang Lưu trữ
  StoreView stv_;
  StoreReq stReq_;
  bool stPending_ = false;
  uint16_t stVehSkip_ = 0, stSesSkip_ = 0;
  char stVid_[8] = "";            // xe đang mở ("" = đang ở danh sách xe)
  char stVidName_[24] = "";
  uint8_t stConfirm_ = 0;         // 0 không, 1 xóa phiên, 2 xóa xe, 3 xóa sạch (lần 1), 4 xóa sạch (lần 2)
  uint32_t stConfSeq_ = 0, stQueryAt_ = 0, stDrawnSig_ = 0;
  uint32_t netDrawnSig_ = 0, homeSig_ = 0;
  // bản nháp cấu hình liên lạc (chỉ áp dụng khi bấm "Áp dụng và khởi động lại")
  int8_t dBle_ = 0, dWifi_ = 0, dUsb_ = 0, dDev_ = 0;
  bool dSsidSet_ = false, dPassSet_ = false;
  char dSsid_[33] = "", dPass_[65] = "";
  // bàn phím trên màn hình
  char kb_[66] = "";
  uint8_t kbTarget_ = 0, kbLayer_ = 0;   // 0 = tên WiFi, 1 = mật khẩu; lớp 0 thường / 1 hoa / 2 ký hiệu
  bool kbShow_ = false;

  Hit hits_[64];
  int nh_ = 0;
  Rect dirty_[16];
  int nd_ = 0;

  float hist_[M_COUNT][HIST];
  int histHead_ = 0, histN_ = 0;
  uint32_t sampleSeq_ = 0, lastDetailSeq_ = 0;

  // bộ nhớ đệm "lần vẽ trước" để chỉ vẽ lại khi có đổi
  char lastCard_[NSLOT][40];
  uint8_t cardInit_ = 0;
  char lastGauge_[24] = "";
  char lastHeader_[40] = "";
  char lastDetail_[40] = "";
  char lastSensor_[40] = "";

  // ---- tiện ích chung ----
  void markCfg() { cfgDirty_ = true; cfgChangeMs_ = nowMs_; }
  void addDirty(Rect r) {
    if (nd_ < 16) dirty_[nd_++] = r;
    else dirty_[15] = {0, 0, (int16_t)curW(), (int16_t)curH()};
  }
  void addHit(Rect r, Act a, int arg = 0) {
    if (nh_ < 64) hits_[nh_++] = {r, (uint8_t)a, (int16_t)arg};
  }
  // Cảm ứng điện trở lệch vài điểm ảnh: chạm trúng nút thì lấy nút đó (nút thêm sau, nằm trên, được ưu tiên);
  // chạm hụt ra ngoài mọi nút thì lấy nút gần nhất trong vòng HIT_SLOP điểm ảnh (nút nhỏ không còn "đứng im" khi bấm sát mép).
  static constexpr int HIT_SLOP = 10;
  Rect grow(Rect r, int dx, int dy) const {
    int x0 = r.x - dx, y0 = r.y - dy, x1 = r.x + r.w + dx, y1 = r.y + r.h + dy;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > curW()) x1 = curW();
    if (y1 > curH()) y1 = curH();
    return {(int16_t)x0, (int16_t)y0, (int16_t)(x1 - x0), (int16_t)(y1 - y0)};
  }
  Hit* findHit(int x, int y) {
    for (int i = nh_ - 1; i >= 0; i--)
      if (hits_[i].r.contains(x, y)) return &hits_[i];
    int best = -1, bestD = 0x7fffffff;
    for (int i = nh_ - 1; i >= 0; i--) {
      const Rect& r = hits_[i].r;
      int dx = x < r.x ? r.x - x : (x >= r.x + r.w ? x - (r.x + r.w - 1) : 0);
      int dy = y < r.y ? r.y - y : (y >= r.y + r.h ? y - (r.y + r.h - 1) : 0);
      if (dx > HIT_SLOP || dy > HIT_SLOP) continue;
      int d = dx * dx + dy * dy;
      if (d < bestD) { bestD = d; best = i; }
    }
    return best >= 0 ? &hits_[best] : nullptr;
  }
  // trang có bản dọc: Mở đầu (sau khi đã đồng ý điều khoản), Số liệu, Chi tiết, Cài đặt, màn chào. Còn lại (kết nối, bàn phím, điều khoản...) vẽ ngang.
  bool pagePortrait() const {
    return cfg.port != 0;   // mọi trang đều có bản dọc
  }
  void updatePortrait() { portrait_ = pagePortrait(); }
  void navTo(Page p) {
    if (sp_ < 5) stack_[sp_++] = page_;
    gotoPage(p);
  }
  void navBack() {
    Page p = sp_ ? stack_[--sp_] : P_DASH;
    gotoPage(p);
  }
  void gotoPage(Page p) {
    page_ = p;
    updatePortrait();
    needFull_ = true;
    nh_ = 0;
    resetAsk_ = false;
    nudgeLatch_ = false;
    sheetLatch_ = false;
    if (p == P_HOME) { homeIdleMs_ = nowMs_; homeEnterMs_ = nowMs_; }
    cardInit_ = 0;
    lastGauge_[0] = 0;
    lastHeader_[0] = 0;
    lastDetail_[0] = 0;
    lastSensor_[0] = 0;
    if (p == P_DASH) buildDashHits();
  }

  // ---- đổi đơn vị khi hiển thị ----
  float toDisp(Metric m, float v) const {
    if ((m == M_ECT || m == M_IAT) && cfg.fahrenheit) return v * 1.8f + 32.0f;
    if (m == M_SPEED && cfg.mph) return v * 0.621371f;
    return v;
  }
  uint16_t unitLabel(Metric m) const {
    if ((m == M_ECT || m == M_IAT) && cfg.fahrenheit) return assets::L_UNIT_F;
    if (m == M_SPEED && cfg.mph) return assets::L_UNIT_MPH;
    return assets::METRIC_UNIT[m];
  }
  void fmt(Metric m, float v, bool ok, char* out, size_t n) const {
    if (!ok || isnan(v)) { snprintf(out, n, "--"); return; }
    float d = toDisp(m, v);
    int dec = INFO[m].dec;
    if (m == M_RPM) d = floorf(d / 10.0f + 0.5f) * 10.0f;  // làm tròn 10 rpm cho đỡ nhấp nháy
    snprintf(out, n, "%.*f", dec, d);
    if (strcmp(out, "-0") == 0) snprintf(out, n, "0");
    if (strcmp(out, "-0.0") == 0) snprintf(out, n, "0.0");
  }
  uint32_t levelColor(uint8_t lv) const { return lv >= 2 ? col::BAD : (lv == 1 ? col::WARN : col::ACCENT); }
  uint32_t valueColor(Metric m, uint8_t lv, bool ok) const {
    if (!ok) return col::DIM;
    if (m == M_DTC && lv == 0) return col::GOOD;
    return lv >= 2 ? col::BAD : (lv == 1 ? col::WARN : col::TEXT);
  }
  // Giờ: lấy từ mạng (SNTP) khi WiFi nhà đã vào; .ino gọi setWallClock mỗi nửa giây khi đã có giờ thật.
  // Chưa có giờ thật thì clockMinutes() vẫn chạy từ cfg.clockMin (chỉ dùng để ghi mốc đồng ý điều khoản), nhưng KHÔNG hiện lên màn hình.
  uint32_t clkSigDrawn_ = 0;
  uint32_t clkSig() const { return (net_.wifiState == NWS_OK ? 1u : 0u) + (wallMin_ >= 0 ? 2u : 0u) + (cfg.showClock ? 4u : 0u); }
  int wallMin_ = -1;
  uint32_t wallBase_ = 0;
  void setWallClock(int minuteOfDay, int sec) { wallMin_ = minuteOfDay % 1440; wallBase_ = nowMs_ - (uint32_t)sec * 1000UL; }
  bool clockShown() const { return cfg.showClock && wallMin_ >= 0; }
  int clockMinutes() const {
    if (wallMin_ >= 0) return (int)((wallMin_ + (nowMs_ - wallBase_) / 60000UL) % 1440UL);
    return (int)((cfg.clockMin + (nowMs_ - clockBase_) / 60000UL) % 1440UL);
  }
  void drawClockR(int rx, int y, uint32_t fg) {
    if (!clockShown()) return;
    char t[8];
    int cm = clockMinutes();
    snprintf(t, sizeof t, "%02d:%02d", cm / 60, cm % 60);
    draw::numR(g_, assets::NUM_S, t, rx, y, fg, col::BG);
  }
  // chip trạng thái ở thanh trên: nằm sát logo để chữ MOTRIX nằm giữa màn hình
  Rect chipRect() const { return portrait_ ? Rect{8, 40, 116, 26} : Rect{68, 5, 116, 26}; }
  Rect chipHit() const { return portrait_ ? Rect{6, 37, 122, 32} : Rect{66, 2, 122, 32}; }

  // ==================================================================================================
  //  DASHBOARD
  // ==================================================================================================
  Rect slotRect(int i) const {
    if (portrait_) {   // 2 cột x 3 hàng + hàng cuối một ô rộng; thẻ thấp 56 px (kiểu thẻ nhỏ)
      static const Rect P[NSLOT] = {{8, 232, 150, 56}, {162, 232, 150, 56}, {8, 294, 150, 56}, {162, 294, 150, 56},
                                    {8, 356, 150, 56}, {162, 356, 150, 56}, {8, 418, 304, 56}};
      return P[i];
    }
    static const Rect R[NSLOT] = {{6, 40, 118, 100},  {6, 144, 118, 100},  {356, 40, 118, 100},
                                  {356, 144, 118, 100}, {6, 250, 152, 64}, {162, 250, 156, 64},
                                  {322, 250, 152, 64}};
    return R[i];
  }
  Rect gaugeRect() const { return portrait_ ? Rect{56, 66, 208, 164} : Rect{128, 40, 224, 204}; }
  Rect gearRect() const { return portrait_ ? Rect{274, 3, 38, 29} : Rect{436, 3, 38, 29}; }
  Rect headerRect() const { return portrait_ ? Rect{0, 0, (int16_t)PW, 66} : Rect{0, 0, (int16_t)SCR_W, 36}; }

  void buildDashHits() {
    nh_ = 0;
    addHit(grow(gearRect(), 8, 6), A_SETTINGS);
    addHit(chipHit(), A_LINK);
    for (int i = 0; i < NSLOT; i++) addHit(slotRect(i), A_DETAIL, i);
    addHit(gaugeRect(), A_DETAIL, NSLOT);  // NSLOT = đồng hồ vòng tua
  }

  void drawDashboardAll() {
    g_->fillScreen(col::BG);
    cardInit_ = 0;
    lastGauge_[0] = 0;
    lastHeader_[0] = 0;
    drawHeaderDash();
    for (int i = 0; i < NSLOT; i++) drawCard(i);
    drawGauge();
  }

  void renderDashboardParts() {
    // header
    char key[40];
    int cm = clockShown() ? clockMinutes() : -1;
    uint8_t chip = chipState();
    snprintf(key, sizeof key, "%d:%d:%d", cm, chip, pressSlot_ <= -2 ? pressSlot_ : 0);
    if (strcmp(key, lastHeader_) != 0) {
      strcpy(lastHeader_, key);
      drawHeaderDash();
      addDirty(headerRect());
    }
    // thẻ
    for (int i = 0; i < NSLOT; i++) {
      Metric m = (Metric)cfg.slot[i];
      char t[12];
      fmt(m, data_.v[m], data_.valid[m], t, sizeof t);
      char k[40];
      snprintf(k, sizeof k, "%s|%d|%d|%d|%d|%d|%d", t, levelOf(cfg, m, data_.v[m]), data_.valid[m],
               pressSlot_ == i, m, cfg.fahrenheit * 2 + cfg.mph, data_.valid[m] && data_.candidate[m]);
      if (!(cardInit_ & (1u << i)) || strcmp(k, lastCard_[i]) != 0) {
        strncpy(lastCard_[i], k, sizeof lastCard_[i]);
        lastCard_[i][sizeof lastCard_[i] - 1] = 0;
        cardInit_ |= (1u << i);
        drawCard(i);
        addDirty(slotRect(i));
      }
    }
    // đồng hồ
    char gk[24];
    float rpm = data_.v[M_RPM];
    snprintf(gk, sizeof gk, "%d|%d|%d|%d", (int)(rpm / 25.0f), data_.valid[M_RPM], pressSlot_ == NSLOT,
             cfg.rpmMax * 10 + cfg.rpmRed);
    if (strcmp(gk, lastGauge_) != 0) {
      strcpy(lastGauge_, gk);
      drawGauge();
      addDirty(gaugeRect());
    }
  }

  // 0 = chưa có ECU, 1 = ECU kết nối, 2 = DEMO, 3 = cảnh báo, 4 = báo động, 5 = đang dò, 6 = kết nối nhưng số liệu còn là ứng viên
  uint8_t chipState() const {
    uint8_t worst = 0;
    for (int m = 0; m < M_COUNT; m++) {
      if (!data_.valid[m]) continue;
      uint8_t lv = levelOf(cfg, (Metric)m, data_.v[m]);
      if (lv > worst) worst = lv;
    }
    if (worst == 2) return 4;
    if (worst == 1) return 3;
    if (cfg.demo || (link_.present && link_.simulated)) return 2;   // dữ liệu mô phỏng (DEMO hoặc ECU giả trong chip) → luôn chip DEMO
    if (link_.present && link_.state == LS_PROBING) return 5;
    if (data_.connected) {
      for (int m = 0; m < M_COUNT; m++)
        if (data_.valid[m] && data_.candidate[m]) return 6;  // có số liệu chưa được xác nhận trên xe
      return 1;
    }
    return 0;
  }

  // chấm trạng thái + chữ (không dùng viên thuốc)
  void drawStatus(uint8_t st, int x, int cy) {
    using namespace draw;
    struct C { uint16_t lbl; uint32_t dot, txt; };
    const C T[7] = {{assets::L_ST_LOST, col::DIM, col::MUTED},
                           {assets::L_ST_OK, col::GOOD, col::TEXT},
                           {assets::L_ST_DEMO, col::WARN, col::WARN},
                           {assets::L_ST_WARN, col::WARN, col::WARN},
                           {assets::L_ST_ALARM, col::BAD, col::BAD},
                           {assets::L_ST_PROBE, col::WARN, col::WARN},
                           {assets::L_ST_CAND, col::WARN, col::TEXT}};
    const C& c = T[st];
    const assets::Mask& m = label(c.lbl);
    g_->fillCircle(x + 3, cy, 3, c.dot);
    mask(g_, m, x + 12, cy - m.h / 2, c.txt, col::BG);
  }

  void drawBackBtn() {
    using namespace draw;
    Rect r = {6, 2, 106, 31};
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::CARD);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, 10, col::BORDER);
    iconAt(g_, assets::I_BACK, r.x + 9, r.y + (r.h - 20) / 2, col::TEXT, col::CARD);
    labelAt(g_, assets::L_SET_BACK, r.x + 37, r.y + (r.h - label(assets::L_SET_BACK).h) / 2, col::TEXT, col::CARD);
  }

  void drawHeaderDash() {
    using namespace draw;
    if (portrait_) { drawHeaderDashP(); return; }
    g_->fillRect(0, 0, SCR_W, 36, col::BG);
    { const uint32_t lc[4] = {col::TEXT, col::ACCENT, col::SIL, col::MUTED}; draw::cimg(g_, brand::MARK_SMALL, 10, 7, lc, col::BG); }   // logo M
    {
      bool pr = (pressSlot_ == -3);
      Rect cr = chipRect();
      g_->fillRoundRect(cr.x, cr.y, cr.w, cr.h, 11, pr ? col::CARD_PRESS : col::BG);
      g_->drawRoundRect(cr.x, cr.y, cr.w, cr.h, 11, col::BORDER);
    }
    drawStatus(chipState(), 77, 18);
    { const uint32_t lc[4] = {col::TEXT, col::ACCENT, col::SIL, col::MUTED}; draw::cimg(g_, brand::WORD_SMALL, 240 - brand::WORD_SMALL.w / 2, 12, lc, col::BG); }
    drawClockR(424, 10, col::TEXT);
    Rect gr = gearRect();
    uint32_t bg = (pressSlot_ == -2) ? col::CARD_PRESS : col::CARD;
    g_->fillRoundRect(gr.x, gr.y, gr.w, gr.h, 10, bg);
    g_->drawRoundRect(gr.x, gr.y, gr.w, gr.h, 10, col::BORDER);
    iconAt(g_, assets::I_GEAR, gr.x + (gr.w - 20) / 2, gr.y + 4, col::MUTED, bg);
    g_->drawFastHLine(0, 35, SCR_W, col::BORDER);
  }

  void segBar(int x, int y, int w, int n, float f01, uint32_t on) {
    const int gap = 2;
    int sw = (w - (n - 1) * gap) / n;
    int lit = (int)(f01 * n + 0.5f);
    for (int k = 0; k < n; k++) g_->fillRect(x + k * (sw + gap), y, sw, 6, k < lit ? on : col::TRACK);
  }

  void drawCard(int i) {
    using namespace draw;
    if (portrait_) { drawCardP(i); return; }
    Metric m = (Metric)cfg.slot[i];
    Rect r = slotRect(i);
    bool ok = data_.valid[m];
    uint8_t lv = ok ? levelOf(cfg, m, data_.v[m]) : 0;
    bool pressed = (pressSlot_ == i);
    uint32_t bg = pressed ? col::CARD_PRESS : col::CARD;
    uint32_t border = lv >= 2 ? col::BAD : (lv == 1 ? col::WARN : col::BORDER);
    g_->fillRect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, col::BG);
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 11, bg);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, 11, border);
    if (lv == 0 && !pressed) g_->drawFastHLine(r.x + 6, r.y + 1, r.w - 12, col::CARD_TOP);  // viền sáng phía trên
    if (ok && data_.candidate[m]) g_->fillCircle(r.x + r.w - 6, r.y + 6, 3, col::WARN);  // chấm vàng = số liệu ứng viên, chưa xác nhận trên xe

    char t[12];
    fmt(m, data_.v[m], ok, t, sizeof t);
    uint32_t vc = valueColor(m, lv, ok);
    const assets::Mask& unit = label(unitLabel(m));
    bool big = (i < 4);
    const assets::NumFont* f = &assets::NUM_M;

    if (big) {
      labelAt(g_, assets::METRIC_CARD2[m], r.x + 10, r.y + 9, col::MUTED, bg);
      iconAt(g_, assets::METRIC_ICON[m], r.x + r.w - 28, r.y + 8, col::DIM, bg);
      int avail = r.w - 20 - unit.w - 4;
      if (numWidth(*f, t) > avail) f = &assets::NUM_S;
      int base = r.y + 46 + assets::NUM_M.h;  // đường chân chữ số
      num(g_, *f, t, r.x + 10, base - f->h, vc, bg);
      mask(g_, unit, r.x + 10 + numWidth(*f, t) + 4, base - unit.h, col::MUTED, bg);
      float f01 = ok ? (data_.v[m] - INFO[m].mn) / (INFO[m].mx - INFO[m].mn) : 0.0f;
      f01 = f01 < 0 ? 0 : (f01 > 1 ? 1 : f01);
      segBar(r.x + 10, r.y + 84, r.w - 20, 16, f01, lv >= 2 ? col::BAD : (lv == 1 ? col::WARN : col::SEG_ON));
    } else {
      labelAt(g_, assets::METRIC_CARD1[m], r.x + 10, r.y + 8, col::MUTED, bg);
      iconAt(g_, assets::METRIC_ICON[m], r.x + r.w - 28, r.y + 7, col::DIM, bg);
      int avail = r.w - 20 - unit.w - 4;
      if (numWidth(*f, t) > avail) f = &assets::NUM_S;
      int base = r.y + 30 + assets::NUM_M.h;
      num(g_, *f, t, r.x + 10, base - f->h, vc, bg);
      mask(g_, unit, r.x + 10 + numWidth(*f, t) + 4, base - unit.h, col::MUTED, bg);
    }
  }

  // ---- đồng hồ vòng tua: vòng vạch (segment) khử răng cưa, dựng sẵn danh sách điểm ảnh ----
  struct RingPx { int16_t x, y; uint8_t seg, cov; };
  static constexpr int RING_MAX = 6400;
  int G_CX = 240, G_CY = 134, G_RO = 94, G_RI = 82;   // đổi theo chiều màn hình (buildRing dựng lại khi hình học đổi)
  static constexpr float G_START = 145.0f, G_SWEEP = 250.0f;  // góc bắt đầu và độ quét của vòng (chừa khoảng trống cho hình xe)
  RingPx ring_[RING_MAX];
  int nring_ = 0, ringSegs_ = 0, ringCx_ = 0;

  void buildRing(int nseg) {
    nring_ = 0;
    ringSegs_ = nseg;
    const float per = G_SWEEP / nseg, gap = 1.5f;
    for (int y = G_CY - G_RO - 1; y <= G_CY + G_RO + 1; y++) {
      for (int x = G_CX - G_RO - 1; x <= G_CX + G_RO + 1; x++) {
        float dx = x + 0.5f - G_CX, dy = y + 0.5f - G_CY;
        float r = sqrtf(dx * dx + dy * dy);
        float rc = fminf(fmaxf(r - G_RI + 0.5f, 0.0f), 1.0f) * fminf(fmaxf(G_RO - r + 0.5f, 0.0f), 1.0f);
        if (rc <= 0.0f) continue;
        float phi = atan2f(dy, dx) * 57.29578f - G_START;  // 0° = 3 giờ, chiều kim đồng hồ
        while (phi < 0.0f) phi += 360.0f;
        if (phi >= G_SWEEP) continue;
        int idx = (int)(phi / per);
        if (idx >= nseg) idx = nseg - 1;
        float t = phi - idx * per;
        float d = fminf(t - gap * 0.5f, per - gap * 0.5f - t) * r * 0.0174533f;  // khoảng cách tới mép vạch (px)
        float cov = rc * fminf(fmaxf(d + 0.5f, 0.0f), 1.0f);
        if (cov < 0.03f || nring_ >= RING_MAX) continue;
        ring_[nring_++] = {(int16_t)x, (int16_t)y, (uint8_t)idx, (uint8_t)(cov * 255.0f + 0.5f)};
      }
    }
  }

  void drawGauge() {
    using namespace draw;
    const Rect gr = gaugeRect();
    if (portrait_) { G_CX = 160; G_CY = 164; G_RO = 98; G_RI = 85; }
    else { G_CX = 240; G_CY = 134; G_RO = 94; G_RI = 82; }
    const int cx = G_CX, cy = G_CY;
    bool ok = data_.valid[M_RPM];
    float rpm = ok ? data_.v[M_RPM] : 0;
    int nseg = cfg.rpmMax / 200;
    if (nseg != ringSegs_ || ringCx_ != cx) { buildRing(nseg); ringCx_ = cx; }

    g_->fillRect(gr.x, gr.y, gr.w, gr.h, col::BG);

    // vòng vạch
    float f = rpm / (float)cfg.rpmMax;
    f = f < 0 ? 0 : (f > 1 ? 1 : f);
    int lit = ok ? (int)(f * nseg + 0.5f) : 0;
    int redSeg = (int)((float)cfg.rpmRed / cfg.rpmMax * nseg);
    for (int i = 0; i < nring_; i++) {
      const RingPx& q = ring_[i];
      bool red = q.seg >= redSeg;
      uint32_t c = (q.seg < lit) ? (red ? col::BAD : col::SEG_ON) : (red ? col::RED_ZONE : col::TRACK);
      g_->drawPixel(q.x, q.y, q.cov == 255 ? c : mix888(c, col::BG, q.cov / 255.0f));
    }

    // số mốc (nghìn vòng)
    int kmax = cfg.rpmMax / 1000;
    for (int k = 2; k < kmax; k += 2) {
      float d = (G_START + G_SWEEP * (float)k / kmax) * 0.0174533f;
      char s[4];
      snprintf(s, sizeof s, "%d", k);
      const assets::NumFont& nf = assets::NUM_S;
      numC(g_, nf, s, cx + (int)lroundf((G_RI - 15) * cosf(d)), cy + (int)lroundf((G_RI - 15) * sinf(d)) - nf.h / 2,
           (k * 1000 >= cfg.rpmRed) ? col::BAD : col::DIM, col::BG);
    }

    // số vòng tua + đơn vị
    char t[8];
    fmt(M_RPM, rpm, ok, t, sizeof t);
    const assets::NumFont& nf = assets::NUM_G;
    numC(g_, nf, t, cx, cy - 14, ok ? (rpm >= cfg.rpmRed ? col::BAD : col::TEXT) : col::DIM, col::BG);
    labelC(g_, assets::L_UNIT_RPM, cx, cy + 25, col::MUTED, col::BG);
  }

  // ==================================================================================================
  //  TRANG CHI TIẾT
  // ==================================================================================================
  bool detailTxtChanged() {
    Metric m = (Metric)detailMetric_;
    char t[12], k[40];
    fmt(m, data_.v[m], data_.valid[m], t, sizeof t);
    snprintf(k, sizeof k, "%s|%d", t, levelOf(cfg, m, data_.v[m]));
    if (strcmp(k, lastDetail_) == 0) return false;
    strcpy(lastDetail_, k);
    return true;
  }

  void drawDetail() {
    using namespace draw;
    if (portrait_) { drawDetailP(); return; }
    Metric m = (Metric)detailMetric_;
    bool ok = data_.valid[m];
    uint8_t lv = ok ? levelOf(cfg, m, data_.v[m]) : 0;
    g_->fillScreen(col::BG);
    drawBackBtn();
    labelC(g_, assets::METRIC_TITLE[m], 250, 9, col::TEXT, col::BG);
    g_->drawFastHLine(0, 35, SCR_W, col::BORDER);

    // giá trị lớn
    char t[12];
    fmt(m, data_.v[m], ok, t, sizeof t);
    iconAt(g_, assets::METRIC_ICON[m], 18, 64, col::MUTED, col::BG);
    int tw = numWidth(assets::NUM_L, t);
    num(g_, assets::NUM_L, t, 50, 52, valueColor(m, lv, ok), col::BG);
    const assets::Mask& unit = label(unitLabel(m));
    mask(g_, unit, 50 + tw + 6, 52 + assets::NUM_L.h - unit.h, col::MUTED, col::BG);
    if (ok && data_.candidate[m]) {
      g_->fillCircle(56, 134, 3, col::WARN);
      labelAt(g_, assets::L_CAND_TAG, 66, 128, col::WARN, col::BG);
    }

    // thống kê min/max trong cửa sổ
    float lo = NAN, hi = NAN;
    for (int i = 0; i < histN_; i++) {
      float v = hist_[m][i];
      if (isnan(v)) continue;
      if (isnan(lo) || v < lo) lo = v;
      if (isnan(hi) || v > hi) hi = v;
    }
    char s[12];
    labelAt(g_, assets::L_DET_MAX, 360, 44, col::MUTED, col::BG);
    fmt(m, hi, !isnan(hi), s, sizeof s);
    num(g_, assets::NUM_S, s, 360, 61, col::TEXT, col::BG);
    labelAt(g_, assets::L_DET_MIN, 360, 90, col::MUTED, col::BG);
    fmt(m, lo, !isnan(lo), s, sizeof s);
    num(g_, assets::NUM_S, s, 360, 107, col::TEXT, col::BG);

    drawDetailChart(m, {16, 150, 448, 140}, lo, hi);
    labelC(g_, assets::L_DET_HINT, 240, 298, col::DIM, col::BG);
    nh_ = 0;
    addHit({0, 0, SCR_W, SCR_H}, A_BACK);
  }

  // ==================================================================================================
  //  CÀI ĐẶT
  // ==================================================================================================
  bool sensorTxtChanged() {
    char k[40];
    snprintf(k, sizeof k, "%d|%.2f", data_.connected || cfg.demo, isnan(data_.tpsRaw) ? -1.0f : data_.tpsRaw);
    if (strcmp(k, lastSensor_) == 0) return false;
    strcpy(lastSensor_, k);
    return true;
  }


  void drawSettings() {
    if (portrait_) { drawSettingsP(); return; }
    if (cat_ < 0) drawSettingsHome();
    else switch (cat_) {
      case C_SCREEN: drawCatScreen(); break;
      case C_GENERAL: drawCatGeneral(); break;
      case C_SLOTS: drawCatSlots(); break;
      case C_ALARM: drawCatAlarm(); break;
      case C_GAUGE: drawCatGauge(); break;
      case C_SENSOR: drawCatSensor(); break;
      default: drawSettingsHome(); break;
    }
  }

  // Thanh trên: nút Quay lại (to), tiêu đề, giờ.
  void setHeader(uint16_t title) {
    using namespace draw;
    nh_ = 0;
    g_->fillScreen(col::BG);
    Rect r = {6, 4, 108, 36};
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::CARD);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, 10, col::BORDER);
    iconAt(g_, assets::I_BACK, r.x + 10, r.y + 8, col::TEXT, col::CARD);
    labelAt(g_, assets::L_SET_BACK, r.x + 38, r.y + (r.h - label(assets::L_SET_BACK).h) / 2, col::TEXT, col::CARD);
    addHit({0, 0, 124, 46}, A_BACK);
    const int W = curW();
    labelC(g_, title, portrait_ ? 196 : 250, (44 - label(title).h) / 2, col::TEXT, col::BG);
    drawClockR(W - 8, 12, col::MUTED);
    g_->drawFastHLine(0, 44, W, col::BORDER);
  }

  void drawSettingsHome() {
    using namespace draw;
    setHeader(assets::L_SET_TITLE);
    static const uint16_t TT[C_COUNT] = {assets::L_CAT_SCREEN, assets::L_CAT_GENERAL, assets::L_CAT_SLOTS, assets::L_CAT_ALARM,
                                         assets::L_CAT_GAUGE, assets::L_CAT_SENSOR, assets::L_CAT_NET, assets::L_CAT_INFO};
    static const uint16_t TS[C_COUNT] = {assets::L_CAT_SCREEN_S, assets::L_CAT_GENERAL_S, assets::L_CAT_SLOTS_S, assets::L_CAT_ALARM_S,
                                         assets::L_CAT_GAUGE_S, assets::L_CAT_SENSOR_S, assets::L_CAT_NET_S, assets::L_CAT_INFO_S};
    static const uint8_t IC[C_COUNT] = {assets::I_EYE, assets::I_GEAR, assets::I_BARS, assets::I_WARN,
                                        assets::I_SPEED, assets::I_THROTTLE, assets::I_WIFI, assets::I_INFO};
    for (int i = 0; i < C_COUNT; i++) {
      Rect r = {(int16_t)(8 + (i % 2) * 236), (int16_t)(52 + (i / 2) * 64), 228, 58};
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 12, col::CARD);
      g_->drawRoundRect(r.x, r.y, r.w, r.h, 12, col::BORDER);
      iconAt(g_, IC[i], r.x + 14, r.y + (r.h - 20) / 2, col::ACCENT, col::CARD);
      labelAt(g_, TT[i], r.x + 46, r.y + 8, col::TEXT, col::CARD);
      labelAt(g_, TS[i], r.x + 46, r.y + 34, col::MUTED, col::CARD);
      const assets::Mask& ch = icon(assets::I_CHEV);
      mask(g_, ch, r.x + r.w - 12 - ch.w, r.y + (r.h - ch.h) / 2, col::DIM, col::CARD);
      addHit(r, A_CAT, i);
    }
  }

  // ---- bộ phận dùng chung (nút, thanh chọn, ô giá trị) ----
  void btnSquare(Rect r, bool plus, Act a, int arg) {
    using namespace draw;
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::TRACK);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, 10, col::BORDER);
    int cx = r.x + r.w / 2, cy = r.y + r.h / 2, len = r.h / 2, t = r.h >= 34 ? 4 : 3;
    g_->fillRect(cx - len / 2, cy - t / 2, len, t, col::TEXT);
    if (plus) g_->fillRect(cx - t / 2, cy - len / 2, t, len, col::TEXT);
    addHit(grow(r, 3, 4), a, arg);
  }
  // N lựa chọn trong một thanh: lbl là id nhãn, sel = chỉ số đang chọn, bấm gửi act với arg = chỉ số.
  void segmentedN(Rect r, const uint16_t* lbl, int n, int sel, Act a) {
    using namespace draw;
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::TRACK);
    int cw = r.w / n;
    for (int i = 0; i < n; i++) {
      Rect c = {(int16_t)(r.x + i * cw), r.y, (int16_t)cw, r.h};
      if (i == sel) g_->fillRoundRect(c.x + 2, c.y + 2, c.w - 4, c.h - 4, 9, col::ACCENT);
      labelIn(g_, lbl[i], c, i == sel ? col::ON_ACCENT : col::MUTED, i == sel ? col::ACCENT : col::TRACK);
      addHit(grow(c, 0, 4), a, i);
    }
  }
  void segmented(Rect r, uint8_t la, uint8_t lb, int sel, Act a) {
    uint16_t l2[2] = {la, lb};
    segmentedN(r, l2, 2, sel, a);
  }
  void rowLine(int y) { g_->drawFastHLine(14, y, SCR_W - 28, col::TRACK); }
  void labelRow(uint16_t id, int y, int h) {
    draw::labelAt(g_, id, 14, y + (h - draw::label(id).h) / 2, col::TEXT, col::BG);
  }
  // ô giá trị giữa hai nút −/+
  void valueBox(Rect r, const char* txt, bool dim) {
    using namespace draw;
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::CARD);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, 10, col::BORDER);
    numC(g_, assets::NUM_S, txt, r.x + r.w / 2, r.y + (r.h - assets::NUM_S.h) / 2, dim ? col::DIM : col::TEXT, col::CARD);
  }
  // [−] giá trị [+] bắt đầu từ x, giữa dòng cao rh bắt đầu ở y; trả về bề rộng cả nhóm
  int stepper(int x, int y, int rh, int valW, const char* val, bool dim, Act a, int argM, int argP, Act aVal = A_NONE, int argVal = 0) {
    int ty = y + (rh - 36) / 2;
    btnSquare({(int16_t)x, (int16_t)ty, 40, 36}, false, a, argM);
    Rect vb = {(int16_t)(x + 44), (int16_t)ty, (int16_t)valW, 36};
    valueBox(vb, val, dim);
    if (aVal != A_NONE) addHit(vb, aVal, argVal);
    btnSquare({(int16_t)(x + 48 + valW), (int16_t)ty, 40, 36}, true, a, argP);
    return valW + 88;
  }
  void bigButton(Rect r, uint16_t lbl, uint32_t col_, Act a, int arg = 0) {
    using namespace draw;
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::CARD);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, 10, col::BORDER);
    labelIn(g_, lbl, r, col_, col::CARD);
    addHit(r, a, arg);
  }

  // ---- Màn hình: độ sáng, giao diện sáng/tối, xoay, hiệu chuẩn cảm ứng ----
  void drawCatScreen() {
    using namespace draw;
    static const uint16_t THL[2] = {assets::L_THEME_DARK, assets::L_THEME_LIGHT};
    static const uint16_t ROTL[2] = {assets::L_ROT_0, assets::L_ROT_180};
    static const uint16_t ORL[2] = {assets::L_ORI_LAND, assets::L_ORI_PORT};
    setHeader(assets::L_CAT_SCREEN);
    const int RH = 46;
    int y = 50;
    labelRow(assets::L_SET_BRIGHT, y, RH);
    {
      int x0 = 178, x1 = 392, ty = y + RH / 2;
      g_->fillRoundRect(x0, ty - 4, x1 - x0, 8, 4, col::TRACK);
      int kx = x0 + (cfg.brightness - 10) * (x1 - x0) / 90;
      g_->fillRoundRect(x0, ty - 4, kx - x0, 8, 4, col::ACCENT);
      g_->fillCircle(kx, ty, 13, col::TEXT);
      char s[8];
      snprintf(s, sizeof s, "%d", cfg.brightness);
      numR(g_, assets::NUM_S, s, 448, ty - assets::NUM_S.h / 2, col::TEXT, col::BG);
      labelAt(g_, assets::L_UNIT_PCT, 451, ty - label(assets::L_UNIT_PCT).h / 2, col::MUTED, col::BG);
      sliderX0_ = x0; sliderX1_ = x1;
      addHit({(int16_t)(x0 - 16), (int16_t)y, (int16_t)(x1 - x0 + 32), RH}, A_BRIGHT);
    }
    rowLine(y + RH - 1); y += RH;
    labelRow(assets::L_SET_THEME, y, RH);
    segmentedN({330, (int16_t)(y + 7), 136, 32}, THL, 2, cfg.light ? 1 : 0, A_THEME);
    rowLine(y + RH - 1); y += RH;
    labelRow(assets::L_SET_ORIENT, y, RH);
    segmentedN({330, (int16_t)(y + 7), 136, 32}, ORL, 2, cfg.port ? 1 : 0, A_PORT);
    rowLine(y + RH - 1); y += RH;
    labelRow(assets::L_SET_ROT, y, RH);
    segmentedN({330, (int16_t)(y + 7), 136, 32}, ROTL, 2, cfg.rot ? 1 : 0, A_ROT);
    rowLine(y + RH - 1); y += RH;
    bigButton({14, (int16_t)(y + 6), 452, 36}, assets::L_SET_CALIB, col::ACCENT, A_CALIB);
    labelAt(g_, assets::L_SET_ROTNOTE, 14, y + 50, col::DIM, col::BG);
  }

  // ---- Chung: DEMO, đơn vị, đồng hồ ----
  void drawCatGeneral() {
    using namespace draw;
    static const uint16_t TL[2] = {assets::L_UNIT_C, assets::L_UNIT_F};
    static const uint16_t SL[2] = {assets::L_UNIT_KMH, assets::L_UNIT_MPH};
    setHeader(assets::L_CAT_GENERAL);
    const int RH = 54;
    const int CX = portrait_ ? 170 : 330, TX = portrait_ ? 242 : 402;   // vị trí điều khoản theo chiều màn hình
    int y = 52;
    labelRow(assets::L_SET_DEMO, y, RH);
    {
      Rect r = {(int16_t)TX, (int16_t)(y + 11), 64, 32};
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 16, cfg.demo ? col::ACCENT : col::TRACK);
      g_->fillCircle(cfg.demo ? r.x + r.w - 16 : r.x + 16, r.y + 16, 11, cfg.demo ? col::ON_ACCENT : col::MUTED);
      addHit({(int16_t)(r.x - 40), (int16_t)y, (int16_t)(r.w + 40), RH}, A_DEMO);
    }
    rowLine(y + RH - 1); y += RH;
    labelRow(assets::L_SET_TEMP, y, RH);
    segmentedN({(int16_t)CX, (int16_t)(y + 9), 136, 36}, TL, 2, cfg.fahrenheit ? 1 : 0, A_TEMPU);
    rowLine(y + RH - 1); y += RH;
    labelRow(assets::L_SET_SPEEDU, y, RH);
    segmentedN({(int16_t)CX, (int16_t)(y + 9), 136, 36}, SL, 2, cfg.mph ? 1 : 0, A_SPEEDU);
    rowLine(y + RH - 1); y += RH;
    labelRow(assets::L_SET_SHOWCLK, y, RH);
    {
      Rect r = {(int16_t)TX, (int16_t)(y + 11), 64, 32};
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 16, cfg.showClock ? col::ACCENT : col::TRACK);
      g_->fillCircle(cfg.showClock ? r.x + r.w - 16 : r.x + 16, r.y + 16, 11, cfg.showClock ? col::ON_ACCENT : col::MUTED);
      addHit({(int16_t)(r.x - 40), (int16_t)y, (int16_t)(r.w + 40), RH}, A_SHOWCLK);
    }
    y += RH;
    clkSigDrawn_ = clkSig();
    int ty = y + 2;
    if (!cfg.showClock) {
      labelAt(g_, assets::L_CK_HINT, 14, ty + 8, col::DIM, col::BG);
    } else if (wallMin_ >= 0) {
      g_->fillCircle(20, ty + 16, 4, col::GOOD);
      labelAt(g_, assets::L_CK_OK, 32, ty + 8, col::MUTED, col::BG);
    } else if (net_.wifiState == NWS_OK) {
      g_->fillCircle(20, ty + 16, 4, col::WARN);
      labelAt(g_, assets::L_CK_WAIT, 32, ty + 8, col::WARN, col::BG);
    } else {
      g_->fillCircle(20, ty + 16, 4, col::WARN);
      labelAt(g_, assets::L_CK_NEED, 32, ty + 8, col::WARN, col::BG);
      Rect b = portrait_ ? Rect{222, (int16_t)ty, 84, 32} : Rect{356, (int16_t)ty, 110, 32};
      g_->fillRoundRect(b.x, b.y, b.w, b.h, 10, col::CARD);
      g_->drawRoundRect(b.x, b.y, b.w, b.h, 10, col::ACCENT);
      labelIn(g_, assets::L_CK_GO, b, col::ACCENT, col::CARD);
      addHit(b, A_CAT, C_NET);
    }
  }

  // ---- Ô hiển thị: bản đồ thu nhỏ của màn hình chính; chạm một ô để đổi thông số ----
  void drawCatSlots() {
    using namespace draw;
    setHeader(assets::L_CAT_SLOTS);
    labelC(g_, assets::L_SLOT_HINT, 240, 53, col::MUTED, col::BG);
    const Rect cell[NSLOT] = {{10, 74, 148, 74},  {10, 152, 148, 74},  {322, 74, 148, 74},
                              {322, 152, 148, 74}, {10, 232, 148, 78}, {166, 232, 148, 78},
                              {322, 232, 148, 78}};
    for (int i = 0; i < NSLOT; i++) {
      Rect r = cell[i];
      Metric m = (Metric)cfg.slot[i];
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 12, col::CARD);
      g_->drawRoundRect(r.x, r.y, r.w, r.h, 12, col::BORDER);
      iconAt(g_, assets::METRIC_ICON[m], r.x + (r.w - 20) / 2, r.y + 10, col::ACCENT, col::CARD);
      const assets::Mask& lb = label(assets::METRIC_CARD1[m]);
      mask(g_, lb, r.x + (r.w - lb.w) / 2, r.y + 38 + (r.h - 74) / 2, col::TEXT, col::CARD);
      addHit(r, A_SLOT, i);
    }
    Rect c = {166, 74, 148, 152};
    g_->drawRoundRect(c.x, c.y, c.w, c.h, 12, col::TRACK);
    iconAt(g_, assets::I_SPEED, c.x + (c.w - 20) / 2, c.y + 52, col::DIM, col::BG);
    labelC(g_, assets::L_SLOT_GAUGE, c.x + c.w / 2, c.y + 80, col::DIM, col::BG);
  }

  // ---- Cảnh báo: chọn thông số rồi chỉnh bốn ngưỡng ----
  void drawCatAlarm() {
    using namespace draw;
    setHeader(assets::L_CAT_ALARM);
    Metric m = (Metric)alMetric_;
    {
      Rect lb = {10, 50, 52, 40}, rb = {418, 50, 52, 40};
      g_->fillRoundRect(lb.x, lb.y, lb.w, lb.h, 10, col::TRACK);
      g_->fillRoundRect(rb.x, rb.y, rb.w, rb.h, 10, col::TRACK);
      g_->fillTriangle(lb.x + 31, lb.y + 11, lb.x + 31, lb.y + 29, lb.x + 19, lb.y + 20, col::TEXT);
      g_->fillTriangle(rb.x + 21, rb.y + 11, rb.x + 21, rb.y + 29, rb.x + 33, rb.y + 20, col::TEXT);
      addHit(grow(lb, 0, 3), A_AL_SEL, -1);
      addHit(grow(rb, 0, 3), A_AL_SEL, 1);
      const assets::Mask& tl = label(assets::METRIC_TITLE[m]);
      int tw = 28 + tl.w, x = 240 - tw / 2;
      iconAt(g_, assets::METRIC_ICON[m], x, 60, col::MUTED, col::BG);
      labelAt(g_, assets::METRIC_TITLE[m], x + 28, 50 + (40 - tl.h) / 2, col::TEXT, col::BG);
    }
    if (m == M_RPM) {
      labelC(g_, assets::L_AL_NONE, 240, 150, col::MUTED, col::BG);
      labelC(g_, assets::L_GA_RED, 240, 180, col::DIM, col::BG);
      return;
    }
    static const uint16_t LB[4] = {assets::L_AL_WARN_HI, assets::L_AL_ALARM_HI, assets::L_AL_WARN_LO, assets::L_AL_ALARM_LO};
    const uint32_t LC[4] = {col::WARN, col::BAD, col::WARN, col::BAD};
    Alarm& a = cfg.alarm[m];
    float* F[4] = {&a.warnHi, &a.alarmHi, &a.warnLo, &a.alarmLo};
    int y = 98;
    for (int i = 0; i < 4; i++) {
      g_->fillCircle(22, y + 21, 6, LC[i]);
      labelAt(g_, LB[i], 38, y + (42 - label(LB[i]).h) / 2, col::TEXT, col::BG);
      char s[12];
      bool off = isnan(*F[i]);
      if (off) snprintf(s, sizeof s, "--");
      else snprintf(s, sizeof s, "%.*f", INFO[m].dec, toDisp(m, *F[i]));
      stepper(466 - 92 - 88, y, 42, 92, s, off, A_AL_ADJ, i * 2, i * 2 + 1, A_AL_TOGGLE, i);
      y += 43;
    }
    bigButton({14, 272, 150, 38}, assets::L_AL_RESET, col::ACCENT, A_AL_RESET);
    labelAt(g_, unitLabel(m), 178, 272 + (38 - label(unitLabel(m)).h) / 2, col::MUTED, col::BG);
  }

  // ---- Vòng tua: vòng tua tối đa của đồng hồ và vạch đỏ ----
  void drawCatGauge() {
    using namespace draw;
    setHeader(assets::L_CAT_GAUGE);
    const int RH = 58;
    int y = 54;
    char s[8];
    labelRow(assets::L_GA_MAX, y, RH);
    snprintf(s, sizeof s, "%u", cfg.rpmMax);
    stepper(466 - 96 - 88, y, RH, 96, s, false, A_RPMMAX, -1, 1);
    rowLine(y + RH - 1); y += RH;
    labelRow(assets::L_GA_RED, y, RH);
    snprintf(s, sizeof s, "%u", cfg.rpmRed);
    stepper(466 - 96 - 88, y, RH, 96, s, false, A_REDLINE, -1, 1);
    rowLine(y + RH - 1); y += RH;
    // xem trước thanh vòng tua
    int bx = 14, bw = 452, by = y + 36;
    g_->fillRoundRect(bx, by, bw, 14, 7, col::TRACK);
    int rx = bx + (int)((long)bw * cfg.rpmRed / cfg.rpmMax);
    g_->fillRoundRect(bx, by, rx - bx, 14, 7, col::ACCENT);
    g_->fillRoundRect(rx, by, bx + bw - rx, 14, 7, col::BAD);
    labelAt(g_, assets::L_GA_NOTE, 14, by + 34, col::DIM, col::BG);
  }

  // ---- Cảm biến: hiệu chuẩn bướm ga (TPS) ----
  void drawCatSensor() {
    using namespace draw;
    setHeader(assets::L_CAT_SENSOR);
    labelAt(g_, assets::L_SN_TPS, 14, 54, col::TEXT, col::BG);
    labelAt(g_, assets::L_SN_TPS_NOTE, 14, 78, col::DIM, col::BG);
    bool live = !isnan(data_.tpsRaw);
    char s[12];
    labelAt(g_, assets::L_SN_NOW, 14, 118, col::MUTED, col::BG);
    if (live) {
      snprintf(s, sizeof s, "%.2f", data_.tpsRaw);
      num(g_, assets::NUM_M, s, 104, 104, col::TEXT, col::BG);
      labelAt(g_, assets::L_UNIT_V, 104 + numWidth(assets::NUM_M, s) + 6, 104 + assets::NUM_M.h - 18, col::MUTED, col::BG);
    } else {
      labelAt(g_, assets::L_SN_NEEDLIVE, 104, 118, col::WARN, col::BG);
    }
    struct B { uint16_t lbl; float v; Act a; };
    B b[2] = {{assets::L_SN_CLOSED, cfg.tpsV0, A_TPS0}, {assets::L_SN_OPEN, cfg.tpsV1, A_TPS1}};
    for (int i = 0; i < 2; i++) {
      Rect r = {14, (int16_t)(158 + i * 56), 452, 48};
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::CARD);
      g_->drawRoundRect(r.x, r.y, r.w, r.h, 10, live ? col::ACCENT : col::BORDER);
      labelAt(g_, b[i].lbl, r.x + 14, r.y + (r.h - label(b[i].lbl).h) / 2, live ? col::TEXT : col::DIM, col::CARD);
      if (msgUntil_ && msgWhich_ == i + 1) {
        labelAt(g_, assets::L_SN_SAVED, r.x + r.w - 14 - label(assets::L_SN_SAVED).w, r.y + (r.h - label(assets::L_SN_SAVED).h) / 2, col::GOOD, col::CARD);
      } else {
        snprintf(s, sizeof s, "%.2f", b[i].v);
        numR(g_, assets::NUM_S, s, r.x + r.w - 34, r.y + (r.h - assets::NUM_S.h) / 2, col::TEXT, col::CARD);
        labelAt(g_, assets::L_UNIT_V, r.x + r.w - 28, r.y + (r.h - label(assets::L_UNIT_V).h) / 2, col::MUTED, col::CARD);
      }
      if (live) addHit(r, b[i].a);
    }
  }


  void pushLinkReq(LinkReq r) {
    if (nlreq_ < 4) lreq_[nlreq_++] = (uint8_t)r;
  }
#include "link_page_body.h"
#include "home_net_body.h"
#include "portrait_body.h"
#include "portrait_pages.h"

  // ==================================================================================================
  //  XỬ LÝ HÀNH ĐỘNG
  // ==================================================================================================
  int sliderX0_ = 214, sliderX1_ = 396;

  uint8_t nextFreeMetric(int slot) const {
    for (int step = 1; step <= M_COUNT; step++) {
      int cand = (cfg.slot[slot] + step) % M_COUNT;
      if (cand == M_RPM) continue;
      bool used = false;
      for (int j = 0; j < NSLOT; j++)
        if (j != slot && cfg.slot[j] == cand) used = true;
      if (!used) return (uint8_t)cand;
    }
    return cfg.slot[slot];
  }

  void act(const Hit& h, int x, uint32_t now) {
    (void)now;
    if (actNew(h, x)) return;
    switch ((Act)h.act) {
      case A_SETTINGS: navTo(P_SET); cat_ = -1; needFull_ = true; break;
      case A_LINK: navTo(P_LINK); ltab_ = LT_OVER; break;
      case A_LTAB: ltab_ = (LinkTab)h.arg; needFull_ = true; break;
      case A_LCONNECT:
        if (cfg.demo) { cfg.demo = 0; demoDirty_ = true; markCfg(); }  // bấm Kết nối = muốn dùng ECU: tắt DEMO
        pushLinkReq(LR_CONNECT);
        needFull_ = true;
        break;
      case A_LCANCEL: pushLinkReq(LR_CANCEL); needFull_ = true; break;
      case A_LREAD: pushLinkReq(LR_REFRESH_DTC); break;
      case A_LCAL: pushLinkReq(link_.calState == 1 ? LR_CAL_STOP : LR_CAL_START); break;
      case A_LLOGSAVE: pushLinkReq(LR_LOG_SAVE); break;
      case A_LLOGDUMP: pushLinkReq(LR_LOG_DUMP); break;
      case A_YEAR: {
        int cur = cfg.hintYear == 0 ? 0 : (int)cfg.hintYear - 2014;  // 0 = Auto, 1..12 = 2015..2026
        cur += h.arg;
        cur = cur < 0 ? 0 : (cur > 12 ? 12 : cur);
        cfg.hintYear = (uint16_t)(cur == 0 ? 0 : 2014 + cur);
        markCfg(); needFull_ = true;
        break;
      }
      case A_TECH: cfg.techMode = !cfg.techMode; markCfg(); needFull_ = true; break;
      case A_SRC: cfg.realKline = (uint8_t)(h.arg ? 1 : 0); markCfg(); needFull_ = true; break;
      case A_BACK:
        if (page_ == P_SET && cat_ >= 0) { cat_ = -1; needFull_ = true; } else navBack();
        break;
      case A_DETAIL:
        detailMetric_ = (h.arg >= NSLOT) ? (uint8_t)M_RPM : cfg.slot[h.arg];
        gotoPage(P_DETAIL);
        break;
      case A_CAT:
        if (h.arg == C_NET || h.arg == C_INFO) { netTab_ = (h.arg == C_NET) ? NT_LINKS : NT_INFO; initDraft(); navTo(P_NET); break; }
        cat_ = (int8_t)h.arg; needFull_ = true;
        break;
      case A_BRIGHT: {
        int v = 10 + (x - sliderX0_) * 90 / (sliderX1_ - sliderX0_);
        v = v < 10 ? 10 : (v > 100 ? 100 : v);
        if (v != cfg.brightness) { cfg.brightness = (uint8_t)v; brightDirty_ = true; markCfg(); needFull_ = true; }
        break;
      }
      case A_DEMO: cfg.demo = !cfg.demo; demoDirty_ = true; markCfg(); needFull_ = true; break;
      case A_THEME: cfg.light = (uint8_t)(h.arg ? 1 : 0); markCfg(); needFull_ = true; break;
      case A_TEMPU: cfg.fahrenheit = (uint8_t)h.arg; markCfg(); needFull_ = true; break;
      case A_SPEEDU: cfg.mph = (uint8_t)h.arg; markCfg(); needFull_ = true; break;
      case A_SHOWCLK: cfg.showClock = !cfg.showClock; markCfg(); needFull_ = true; break;
      case A_CALIB: wantCalib_ = true; break;
      case A_PORT:
        if (cfg.port != h.arg) { cfg.port = (uint8_t)(h.arg ? 1 : 0); markCfg(); updatePortrait(); needFull_ = true; }
        break;
      case A_ROT:
        if (cfg.rot != h.arg) { cfg.rot = (uint8_t)h.arg; rotDirty_ = true; markCfg(); needFull_ = true; }
        break;
      case A_SLOT: cfg.slot[h.arg] = nextFreeMetric(h.arg); markCfg(); needFull_ = true; break;
      case A_AL_SEL: {
        int m = alMetric_;
        m = (m + h.arg + M_COUNT) % M_COUNT;
        alMetric_ = (uint8_t)m;
        needFull_ = true;
        break;
      }
      case A_AL_ADJ: {
        int field = h.arg / 2, dir = (h.arg & 1) ? 1 : -1;
        Alarm& a = cfg.alarm[alMetric_];
        float* F[4] = {&a.warnHi, &a.alarmHi, &a.warnLo, &a.alarmLo};
        const MInfo& in = INFO[alMetric_];
        float v = *F[field];
        if (isnan(v)) v = (field < 2) ? in.mx - (in.mx - in.mn) * 0.2f : in.mn + (in.mx - in.mn) * 0.2f;
        else v += dir * in.step;
        v = roundf(v / in.step * 1.0f) * in.step;  // giữ tròn bước
        v = v < in.mn ? in.mn : (v > in.mx ? in.mx : v);
        *F[field] = v;
        markCfg(); needFull_ = true;
        break;
      }
      case A_AL_TOGGLE: {
        Alarm& a = cfg.alarm[alMetric_];
        float* F[4] = {&a.warnHi, &a.alarmHi, &a.warnLo, &a.alarmLo};
        if (isnan(*F[h.arg])) {
          const MInfo& in = INFO[alMetric_];
          *F[h.arg] = (h.arg < 2) ? in.mx - (in.mx - in.mn) * 0.2f : in.mn + (in.mx - in.mn) * 0.2f;
        } else {
          *F[h.arg] = NAN;
        }
        markCfg(); needFull_ = true;
        break;
      }
      case A_AL_RESET: {
        Config d;
        d.defaults();
        cfg.alarm[alMetric_] = d.alarm[alMetric_];
        markCfg(); needFull_ = true;
        break;
      }
      case A_RPMMAX: {
        int idx = 0;
        for (int i = 0; i < 4; i++) if (RPM_MAX_LIST[i] == cfg.rpmMax) idx = i;
        idx += h.arg;
        idx = idx < 0 ? 0 : (idx > 3 ? 3 : idx);
        cfg.rpmMax = RPM_MAX_LIST[idx];
        if (cfg.rpmRed > cfg.rpmMax - 500) cfg.rpmRed = cfg.rpmMax - 500;
        markCfg(); needFull_ = true;
        break;
      }
      case A_REDLINE: {
        int v = (int)cfg.rpmRed + h.arg * 100;
        int hi = (int)cfg.rpmMax - 500;
        v = v < 3000 ? 3000 : (v > hi ? hi : v);
        cfg.rpmRed = (uint16_t)v;
        markCfg(); needFull_ = true;
        break;
      }
      case A_TPS0:
      case A_TPS1:
        if (!isnan(data_.tpsRaw)) {
          if (h.act == A_TPS0) cfg.tpsV0 = data_.tpsRaw; else cfg.tpsV1 = data_.tpsRaw;
          msgWhich_ = (h.act == A_TPS0) ? 1 : 2;
          msgUntil_ = nowMs_ + 1500;
          markCfg(); needFull_ = true;
        }
        break;
      default: break;
    }
  }
};

constexpr uint16_t App::RPM_MAX_LIST[4];

}  // namespace ui
