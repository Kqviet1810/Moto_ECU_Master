# 09 – Kiểm tra board qua Serial (không cần màn hình)

Sơ đồ tham chiếu: 15/12/2026 (docs/08). U14 (ADS1115) và U15 (MT3608) đang không hàn.

## Build và nạp
    pio run -e hwtest -t upload          # firmware test
    pio run -e headless -t upload        # firmware chính không màn hình
Serial 115200. Trong hwtest gõ `help`; mỗi lệnh kết thúc bằng `[XONG]`.

## Thứ tự (dừng ở giai đoạn đầu tiên không đạt)
| GĐ | Nguồn cấp | Việc |
|---|---|---|
| 0 | không | Đo thông mạch: 3V3, 5 V, 12 V không chập GND; chiều diode, tụ, cực pin |
| 1 | USB (giữ SW1) | 3V3 = 3,3 V; `info`, `btn`; nhả SW1 và nhấn SW3 xem còn giữ nguồn |
| 2 | USB | `i2c`, `eeprom`, `xpt`, `sd`, `lcdpins` |
| 3 | 12 V có giới hạn dòng, KHÔNG nối xe | `adc`, `kline`, `ecu12` (tải 1 kΩ ở J1.5), `boot`, `rst`, `uart`, `cn1` |
| 4 | pin (kiểm cực trước) | `adc`, `pins`, `chg off`, `chg on`, rút USB |
| 5 | USB | `can` |
| 6 | USB, rồi 12 V | env `headless`: `m` (ECU mô phỏng), `k` (K-line thật, dây K để hở → không dò được) |

Nút nguồn: firmware chính (kể cả `headless`) tắt khi giữ SW1 ≥ 1,5 s rồi nhả (serial in `[PWR]`); cũng tắt khi pin ≤ 3,20 V
liên tục ~10 s và không có nguồn ngoài. Nếu 4 s sau khi thả G37 board vẫn còn nguồn, firmware giữ nguồn lại và báo `VAN CON NGUON`.
Lần nhấn dùng để BẬT máy không bị tính là lần tắt. `hwtest`: `pwrbtn` thử logic, `poweroff` thử thả G37.

## `pinscan`: chập / hở mức chân
Chạy khi J1, CN1, dây K, CAN **không nối xe**. Gồm ba phần, chỉ kéo chân xuống THẤP (không kéo CAO), không đụng G37 và G19/G20:
1. **Trạng thái từng chân** (thả nổi / bị kéo lên / bị kéo xuống) so với sơ đồ: phát hiện chập GND, chập 3,3 V, thiếu hoặc hở điện trở kéo (R30, R31, R35–R37, R39–R41, R60, R64/R69, R8).
2. **Đo thời gian tự lên cao** của G9/G10/G14 (điện trở kéo 100k) và kiểm tra các đường SPI thả nổi không có gì kéo.
3. **Chập chéo**: cho từng chân xuống thấp, xem chân khác có tụt theo không (G4→G5 và G17→G21 là bình thường).

Không kiểm được: đứt dây tới màn hình (cần màn/đồng hồ), SDO màn, USB, G37, ECU_BOOT/RST (dùng `boot`, `rst` + đồng hồ), chập nhẹ qua điện trở lớn.

`uart` cần VREF: khi bỏ U15, VREF chỉ có (≈ 3 V) nếu L3 và D10 vẫn hàn.

## Cần xác nhận bằng phép đo
* ECU_BOOT/ECU_RST (Q10, Q12): theo sơ đồ cực G nối GND, khả năng vẽ sai.
* Giữ nguồn: theo sơ đồ, USB một mình không bật 3V3 nếu không giữ SW1 hoặc G37.
