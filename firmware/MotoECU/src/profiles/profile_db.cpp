#include "profile_db.h"

namespace moto {

const char* signalName(SignalId s) {
  static const char* n[SGN_COUNT] = {"RPM", "TPS_V", "TPS", "ECT_V", "ECT", "EOT", "IAT_V", "IAT",
                                     "MAP_V", "MAP", "VBAT", "SPEED", "INJ", "IGN", "O2"};
  return s < SGN_COUNT ? n[s] : "?";
}
const char* signalUnit(SignalId s) {
  static const char* u[SGN_COUNT] = {"rpm", "V", "%", "V", "C", "C", "V", "C", "V", "kPa", "V", "km/h", "ms", "deg", "V"};
  return s < SGN_COUNT ? u[s] : "";
}

// ------------------------------------------------------------------------------------------------
// Bố cục giải mã. Hệ số lấy từ ECU_RESEARCH/DATA_DECODING.md và báo cáo K2C. Mức CONF:
//   CONFIRMED chỉ cho Air Blade 2023 (đã đối chiếu log thật, mức "A✓"); các bố cục khác = CANDIDATE.
// ------------------------------------------------------------------------------------------------
#define V5 (5.0f / 256.0f)

// Air Blade 125 2023, bảng 0x17 (A✓ trên log thật): d4..d5 = FF FF.
static const FieldSpec kAb2023[] = {
    {SGN_RPM,   0, 2, 1.0f, 0, CONF_CONFIRMED, false},
    {SGN_TPS_V, 2, 1, V5,   0, CONF_CONFIRMED, false},
    {SGN_TPS,   3, 1, 0.5f, 0, CONF_CANDIDATE, false},
    {SGN_IAT,   7, 1, 1.0f, -40, CONF_CONFIRMED, true},
    {SGN_ECT,   9, 1, 1.0f, -40, CONF_CONFIRMED, true},
    {SGN_VBAT, 10, 1, 0.1f, 0, CONF_CONFIRMED, false},
    {SGN_SPEED, 15, 1, 1.0f, 0, CONF_CONFIRMED, false},
};

// Chữ ký byte cố định (chỉ khai báo khi có bằng chứng): AB2023 d4..5 = FF FF (log thật); Wave d6..8 = FF (SmartGauge, mức B).
static const ConstByte kAbSig[] = {{4, 0xFF}, {5, 0xFF}};
static const ConstByte kWaveSig[] = {{6, 0xFF}, {7, 0xFF}, {8, 0xFF}};

// Wave 110i/125i (SmartGauge sgDecodeWaveMain), bảng 0x17: ECT d5, EOT d9, d6..d8 = FF.
static const FieldSpec kWave17[] = {
    {SGN_RPM,   0, 2, 1.0f, 0, CONF_CANDIDATE, false},
    {SGN_TPS_V, 2, 1, V5,   0, CONF_CANDIDATE, false},
    {SGN_TPS,   3, 1, 0.5f, 0, CONF_CANDIDATE, false},
    {SGN_ECT,   5, 1, 1.0f, -40, CONF_CANDIDATE, true},
    {SGN_EOT,   9, 1, 1.0f, -40, CONF_CANDIDATE, true},
    {SGN_VBAT, 10, 1, 0.1f, 0, CONF_CANDIDATE, false},
    {SGN_INJ,  11, 2, 1.0f / 200.0f, 0, CONF_CANDIDATE, false},
    {SGN_IGN,  13, 1, 0.5f, -64.0f, CONF_CANDIDATE, false},
    {SGN_SPEED, 15, 1, 1.0f, 0, CONF_CANDIDATE, false},
};

// Họ H11/H10 (CBR/CRF...), bảng 0x11 (và 0x10): ECT_V d4, ECT d5, IAT_V d6, IAT d7, MAP_V d8, MAP d9, VBAT d12.
static const FieldSpec kH11[] = {
    {SGN_RPM,   0, 2, 1.0f, 0, CONF_CANDIDATE, false},
    {SGN_TPS_V, 2, 1, V5,   0, CONF_CANDIDATE, false},
    {SGN_TPS,   3, 1, 0.5f, 0, CONF_CANDIDATE, false},
    {SGN_ECT_V, 4, 1, V5,   0, CONF_CANDIDATE, false},
    {SGN_ECT,   5, 1, 1.0f, -40, CONF_CANDIDATE, true},
    {SGN_IAT_V, 6, 1, V5,   0, CONF_CANDIDATE, false},
    {SGN_IAT,   7, 1, 1.0f, -40, CONF_CANDIDATE, true},
    {SGN_MAP_V, 8, 1, V5,   0, CONF_CANDIDATE, false},
    {SGN_MAP,   9, 1, 1.0f, 0, CONF_CANDIDATE, true},
    {SGN_VBAT, 12, 1, 0.1f, 0, CONF_CANDIDATE, false},
    {SGN_SPEED, 13, 1, 1.0f, 0, CONF_CANDIDATE, false},
};

// Báo cáo K2C (giả thuyết, CHƯA kiểm trên xe K2C): bảng 0x17: ECT d5, IAT d7, MAP d9, VBAT d10, INJ d11..12, IGN d13, VSS d14.
// Vết trên xe thật 2026-12-17 (K2CF-VA1-V01, bánh sau quay tự do): d15 = km/h (đỉnh 26, đúng số đồng hồ, tụt dần khi nhả ga); d14 KHÔNG phải tốc độ
// (135 khi tắt máy, 104 cầm chừng, 84 ga mở, 114 lúc tăng ga: chưa rõ). Tốc độ mới có một điểm đối chiếu nên vẫn CANDIDATE. IGN d13 (52° ở 3600 v/p) đáng ngờ.
static const FieldSpec kK2c17[] = {
    {SGN_RPM,   0, 2, 1.0f, 0, CONF_CANDIDATE, false},
    {SGN_TPS_V, 2, 1, 5.0f / 255.0f, 0, CONF_CANDIDATE, false},
    {SGN_TPS,   3, 1, 0.5f, 0, CONF_CANDIDATE, false},
    {SGN_ECT_V, 4, 1, 5.0f / 255.0f, 0, CONF_CANDIDATE, false},
    {SGN_ECT,   5, 1, 1.0f, -40, CONF_CANDIDATE, true},
    {SGN_IAT_V, 6, 1, 5.0f / 255.0f, 0, CONF_CANDIDATE, false},
    {SGN_IAT,   7, 1, 1.0f, -40, CONF_CANDIDATE, true},
    {SGN_MAP_V, 8, 1, 5.0f / 255.0f, 0, CONF_CANDIDATE, false},
    {SGN_MAP,   9, 1, 1.0f, 0, CONF_CANDIDATE, true},
    {SGN_VBAT, 10, 1, 0.1f, 0, CONF_CANDIDATE, false},
    {SGN_INJ,  11, 2, 0.004f, 0, CONF_CANDIDATE, false},
    {SGN_IGN,  13, 1, 0.5f, -64.0f, CONF_CANDIDATE, false},
    {SGN_SPEED, 15, 1, 1.0f, 0, CONF_CANDIDATE, false},
};

// Báo cáo K2C, bảng 0x11 trên đời cũ: giống bảng 0x17 đến VBAT (d10) rồi SPEED d11, INJ d12..13, IGN d14.
static const FieldSpec kK2c11[] = {
    {SGN_RPM,   0, 2, 1.0f, 0, CONF_CANDIDATE, false},
    {SGN_TPS_V, 2, 1, 5.0f / 255.0f, 0, CONF_CANDIDATE, false},
    {SGN_TPS,   3, 1, 0.5f, 0, CONF_CANDIDATE, false},
    {SGN_ECT_V, 4, 1, 5.0f / 255.0f, 0, CONF_CANDIDATE, false},
    {SGN_ECT,   5, 1, 1.0f, -40, CONF_CANDIDATE, true},
    {SGN_IAT_V, 6, 1, 5.0f / 255.0f, 0, CONF_CANDIDATE, false},
    {SGN_IAT,   7, 1, 1.0f, -40, CONF_CANDIDATE, true},
    {SGN_MAP_V, 8, 1, 5.0f / 255.0f, 0, CONF_CANDIDATE, false},
    {SGN_MAP,   9, 1, 1.0f, 0, CONF_CANDIDATE, true},
    {SGN_VBAT, 10, 1, 0.1f, 0, CONF_CANDIDATE, false},
    {SGN_SPEED, 11, 1, 1.0f, 0, CONF_CANDIDATE, false},
    {SGN_INJ,  12, 2, 0.004f, 0, CONF_CANDIDATE, false},
    {SGN_IGN,  14, 1, 0.5f, -64.0f, CONF_CANDIDATE, false},
};

#define N(a) ((uint8_t)(sizeof(a) / sizeof((a)[0])))
static const DecodeLayout kLayouts[] = {
    {"k2c_t17", "K2C theo báo cáo, bảng 0x17 (giả thuyết)", 0x17, 16, kK2c17, N(kK2c17), 0, 0},
    {"ab2023_t17", "Air Blade 2023, bảng 0x17 (đã kiểm log)", 0x17, 16, kAb2023, N(kAb2023), kAbSig, N(kAbSig)},
    {"wave_t17", "Wave 110i/125i, bảng 0x17 (SmartGauge)", 0x17, 16, kWave17, N(kWave17), kWaveSig, N(kWaveSig)},
    {"k2c_t11", "K2C theo báo cáo, bảng 0x11 (giả thuyết)", 0x11, 15, kK2c11, N(kK2c11), 0, 0},
    {"h11_t11", "Họ H11 (CBR/CRF), bảng 0x11", 0x11, 14, kH11, N(kH11), 0, 0},
    {"h11_t10", "Họ H11 (CBR/CRF), bảng 0x10", 0x10, 14, kH11, N(kH11), 0, 0},
};

uint8_t layoutCount() { return N(kLayouts); }
const DecodeLayout* layoutAt(uint8_t i) { return i < N(kLayouts) ? &kLayouts[i] : 0; }
const DecodeLayout* layoutById(const char* id) {
  for (uint8_t i = 0; i < N(kLayouts); i++)
    if (strcmp(kLayouts[i].id, id) == 0) return &kLayouts[i];
  return 0;
}

// ------------------------------------------------------------------------------------------------
// Timing đánh thức. Chuẩn Honda (báo cáo/ab125): T_idle ≥ 300, thấp 70, cao 120. Phần còn lại là phương án dự phòng
// khi đời xe/ECU dung sai khác (KWP2000 fast-init thông dụng 25/25).
// ------------------------------------------------------------------------------------------------
const WakeTiming kWakeTimings[] = {{300, 70, 120}, {300, 25, 25}, {300, 60, 130}};
const uint8_t kWakeTimingCount = N(kWakeTimings);

// ------------------------------------------------------------------------------------------------
// Profile
// ------------------------------------------------------------------------------------------------
static const EcuProfile kProfiles[] = {
    {"honda_k2ca", "Honda Vision K2CA (2021-2022) - chưa xác minh trên xe",
     {0, 1, 2},
     {0x00, 0x10, 0x11, 0x12, 0x13, 0x17, 0x20, 0x21, 0x60, 0x61, 0x63, 0x67, 0x70, 0x71, 0xD0, 0xD1}, 16,
     {"k2c_t17", "k2c_t11", "ab2023_t17", "wave_t17", "h11_t11", "h11_t10"}, 6},
    {"honda_k2cf_k2cj", "Honda Vision K2CF/K2CJ (2022+) - chưa xác minh trên xe",
     {1, 0, 2},
     {0x00, 0x10, 0x11, 0x12, 0x13, 0x17, 0x20, 0x21, 0x60, 0x61, 0x63, 0x67, 0x70, 0x71, 0xD0, 0xD1}, 16,
     {"k2c_t17", "ab2023_t17", "wave_t17", "k2c_t11", "h11_t11", "h11_t10"}, 6},
    {"honda_generic", "Honda chung (chưa biết đời) - dò toàn bộ",
     {0, 1, 2},
     {0x00, 0x10, 0x11, 0x12, 0x13, 0x17, 0x20, 0x21, 0x60, 0x61, 0x63, 0x67, 0x70, 0x71, 0xD0, 0xD1}, 16,
     {"ab2023_t17", "k2c_t17", "wave_t17", "k2c_t11", "h11_t11", "h11_t10"}, 6},
};

uint8_t profileCount() { return N(kProfiles); }
const EcuProfile* profileAt(uint8_t i) { return i < N(kProfiles) ? &kProfiles[i] : 0; }
const EcuProfile* profileById(const char* id) {
  for (uint8_t i = 0; i < N(kProfiles); i++)
    if (strcmp(kProfiles[i].id, id) == 0) return &kProfiles[i];
  return 0;
}
const EcuProfile* genericHondaProfile() { return &kProfiles[2]; }
const EcuProfile* profileForYear(int year) {
  if (year <= 0) return genericHondaProfile();
  if (year <= 2022) return &kProfiles[0];
  return &kProfiles[1];
}

// ECM ID hex ghi trong báo cáo K2C (Table 0x00 của K2CA-V11 / K2CF-VA1) - nguồn thứ cấp, chưa kiểm trên xe.
static const EcmIdEntry kEcmIds[] = {
    {{0x01, 0x03, 0xFD, 0x11, 0x01}, "honda_k2ca", "K2CA-V11-V01 (báo cáo K2C, chưa kiểm)", CONF_CANDIDATE},
    {{0x01, 0x04, 0xDF, 0x11, 0x01}, "honda_k2cf_k2cj", "K2CF-VA1-V01 (báo cáo K2C, chưa kiểm)", CONF_CANDIDATE},
};

const EcmIdEntry* findEcmId(const uint8_t* id5) {
  for (uint8_t i = 0; i < N(kEcmIds); i++)
    if (memcmp(kEcmIds[i].id, id5, 5) == 0) return &kEcmIds[i];
  return 0;
}

}  // namespace moto
