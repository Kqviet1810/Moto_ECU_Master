# 14. Cách nối, lệnh cấu hình, ngân sách RAM, việc cần thử trên board

**Trạng thái (2026-12-16): mã đã viết đủ đợt A–E và build được; CHƯA chạy trên board hay điện thoại nào.**

## 1. Nối bằng gì
| Máy | Cách nhanh nhất | Ghi chú |
|---|---|---|
| Android | quét QR → Bluetooth | hoặc cáp USB-C |
| iPhone | quét QR → mở trong Bluefy → Bluetooth | hoặc WiFi do thiết bị phát, hoặc cáp ở chế độ USB "Mạng" |
| Máy tính | cáp USB → "Cáp USB (Serial)" | Chrome/Edge |

**Mã QR:** nhấn nhanh nút nguồn (SW1) thì màn hình thiết bị hiện mã; nhấn lần nữa, chạm màn hình hoặc đợi 60 giây để đóng.
Bản không màn hình: đường dẫn ghép nối in ở dòng `[PAIR]` trên Serial; trang `#/device` có nút in nhãn QR dán lên hộp.

| WiFi của thiết bị | Mã hiện ra |
|---|---|
| tắt (mặc định) | 1 mã: mở trang trên mạng, ghép để dùng Bluetooth/cáp |
| tự phát | 2 mã: (1) vào WiFi, (2) mở trang do thiết bị phát |
| vào WiFi nhà | 2 mã: trang trên thiết bị (cùng mạng), và trang trên mạng |

Khác với điều bạn không thích: **không bắt buộc đổi WiFi**. WiFi của thiết bị mặc định tắt; Bluetooth và cáp là đường chính.

## 2. Nút bấm
| Thao tác | Việc |
|---|---|
| SW1 nhấn nhanh | hiện/đóng mã QR ghép nối |
| SW1 giữ 1,5 s rồi nhả | tắt nguồn |
| BOOT (SW2) giữ 2 s khi máy **đang chạy** | bật/tắt WiFi do thiết bị phát |

## 3. Lệnh trên Serial (dòng bắt đầu bằng `:`)
```
:help                                  :info                      :pair
:ble on|off                            :usb serial|net|midi       :reboot
:wifi off | ap | sta "tên" "mật khẩu"  :dev [on|off]              :newkey
```
Đổi **WiFi, DevLink, mã ghép nối, mật khẩu WiFi phát** thì áp dụng ngay, không khởi động lại (yêu cầu vào hàng đợi `request()` trong `net_service.cpp`, luồng link xử lý: `wifiApply`, `webStart/webStop`, `devlinkApply`). Đổi **Bluetooth** cũng áp dụng ngay (`RQ_BLE`: tắt = ngừng quảng bá + ngắt máy đang nối, **không gỡ ngăn xếp BLE** vì gỡ rồi dựng lại làm phân mảnh heap; bật lần đầu sau một lần khởi động tắt BLE mới phải dựng ngăn xếp lúc chạy). Đổi **cổng USB** và đặt về cài đặt gốc thì board vẫn tự khởi động lại. Phím một ký tự của bản `headless` (`d`, `m`, `k`, `b`, `y`) vẫn như cũ.

## 4. Ai được làm gì
| Đường | Xem số liệu | Gửi lệnh đọc (nối ECU, đọc mã lỗi), đổi cấu hình |
|---|---|---|
| Cáp USB (serial, MIDI), USB mạng, WiFi do thiết bị phát | được | được (đã cầm cáp hoặc biết mật khẩu) |
| Bluetooth, WiFi nhà | được | cần mã ghép nối (có trong QR); sai 8 lần khóa 30 giây |

**Không đường nào có lệnh ghi hay xóa ECU.** Mọi lệnh đi qua `EcuService` / `SafetyPolicy`.
Người đứng gần **xem được** số liệu qua Bluetooth mà không cần mã; muốn chặn thì tắt Bluetooth (`:ble off`).

## 5. USB-C: ba chế độ (chip chỉ đủ kênh cho một chế độ mỗi lần)
| Chế độ | Máy kia thấy | Dùng để |
|---|---|---|
| `serial` (mặc định) | cổng COM | nạp code bình thường, Web Serial |
| `net` | cổng COM + card mạng | mở `http://192.168.7.1/` bằng Safari/Chrome, không cần app |
| `midi` | cổng COM + thiết bị MIDI | Web MIDI |

Chế độ `net`/`midi` khởi động lỗi 3 lần liền thì tự về `serial`. Nếu vẫn kẹt: giữ BOOT rồi cắm USB (chế độ nạp của chip).

## 6. Ngân sách RAM và flash (bản `esp32s3`)
**Đo được lúc build:**

| Mục | Trước khi thêm liên lạc | Bây giờ |
|---|---|---|
| RAM trong cấp tĩnh (trên 320 KB) | 81,6 KB (24,9%) | 96,7 KB (29,5%) |
| Flash (khe ứng dụng 1,875 MB từ 2026-12-18; trước đó 1,81 MB) | 0,83 MB (khe cũ 1,25 MB) | 1,70 MB (89,3%), còn 204 KB (đã gồm màn hình mở đầu, chọn xe, bàn phím, nén nhãn chữ, thư viện SD + lớp lưu trữ + trang Lưu trữ). RAM 104,8 KB (32%) |

Trang web nén trong flash khoảng 105 KB.

**Đã xếp chỗ:**
| Ở PSRAM (2 MB) | Cỡ |
|---|---|
| bộ đệm màn hình 480×320 | 300 KB |
| nhật ký thô ECU | 48 KB |
| đối tượng giao diện (lịch sử đồ thị) | 43 KB (trước ở RAM trong) |
| console cho DevLink | 16 KB |
| hàng gửi WebSocket, máy chủ giao thức, đệm DevLink | khoảng 14 KB |
| bộ nhớ của NimBLE | do thư viện cấp, chưa đo |

RAM trong giữ cho thứ bắt buộc: WiFi, Bluetooth, TCP/IP, ngăn xếp luồng (ECU 8 KB, link 8 KB, DevLink 8 KB khi bật, web 6 KB, giao diện 8 KB), DMA.

**Chưa đo được:** RAM trong còn trống khi WiFi + Bluetooth cùng chạy. Ước tính còn quanh 100 KB; xem số thật bằng `:info` hoặc trang `#/device` trên board.

**Phân bổ lõi:** lõi 0 = WiFi, Bluetooth, luồng liên lạc, máy chủ web; lõi 1 = luồng ECU (ưu tiên cao) và giao diện.
Nhờ vậy sóng không chen vào nhịp K-line — **phải kiểm lại bằng bài B2 khi WiFi đang bật**.

## 7. Độ trễ
Đã làm: thiết bị đẩy số ngay khi ECU trả lời; khung nhị phân 35 byte (JSON ~96 byte); nhịp đọc ECU khớp nhịp gửi; bỏ khung cũ khi nghẽn.
Đo trên máy tính (không có sóng, không có dây): trễ trong thiết bị khoảng 7–17 ms. Số thật trên từng đường phải đo ở trang `#/lag`.
Nút thắt thật vẫn là K-line 10400 baud.

## 8. Cần thử trên board (theo thứ tự)
1. Nạp bằng cáp `headless`; xem dòng `[NET]`, `[PAIR]`; gõ `:info`.
2. Máy tính: Web Serial → nối, chạy ECU mô phỏng, trang `#/lag`.
3. Android: quét QR, Bluetooth. iPhone: Bluefy.
4. `:wifi ap` → vào WiFi, trang tự mở; rồi `:wifi sta`.
5. `:dev on` → `devlink.mjs info`, `log`, `flash --env headless --build`.
6. `:usb net` trên máy tính rồi iPhone; `:usb midi`.
7. Màn hình: nhấn SW1 xem mã QR quét được không.
8. K-line `kline` (B1–B5) khi WiFi + Bluetooth đang bật.

Chưa có: relay qua Internet, HID, ESP-NOW, WebRTC (đợt F, chưa duyệt).
