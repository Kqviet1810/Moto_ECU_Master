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

`uart` cần VREF: khi bỏ U15, VREF chỉ có (≈ 3 V) nếu L3 và D10 vẫn hàn.

## Cần xác nhận bằng phép đo
* ECU_BOOT/ECU_RST (Q10, Q12): theo sơ đồ cực G nối GND, khả năng vẽ sai.
* Giữ nguồn: theo sơ đồ, USB một mình không bật 3V3 nếu không giữ SW1 hoặc G37.
