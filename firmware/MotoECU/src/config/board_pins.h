// board_pins.h - Bảng chân Moto ECU Master, ĐỌC TỪ SƠ ĐỒ 12/12/2026
// (SCH_Moto_ECU_Master_2026-12-12.pdf, ESP32-S3-WROOM-1-N4R2).
// Thay thế Pins.h cũ (Rev 1.0: ILI9341 2.8", BQ24074 - đã lỗi thời).
//
// Độ tin cậy từng nhóm:
//   [SCH]  = đọc trực tiếp nhãn net trên sơ đồ + xác nhận chân module (WROOM-1 pin ↔ IO).
//   [INF]  = vai trò suy ra từ mạch xung quanh (xác nhận khi bring-up bằng đồng hồ/oscilloscope).
// Chưa kiểm trên board thật.
//
// Arduino IDE: Board "ESP32S3 Dev Module", USB CDC On Boot = Enabled, Flash 4MB, PSRAM = "QSPI PSRAM".
// Không dùng được: IO26..IO32 (flash/PSRAM quad), IO33..IO37 chỉ rảnh nếu PSRAM là quad (N4R2 = quad → 35..37 dùng được).
#pragma once

// ---------- [SCH] SPI chung: TFT ST7796U 3.5" + cảm ứng XPT2046 + thẻ SD ----------
#define PIN_SPI_SCK      12   // G12
#define PIN_SPI_MOSI     11   // G11
#define PIN_SPI_MISO     13   // G13 (chỉ XPT2046 + SD; SDO của TFT để hở)
#define PIN_TFT_CS       10   // G10
#define PIN_TFT_DC       16   // G16
#define PIN_TFT_RST      18   // G18
#define PIN_TOUCH_CS     14   // G14
#define PIN_TOUCH_IRQ     8   // G8
#define PIN_SD_CS         9   // G9 (kéo lên 3V3 bằng R100k; phải giữ HIGH khi không dùng SD)
#define PIN_TFT_BL       15   // G15 → Q7 (AO3402), mức CAO = sáng [INF theo sơ đồ + README UI]

// ---------- [SCH] CAN (TWAI) → SN65HVD230 (hiện chưa dùng cho Vision K2C) ----------
#define PIN_CAN_TX        4   // TX_Can
#define PIN_CAN_RX        5   // RX_Can

// ---------- [SCH] K-line (UART1) → L9637D (VCC 3,3 V) ----------
#define PIN_K_TX         17   // TX_KL  → L9637D TX (mức thấp = kéo K xuống GND)
#define PIN_K_RX         21   // RX_KL  ← L9637D RX (đọc cả echo của chính mình)

// ---------- [SCH] I²C (R40/R41 4,7k lên 3V3) ----------
#define PIN_I2C_SDA       6   // SDA
#define PIN_I2C_SCL       7   // SCL
#define I2C_ADDR_INA219  0x40 // A0/A1 = GND, shunt U20 = 0,05 Ω [SCH]
#define I2C_ADDR_ADS1115 0x48 // ADDR = GND [SCH]

// ---------- [SCH] USB native + UART0 + nút ----------
#define PIN_USB_DN       19
#define PIN_USB_DP       20
#define PIN_UART0_TX     43   // CN1
#define PIN_UART0_RX     44   // CN1
#define PIN_BTN_BOOT      0   // SW2 → IO0 (strapping); SW3 → EN (reset) [sơ đồ 15/12]

// ---------- [SCH] Đo nguồn (ADC1) ----------
#define PIN_VBAT_SENSE    1   // G1: BAT --R25 200k--(G1)--R27 100k-- GND  → hệ số 3,0
#define PIN_VCAR_SENSE    2   // G2: 12V --R2 91k--(G2)--R1 10k-- GND      → hệ số 10,1
#define VBAT_DIV_RATIO   (3.0f)
#define VCAR_DIV_RATIO   (10.1f)

// ---------- [INF] Quản lý nguồn / sạc ----------
#define PIN_CHRG_N       38   // G38: TP4056 CHRG (open-drain, LOW = đang sạc), qua R11 100k
#define PIN_STDBY_N      39   // G39: TP4056 STDBY (LOW = sạc xong), qua R16 100k
#define PIN_CHG_CE       36   // G36 → Q6: CAO = kéo CE xuống = TẮT sạc; thả/THẤP = cho sạc [sơ đồ 15/12]
#define PIN_BAT_PATH     35   // G35: CHỈ ĐỌC - điểm chia áp R22/R23 từ 5V-S/VBUS (có nguồn ngoài) [sơ đồ 15/12]
#define PIN_PWR_HOLD     37   // G37 → cổng Q14 (BSS138K) kéo G-P xuống: giữ nguồn 3,3 V bật
#define PIN_PWR_BTN      47   // G47 ← SW1 qua BAT54C, R30 10k lên 3V3 (LOW = đang nhấn)

// ---------- [SCH] Cổng ECU J1 (xem docs/03_phan_tich_bao_ve_rev1212.md) ----------
// Mặc định mọi đầu ra ECU ở trạng thái TẮT (cổng có điện trở kéo xuống ngoài). Phiên bản K-line đọc-chỉ KHÔNG cần bật các chân này.
#define PIN_ECU_PWR_EN   40   // G40 → Q9 → Q8 (P-MOS 12V_ECU, J1.5). HIGH = cấp 12 V ra J1.5
#define PIN_ECU_BOOT     41   // G41 → Q10 (J1.12). Sơ đồ 15/12: cực G nối GND → THẤP mới kéo xuống (~0,6 V). NGHI VẼ SAI, cần đo
#define PIN_ECU_RST      42   // G42 → Q12 (J1.10). Như ECU_BOOT: THẤP mới kéo xuống. NGHI VẼ SAI, cần đo
#define PIN_ECU_TX_LVL   48   // G48 → Q11 (dịch mức ECU_TX, J1.8)
#define PIN_ECU_RX_LVL    3   // G3  ← Q13 (dịch mức ECU_RX, J1.6). G3 là chân strapping JTAG (mặc định bỏ qua)
#define PIN_VREF_EN      45   // G45 → EN của MT3608 (VREF 5 V). Strapping VDD_SPI; có R54 100k xuống GND

// ---------- [SCH] ADS1115 (nếu lắp): kênh ↔ tín hiệu, cầu chia 33k/10k → hệ số 0,2326 ----------
#define ADS_CH_ECU_BOOT   0
#define ADS_CH_ECU_RST    1
#define ADS_CH_VREF       2
#define ADS_CH_ECU_RX     3
#define ADS_DIV_RATIO    (43.0f / 10.0f)   // V_chân = V_đo × 4,3

// ---------- Không dùng: IO26..32 (flash/PSRAM), IO46 (để trống, strapping) ----------
