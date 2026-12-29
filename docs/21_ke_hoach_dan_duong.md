# 21. Kế hoạch tính năng dẫn đường (bản đồ) cho Android và iPhone

Ngày: 2026-12-29. Trạng thái: **đánh giá và đề xuất, chưa viết mã.** Mọi số về flash, pin ghi "ước tính" là ước lượng của người viết, chưa đo; chỗ nào đã đo hoặc lấy từ tài liệu thì ghi nguồn.

## 1. Yêu cầu và ràng buộc
- Chạy trên **Android và iPhone**, kiểu web có biểu tượng ngoài màn hình chính; iPhone được phép dùng trình duyệt khác.
- **Ưu tiên tuyệt đối Bluetooth** (BLE).
- iPhone không cho trang web chạy nền, nên phải chọn kiến trúc không phụ thuộc điện thoại sáng suốt chuyến đi.
- Bản đồ "kiểu Google". Flash đang gần đầy.

### Những điều đã biết về hiện trạng (đối chiếu mã trong repo)
| Mục | Hiện trạng | Nguồn |
|---|---|---|
| Module | ESP32-S3-WROOM-1-**N4R2**: flash 4 MB, PSRAM 2 MB (quad) | `platformio.ini`, `board_pins.h` |
| Flash ứng dụng | hai khe 1,94 MB (cập nhật tại chỗ có đường lui); `esp32s3` dùng **95,9 %**, còn ~83 KB; `release` 95,5 %, còn ~92 KB | build 2026-12-25 |
| Web | đã là **PWA** (`manifest.webmanifest`, `sw.js`), đã có truyền tải **Web Bluetooth** (`transports/webbluetooth.js`) và dịch vụ BLE kiểu Nordic UART trên thiết bị (`net/ble_nus.cpp`). Trang web nhúng trong flash ~105–120 KB | docs/14, `web/` |
| iPhone | đã ghi trong docs/14: quét QR → mở bằng **Bluefy** → Bluetooth | docs/14 mục 1 |
| Chân rảnh cho GPS | UART cần 2 chân: **IO33, IO34** chưa dùng trong `board_pins.h` (IO46 là strapping, IO26–32 là flash/PSRAM). **Phải kiểm sơ đồ xem hai chân này có ra header/pad hay không** trước khi hứa phương án có GPS | `board_pins.h` |
| Tốc độ xe | đã có từ ECU (bảng 0x17 `d15`), dùng được để bù GPS khi mất sóng | docs/17 |
| Thẻ SD | có, chung bus SPI với màn hình; **chưa chạy ổn trên board** (thẻ giả đã loại) | docs/17 mục 6 |

## 2. Tham khảo Chronos: lấy gì, không lấy gì
- Chronos là **app Android** của fbiego, nói chuyện BLE với ESP32 qua thư viện ChronosESP32 (NimBLE). Tính năng dẫn đường (cần Chronos ≥ 3.7.5) **đọc thông báo của Google Maps** trên điện thoại rồi đẩy mũi tên, khoảng cách, tên đường sang ESP32 (nguồn: README `fbiego/chronos-esp32`, `chronos-watchy`).
- Hệ quả: **trang web không làm được cách này** (web không đọc được thông báo của app khác). Cách của Chronos cần app thật (`NotificationListenerService`).
- Có báo cáo (một bài Medium, chưa kiểm) rằng Android mới đổi mẫu thông báo của Maps (`ProgressStyle`) làm bộ đọc của Chronos hỏng (issue `chronos-esp32#29`). Tức là cách này **mong manh**, phụ thuộc Google không đổi định dạng.
- Không tìm thấy bằng chứng Chronos hỗ trợ iPhone cho dẫn đường.
- **Cái nên lấy từ Chronos:** mô hình dữ liệu màn hình dẫn đường (mã mũi tên, hướng, khoảng cách tới ngã rẽ, tên đường, tổng quãng đường/giờ đến), vì thiết bị chỉ cần chừng đó để hiển thị. Có thể làm thiết bị **tương thích giao thức Chronos** để dùng nguyên app Chronos làm "bản Android miễn phí" (xem phương án E). Cần đọc mã nguồn thư viện để biết chắc các gói tin trước khi hứa.

## 3. Sự thật về iPhone và web (ảnh hưởng mọi phương án)
| Việc | Android (Chrome) | iPhone |
|---|---|---|
| Web Bluetooth | có | **Safari không có**; phải dùng **Bluefy** (trình duyệt cầu nối BLE) |
| Biểu tượng ra màn hình chính | có (cài PWA) | Safari có; **Bluefy thì có báo cáo người dùng là không tạo được biểu tượng** (chưa kiểm, cần thử trên iPhone thật). Nếu đúng, iPhone chỉ chọn được một trong hai: có BLE (Bluefy, không biểu tượng) hoặc có biểu tượng (Safari, không BLE, chỉ WiFi) |
| Định vị (GPS) khi khóa màn hình hoặc chuyển app | **dừng** (Chrome cố ý dừng `watchPosition` khi nền; service worker không giữ được) | **dừng** |
| Giữ màn hình sáng | Screen Wake Lock API (đỡ bằng cách này, tốn pin) | Bluefy có tùy chọn giữ sáng (theo ghi chú phát hành, chưa kiểm) |
| BLE khi khóa màn hình | không chắc, cần thử | không có bằng chứng giữ được |
| Chạy nền hợp lệ | chỉ bằng app thật (dịch vụ nền) | chỉ bằng app thật (chế độ nền Bluetooth + vị trí) |

**Kết luận mục này:** nói "web trên cả hai hệ, có biểu tượng, BLE, chạy như app thật" là **không đạt được hết bằng trang web thuần**. Muốn đủ cả bốn thì cuối cùng phải có lớp vỏ app thật (phương án D). Trước mắt chọn kiến trúc để **điện thoại chỉ cần mở lúc đỗ xe để nạp tuyến**, rồi thiết bị tự chạy.

## 4. Về "Google Map"
- Hiển thị bản đồ Google ngay trên trang của điện thoại: được (Maps JavaScript API, cần khóa API và thẻ thanh toán).
- Lấy dữ liệu chỉ đường Google rồi **gửi sang màn hình của mình**: vùng xám. Điều khoản: kết quả chỉ đường hiển thị trên bản đồ phải là bản đồ Google; dùng không bản đồ thì phải có logo/ghi nguồn; **cấm tải trước/lưu đệm** (ngoại lệ chỉ cho tọa độ tối đa 30 ngày); bản điều khoản khu vực EEA còn chặt hơn. Directions API (bản cũ) **không bật được cho dự án mới từ 10/2026**, phải dùng Routes API (nguồn: trang chính sách Google Maps Platform; không phải tư vấn pháp lý, cần đọc điều khoản đang áp dụng).
- Vì vậy **không thể có bản đồ Google ngoại tuyến trên thẻ SD**, và đẩy từng bước Google sang thiết bị là rủi ro điều khoản.
- Đề xuất: dùng **OpenStreetMap** cho dữ liệu đẩy xuống thiết bị (bộ định tuyến Valhalla/GraphHopper/OpenRouteService hoặc máy chủ tự dựng; tìm địa điểm bằng Nominatim/Photon), còn **Google chỉ là tùy chọn trên điện thoại** (xem bản đồ, tìm điểm đến) với **khóa API do người dùng tự nhập, lưu trong máy**. Repo công khai: **tuyệt đối không commit khóa API**.
- Dữ liệu "đúng Google" thật sự chỉ có được bằng cách đọc thông báo Google Maps (phương án E/D, chỉ Android).
- Lưu ý ô bản đồ OSM: máy chủ ô bản đồ công cộng của OSM cấm tải hàng loạt; thẻ SD cần ô lấy từ nhà cung cấp cho phép hoặc tự dựng.

## 5. Các phương án
Quy ước: điện thoại = ĐT; thiết bị = ESP32 của dự án.

| Mã | Tên | Ý chính |
|---|---|---|
| **A** | (yêu cầu 1) ESP32 độc lập: GPS ATGM336H + thẻ nhớ bản đồ + điểm đến chọn trên ĐT | ĐT chọn điểm đến và tính tuyến lúc đỗ xe, đẩy tuyến sang thiết bị qua BLE; thiết bị tự định vị bằng GPS, tự bám tuyến, vẽ bản đồ ô từ SD |
| **B** | (yêu cầu 2) Chỉ web Android: ĐT gửi vị trí và ngã rẽ thời gian thực, thiết bị không GPS | ĐT giữ màn hình sáng, mở trang, GPS và tính tuyến trên ĐT, thiết bị chỉ hiển thị mũi tên |
| **C** | (yêu cầu 3) Như B nhưng thiết bị có GPS | thiết bị biết vị trí chính xác, ĐT chỉ tính tuyến và tính lại tuyến |
| **D** | Vỏ app thật (Capacitor hoặc app gốc) dùng chung giao diện web | có dịch vụ nền + BLE nền, chạy cả Android lẫn iPhone khi khóa màn hình |
| **E** | Thiết bị tương thích giao thức Chronos | Android dùng nguyên app Chronos đọc thông báo Google Maps, thiết bị chỉ hiển thị |
| **F** | Định tuyến ngoại tuyến trên thiết bị (đồ thị đường trên SD) | không cần ĐT sau khi chọn điểm đến, tự tính lại tuyến |
| **G** | **Lai (khuyên dùng):** A rút gọn (đẩy tuyến, GPS, bám tuyến, mũi tên) + C (ĐT tính lại tuyến khi có mặt) + D sau này | xem mục 7 |

### 5.1 So sánh
| Tiêu chí | A | B | C | D | E | F |
|---|---|---|---|---|---|---|
| Android | có | có | có | có | có (app Chronos) | có |
| iPhone | **có**, ĐT chỉ cần lúc đỗ xe | có nếu giữ màn hình sáng trong Bluefy; **không biểu tượng, không khóa màn hình** | như B nhưng chỉ cần lúc tính lại tuyến | có đầy đủ | không | có |
| Chỉ BLE | đủ (đẩy tuyến vài chục KB) | đủ (gói nhỏ ~1 Hz) | đủ | đủ | đủ | WiFi/BLE lúc nạp bản đồ |
| Chạy khi ĐT khóa màn hình | **có** (ĐT không cần) | **không** | không cần cho đường đi, cần cho tính lại tuyến | có | Android có (Chronos có dịch vụ nền) | có |
| Pin ĐT | ~0 trong chuyến đi | 8–25 %/giờ (ước tính, mục 6) | thấp nếu ĐT ngủ, cao khi dùng lại | thấp (không bật màn hình) | thấp | ~0 |
| Tính lại tuyến khi lạc | **không** nếu ĐT vắng (chỉ cảnh báo "lệch tuyến" và dẫn về điểm gần nhất) | có | có khi ĐT có mặt | có | có (Google tự tính) | có |
| Bản đồ nền | tùy chọn (ô trên SD) | không cần trên thiết bị | không cần | như tùy | không | có |
| Phần cứng thêm | GPS + ăng-ten (+ thẻ SD đã có) | không | GPS | tùy | không | GPS + SD |
| Flash thiết bị | ước tính +25–45 KB (không bản đồ nền) đến +45–70 KB (có ô) | +10–20 KB | +25–45 KB | như A/C | +10–25 KB (chỉ phần dẫn đường; **cần đọc mã Chronos**) | +90–180 KB (không vừa) |
| Công phát triển (thô) | vừa | thấp | vừa | cao (tài khoản nhà phát triển Apple 99 USD/năm hoặc cài ngoài cửa hàng) | thấp nếu giao thức rõ | rất cao |
| Rủi ro chính | thiếu tính lại tuyến, GPS trong vỏ nhựa/kim loại | web dừng khi màn hình tắt; pin ĐT | như A | thủ tục cửa hàng | Google đổi thông báo | dữ liệu đường, RAM, thời gian |

### 5.2 Nhận xét từng phương án
**A (độc lập).** Ưu điểm lớn nhất: **vượt qua hạn chế iPhone**, vì ĐT chỉ cần mở lúc đỗ xe để chọn điểm đến và đẩy tuyến. Nhược điểm: không tự tính lại tuyến; GPS cần ăng-ten đặt chỗ nhìn trời (không nằm sau vỏ kim loại/giỏ chắn); cần xác nhận IO33/IO34 có thể đấu ra. Có thể bù bằng tốc độ ECU (suy vị trí khi vào hầm). Bản đồ nền trên SD là phần *đắt nhất* (flash + dữ liệu + bản quyền), nên để giai đoạn sau; giai đoạn đầu chỉ vẽ **đường tuyến + mũi tên + khoảng cách**, đủ để dẫn đường.

**B (chỉ web Android).** Rẻ nhất về mã, nhưng phụ thuộc ĐT sáng và Chrome đứng yên ở nền trước. Chốt: không phải giải pháp cho iPhone. Pin xem mục 6.

**C (B + GPS).** Là A cộng ĐT để tính lại tuyến. Hợp lý như bước nâng cấp của A, không phải phương án riêng.

**D (vỏ app thật).** Là con đường duy nhất cho cả bốn ý "web, hai hệ, BLE, chạy nền như app". Dùng lại giao diện web (Capacitor). Chi phí: tài khoản Apple, thử nghiệm riêng từng hệ, quy trình phát hành. Nên làm **sau** khi giai đoạn A chạy tốt.

**E (tương thích Chronos).** Rất rẻ nếu giao thức đơn giản, và là con đường duy nhất để có **dữ liệu từng bước từ chính Google Maps**. Chỉ Android; mong manh theo Google. Không thay thế A, chỉ bổ sung.

**F (định tuyến ngoại tuyến).** Về lý thuyết giải quyết tính lại tuyến, nhưng cần đồ thị đường nén trên SD, thuật toán A\* trong PSRAM 2 MB và nhiều flash; không nên làm khi flash gần đầy.

## 6. Pin
**Điện thoại, phương án B** (ước tính, chưa đo; pin 4000–5000 mAh ≈ 15–19 Wh):
| Thành phần | Công suất ước tính |
|---|---|
| Màn hình sáng liên tục (độ sáng vừa, OLED/LCD) | 0,4–0,9 W; ngoài nắng tối đa 1,2–2,0 W |
| GPS liên tục | 0,1–0,25 W |
| Vẽ bản đồ/CPU | 0–0,6 W (không vẽ bản đồ trên ĐT thì gần 0) |
| BLE gửi gói nhỏ ~1 Hz | dưới 0,01 W (không đáng kể) |
| **Tổng** | **~0,6–1,6 W bình thường; ~2–3 W nắng gắt, độ sáng cao, máy nóng** |

Tương đương ~**4–10 %/giờ** (trang tối giản, độ sáng thấp) đến **~15–25 %/giờ** (ngoài nắng, vẽ bản đồ). Nên gắn ĐT có sạc USB trên xe (nhưng sạc + nóng nắng làm pin và hiệu năng giảm). **Yếu tố chính là màn hình, không phải Bluetooth.** Chủ đề này cần đo thật bằng một chuyến chạy.

**Thiết bị (A/C):** GPS ATGM336H thường ~20–25 mA ở 3,3 V (≈0,08 W), BLE nối liên tục thêm ~10 mA trung bình; so với đèn nền màn hình thì nhỏ. Thiết bị được nuôi từ 12 V xe nên pin không phải vấn đề (cần kiểm trong lúc tắt máy, nếu thiết bị không tự tắt).

## 7. Đề xuất: phương án G (lai), làm theo giai đoạn
| Giai đoạn | Việc | Ghi chú |
|---|---|---|
| **0. Kiểm tra chắc chắn (ngắn)** | (1) xem sơ đồ: IO33/IO34 có ra được cho GPS; (2) thử Bluefy trên iPhone: thêm biểu tượng, giữ sáng, BLE ổn không; (3) đọc mã ChronosESP32 xem có thể tương thích | 3 việc này quyết định phần còn lại |
| **1. Dẫn đường tối thiểu** | trang web "Dẫn đường" (chỉ lưu trên GitHub Pages, **không nhúng vào flash thiết bị**): chọn điểm đến, tính tuyến bằng bộ định tuyến OSM, nén tuyến, đẩy qua BLE; firmware: đọc NMEA, bám tuyến, mũi tên + khoảng cách + tên đường + tốc độ; màn hình dẫn đường | chạy trên cả Android và iPhone (Bluefy); ĐT có thể tắt sau khi đẩy tuyến |
| **2. Tính lại tuyến và độ tin cậy** | thiết bị báo "lệch tuyến" qua BLE, ĐT (nếu mở) tính lại và đẩy tuyến mới; giữ vị trí bằng tốc độ ECU khi mất GPS | |
| **3. Bản đồ nền (tùy chọn)** | ô JPEG trên SD (nạp qua WiFi do thiết bị phát), thiết bị vẽ ô quanh vị trí + tuyến | cần chỗ flash (mục 8) và nguồn ô hợp lệ |
| **4. Vỏ app thật** | Capacitor dùng lại giao diện, BLE nền + vị trí nền; Android có thể đọc thông báo Google Maps (E) | khi cần "chạy như app thật" |

### Dữ liệu tuyến (thiết kế sơ bộ)
Điện thoại **đơn giản hóa** tuyến (Douglas-Peucker, ~5–10 m) rồi gửi dạng nén: tọa độ dịch theo delta 16 bit; một tuyến 10 km thường chỉ vài trăm điểm, **chừng 1–4 KB**, kèm danh sách ngã rẽ (vị trí, loại mũi tên, tên đường ngắn) ~1–2 KB. Qua BLE (MTU 23–185 byte) mất dưới vài giây. Lưu ở PSRAM, không tốn flash.

## 8. Flash: tốn bao nhiêu, tối ưu thế nào, nới rộng được không
### 8.1 Ước tính cho giai đoạn 1 (chưa đo; đo bằng cách dựng thử khung rỗng rồi `pio run`)
| Thành phần | Ước tính |
|---|---|
| Bộ đọc NMEA (GGA, RMC, kiểm checksum) + khởi tạo UART | 3–5 KB |
| Lưu tuyến, bám tuyến (khoảng cách tới đoạn, tiến độ), phát hiện lệch tuyến, chọn ngã rẽ kế | 6–10 KB |
| Gói tin BLE (nhận tuyến theo mảnh, CRC, trạng thái) trên dịch vụ BLE đã có | 3–5 KB |
| Màn hình dẫn đường: mã vẽ 5–8 KB; **mũi tên** 10–12 biểu tượng 10–15 KB; nhãn chữ 3–6 KB (đã tự bỏ nhãn không dùng, `gen_ui_assets.py`) | 18–29 KB |
| **Tổng giai đoạn 1** | **~30–50 KB** |
| Giai đoạn 3 thêm: tìm ô, đệm ô, vẽ ô (dùng lại tjpgd đã có), trang tải ô lên SD | +15–25 KB |
| Bản đồ vector vẽ trên thiết bị (nếu muốn) | +80–150 KB (**không vừa** trên N4R2) |

Phần web (bản đồ, bộ định tuyến, tìm kiếm) **không tốn flash thiết bị** nếu đặt trên GitHub Pages và lưu đệm bằng service worker. Đừng nhúng thư viện bản đồ vào flash (vài trăm KB).

So với chỗ trống: `esp32s3` còn ~83 KB, `release` ~92 KB. Giai đoạn 1 **vừa khít** và để lại chừng 40–50 KB; giai đoạn 3 vượt giới hạn nếu không giải phóng thêm.

### 8.2 Cách giải phóng flash (theo ghi chú đã có trong docs/12, 20; chưa đo từng mục)
| Cách | Ước tính tiết kiệm | Đánh đổi |
|---|---|---|
| Bỏ mã và nhãn màn hình dọc (`portrait_body.h`, `portrait_pages.h`, nhãn `*_P`; V1.1 không dùng) | tới vài chục KB | mất bản dọc |
| Hạ chất lượng ảnh nền (`JPEG_Q` 93→90 giảm ~6 KB/ảnh; `PG_Q` 85→80 giảm ~11 KB tổng) | ~15–25 KB | ảnh hơi mờ hơn |
| Tắt `FEATURE_USB_NET`, `FEATURE_USB_MIDI` khi không cần | vài chục KB (đo bằng build thử) | mất chế độ USB mạng/MIDI |
| Bỏ ảnh Vision, mDNS | vài KB đến chục KB | |
| Biên dịch `-Os` hoặc LTO cho phần không nóng | có thể 5–10 % mã (≈100–190 KB), **cần đo**, có nguy cơ chậm phần vẽ | cần kiểm tốc độ vẽ |
| Trang web nhúng (`kWeb*` ~105–120 KB): rút còn trang tối thiểu, phần đầy đủ chạy trên GitHub Pages | 40–60 KB | cần mạng khi dùng lần đầu |

### 8.3 Nới rộng flash thật sự
- **Phần cứng hiện tại (N4R2, 4 MB):** bảng phân vùng đã dùng gần hết; còn trống **64 KB** ở cuối (0x3F0000–0x3FFFFF). Chia sẻ cho hai khe chỉ thêm ~32 KB mỗi khe. **Không đáng kể.** Bỏ một khe ứng dụng để có khe 3,9 MB thì mất khả năng cập nhật an toàn có đường lui; phương án "khe lớn + khe cứu hộ nhỏ" làm đổi quy trình cập nhật, rủi ro hỏng thiết bị: **không khuyến nghị**.
- **Đổi module (khuyến nghị nếu cần nhiều hơn):** `ESP32-S3-WROOM-1-N8R2` (8 MB) hoặc **`N16R2` (16 MB)**. Cùng kiểu chân/footprint, PSRAM vẫn quad 2 MB nên **IO35–37 vẫn dùng được** (không đụng `PIN_CHG_CE`, `PIN_BAT_PATH`, `PIN_PWR_HOLD`); tránh các loại **R8** (PSRAM octal chiếm IO35–37, hỏng mạch hiện tại). Nguồn: bảng biến thể và hướng dẫn thiết kế của Espressif. Cần kiểm datasheet bản mới nhất và báo giá trước khi đặt. Với 16 MB có thể chia hai khe ~6 MB và một phân vùng dữ liệu cho ô bản đồ/âm thanh, bỏ hẳn áp lực flash.
- Phải nạp bằng cáp lần đầu khi đổi bảng phân vùng; **thiết bị đã bán bản 4 MB không nâng cấp được**, nên sẽ có hai dòng firmware (4 MB tinh gọn, 16 MB đầy đủ).
- Thẻ SD không giải quyết được flash ứng dụng, nhưng giữ ô bản đồ, tuyến, nhật ký.

## 9. Kiểm thử
- Phần lõi (NMEA, bám tuyến, chọn ngã rẽ, lệch tuyến) viết thuần C++ để chạy trong `tools/pc_tests` (như phần giao thức hiện có), kèm **vết GPS giả** (vòng quay, đường thẳng, nhiễu, mất tín hiệu, đứng yên) và tiêu chí "không bao giờ báo ngã rẽ sai khi đứng yên/nhiễu".
- Mô phỏng giao diện: thêm cảnh dẫn đường vào `tools/ui_preview/sim_shot.cpp`.
- Trên xe: so với Google Maps ở cùng một tuyến, ghi lại khoảng cách báo sớm/muộn.
- Kiểm riêng iPhone/Bluefy và Android/Chrome (BLE, biểu tượng, giữ sáng).

## 10. Điều cần bạn quyết
1. Xác nhận hướng **G (lai)**: bắt đầu bằng A rút gọn (đẩy tuyến + GPS), chưa làm bản đồ nền.
2. Chấp nhận dữ liệu đường từ **OpenStreetMap**, Google chỉ là tùy chọn trên ĐT với khóa API người dùng tự nhập.
3. Có sẵn một iPhone để thử Bluefy (thêm biểu tượng, giữ sáng, BLE) trước khi làm phần giao diện.
4. Cho phép xem sơ đồ chân để chốt GPS ở IO33/IO34, và cân nhắc đổi sang module N16R2 ở lô sau.

## 11. Cập nhật 2026-12-29: chuyển sang **app riêng** (Flutter + Kotlin)
Bạn đã chọn hướng làm **một app riêng** cho dự án, kiểu Chronos nhưng nhúng thêm đọc ECU của mình. Phần này **thay thế** giai đoạn 4 (vỏ Capacitor) ở mục 7 và nâng phương án D thành đường chính; các mục 1–10 vẫn đúng về dữ kiện (ràng buộc iPhone, điều khoản Google, flash, pin).

### 11.1 Quyết định kỹ thuật
| Hạng mục | Chọn | Lý do |
|---|---|---|
| Khung app | **Flutter** (Dart), một mã nguồn cho Android + iPhone | cần đa nền tảng về sau; BLE, bản đồ, giao diện dùng chung |
| Phần chỉ có ở Android | **Kotlin** (kênh nền tảng): `NotificationListenerService` đọc thông báo Google Maps, dịch vụ nền (foreground service) giữ BLE và GPS khi khóa màn hình | Flutter không làm được phần này một mình |
| Lõi giải mã ECU | dùng lại **C++ hiện có** qua `dart:ffi` (cần NDK, đã có r28c) — làm sau; trước mắt giao diện nhận dữ liệu đã giải mã từ thiết bị | tránh viết lại hai bản bộ chấm bố cục |
| Giao thức | BLE dịch vụ NUS có sẵn trên thiết bị (`net/ble_nus.cpp`), cùng khung gói với web (`web/js/`) | thiết bị không phải đổi để app kết nối được |
| Bản đồ phía ĐT | dữ liệu OSM; Google chỉ tùy chọn, **khóa API do người dùng nhập, lưu trong máy, không commit** | điều khoản mục 4 |
| Web PWA | giữ làm bản dự phòng/nạp nhanh, không bỏ | |

### 11.2 Phát hành
- **Android:** APK trên GitHub Releases là dễ nhất. Google Play: phí một lần ~25 USD; tài khoản cá nhân mới có thể phải chạy thử đóng với ≥12 người trong 14 ngày (theo nguồn thứ cấp, chưa đối chiếu tài liệu Google). Bản Play **bỏ quyền đọc thông báo** (xem xét gắt); bản APK ngoài cửa hàng giữ quyền này.
- **iPhone:** cần tài khoản Apple Developer 99 USD/năm và macOS (hoặc CI đám mây). Làm sau Android.

### 11.3 Việc đã làm / sắp làm
| Bước | Nội dung | Trạng thái |
|---|---|---|
| 0a | Cài JDK 17, Flutter, Android SDK, NDK trong WSL; dựng thử APK mẫu | **xong** |
| 0b | Dựng khung app trong `app/` (màn quét BLE, kết nối NUS, nhật ký thô; chưa có dẫn đường) | **xong ở mục này** (xem `app/README.md`) |
| 0c | Việc kiểm tra: IO33/IO34 trên sơ đồ; thử Bluefy trên iPhone (còn cần nếu giữ web); đọc ChronosESP32 | chưa |
| 1 | Màn trạng thái ECU (vòng tua, tốc độ, nhiệt độ…) nhận từ thiết bị qua BLE | chưa |
| 2 | Dẫn đường giai đoạn 1 (mục 7): chọn điểm đến, tuyến OSM, nén, đẩy qua BLE | chưa |
| 3 | Dịch vụ nền Android; đọc thông báo Maps (APK ngoài cửa hàng) | chưa |
| 4 | iPhone: dựng trên macOS đám mây, TestFlight | chưa |

### 11.4 Môi trường dựng (đã có, trong WSL Ubuntu-24.04, không cài gì trên Windows)
JDK 17, Flutter 3.50.4 (Dart 3.14.4), Android SDK 36 + build-tools 36.0.0, NDK r28c. **Chưa có:** Android Studio (cố ý, dùng VS Code + dòng lệnh), công cụ iOS (cần macOS), `adb` bên Windows để nạp vào máy thật, mô phỏng Android.

### 11.5 Trạng thái bản đồ trong app (2026-12-29)
Đã làm (trong `app/lib/map/`, `app/lib/pages/map_page.dart`): bản đồ OSM (flutter_map), vị trí hiện tại, tìm địa điểm (Nominatim), chọn đích (tìm kiếm hoặc giữ lâu trên bản đồ), tính tuyến (OSRM), vẽ tuyến + danh sách ngã rẽ, **đơn giản hóa tuyến (Douglas-Peucker, 8 m) và nén gói R1** (delta 16 bit, danh sách ngã rẽ, CRC16; tuyến thử ~10 km → dưới 3 KB; tuyến 2,3 km ở Hà Nội → 293 byte). Có 8 test (đọc OSRM, đơn giản hóa, khứ hồi mã hóa, sai CRC, tên UTF-8, dịch vụ giả lập). Chạy thử trên emulator Android 14 với GPS giả.

**Chưa làm / hạn chế (đọc trước khi tin):**
- Nút "Đẩy sang thiết bị" chưa hoạt động: firmware chưa có nhận tuyến, GPS, bám tuyến (giai đoạn 1 ở mục 7). Định dạng gói R1 mới có phía app; **phía firmware chưa có bộ giải mã**.
- **Ba dịch vụ công cộng chỉ dùng để phát triển, KHÔNG dùng khi phát hành:** ô bản đồ `tile.openstreetmap.org` (chính sách ô của OSM cấm dùng thương mại/nặng), Nominatim (~1 yêu cầu/giây, bắt buộc User-Agent), OSRM demo (không bảo đảm). Bản phát hành cần nhà cung cấp ô có hợp đồng và máy chủ định tuyến/tìm kiếm riêng (Valhalla/GraphHopper/ORS).
- Chưa có: dẫn đường từng bước trong app, tính lại tuyến khi lệch, điểm đã lưu, tìm theo gần vị trí tốt hơn, bản đồ tối, khóa API Google tùy chọn.
- Chưa thử trên điện thoại thật; GPS emulator là giả.
