# 17. Kết quả đo trên xe thật (2026-12-17, tối) và việc dở

Đây là lần đầu có byte thật từ ECU. Người dùng nối board vào xe Honda, ECU **K2CF-VA1-V01**, qua WiFi. Claude đọc vết bằng
`node tools/dev/devlink.mjs trace` (docs/13 mục 6). Vết nằm ở `~/.motoecu-traces/` trên máy người dùng, **không đưa vào repo**.
Hãng/đời xe người dùng chưa trả lời (đã hỏi hai lần): hỏi lại khi tới lúc.

## 1. Điều kiện làm việc
- Phải **bật khóa điện** (ECU tắt thì không có phản hồi, thậm chí không có echo trên dây K).
- Bản chạy: `fw-0.4.0` (môi trường `esp32s3`), nạp bằng DevLink hoặc cáp. WiFi kiểu STA; địa chỉ IP, mã DevLink và mã ghép web
  **không ghi vào repo** (mã ghép lấy từ lệnh `:pair` trên Serial; mã DevLink khác với mã ghép của web).
- WebSocket của trang web cần mã ghép (`need_key` nếu thiếu). Khung đến dạng Blob, đọc bằng `.text()`.
- Muốn bấm kết nối ECU từ máy: gửi lệnh `ecu_connect` qua WS (đã có mã ghép). Người dùng cũng bấm được trên trang web.
- Đã sửa: `setup()` từng **treo khi chưa có hiệu chỉnh cảm ứng** (`runCalibration()` chặn), nên web không bấm kết nối được khi
  chưa cắm màn. Nay bỏ qua và dùng giá trị mặc định (commit `d7e5ecc`). Hiệu chỉnh vẫn gọi được từ giao diện.
- Cấu hình `realKline` được lưu: **trước khi tháo board khỏi xe, đưa về chế độ DEMO**.

## 2. Giao thức đã thấy trên dây
- Hỏi: `72 LEN 71 TABLE CS` (tổng mọi byte của khung hợp lệ ≡ 0 mod 256). Đáp: `02 LEN 71 TABLE dữ liệu… CS`. Dây K đơn nên thấy
  cả echo của khung gửi.
- Đánh thức (wake) thành công ngay lần đầu. Đọc mã lỗi: `72 05 74 01 14` và `72 05 73 01 15` → **không có mã lỗi**.
- ECM id đọc được từ bảng 0x00. Bộ dò (`prober.cpp`) đọc mỗi bảng **một lần** rồi chỉ lưu trạng thái và độ dài; sau đó firmware chỉ
  hỏi bảng 0x17. Nên các bảng khác chỉ có **một mẫu mỗi lần kết nối** (hạn chế cần sửa, mục 5).

## 3. Các bảng có trong ECU này
| Bảng | Độ dài dữ liệu | Ghi chú |
|---|---|---|
| 0x00 | ECM id | |
| 0x17 | 19 byte (d0..d18) | bảng chính, sống |
| 0x20 | 3 | tắt máy `6E 80 00` → nổ máy `3D 80 00` (byte 0 đổi) |
| 0x67 | 19 | toàn 0, **không** phải bản sao của 0x17 |
| 0x70 | 3 | toàn 0 |
| 0xD0 | 23 | byte 11–12 = `0B B8` (=3000) khi nổ máy; byte 19–20 = FF FF |
| 0xD1 | 6 | `00 00 00 04 00 10` (khóa bật, tắt máy), `00 00 00 04 01 10` (nổ máy): **byte 4 = cờ máy đang chạy**; byte 3 (`04`) và byte 5 (`10`) chưa rõ |
| 0x10,11,12,13,21,60,61,63,71 | rỗng | **không có bảng MAP**: ECU này không có cảm biến MAP |

## 4. Giải mã bảng 0x17 (độ tin cậy)
| Byte | Nội dung | Mức |
|---|---|---|
| d0–d1 | RPM (16 bit) | khớp hợp lý (cầm chừng, tăng ga); **chưa có đồng hồ vòng tua để đối chiếu** |
| d2 | điện áp TPS = d×5/255 | hợp lý, chưa đối chiếu |
| d3 | TPS % = d×0,5 | hợp lý, chưa đối chiếu |
| d4, d5 | điện áp ECT và nhiệt độ ECT = d−40 | hợp lý với máy nguội/ấm |
| d6, d7 | điện áp IAT và nhiệt độ IAT = d−40 | hợp lý, **chưa xác nhận** |
| d8, d9 | nhiệt độ dầu (EOT): đọc **FF FF** | cảm biến không lắp, **không phải MAP** (đã loại: không có bảng MAP) |
| d10 | điện áp ắc quy = d/10 | **chắc chắn**: ~11,7 V lúc nghỉ (ắc quy yếu), ~14 V khi sạc |
| d11–d12 | thời gian phun | thang chưa chốt: 0,004 ms hay 0,005 (÷200) hay 1/256 |
| d13 | góc đánh lửa = d×0,5−64 | công thức khớp tài liệu nhưng 52° ở 3600 v/p **đáng ngờ** |
| d14 | byte chế độ / fast-idle | giả thuyết: bit 7 = hết chế độ cầm chừng nhanh; quan sát 135 (tắt máy), 104 (cầm chừng nguội), 84 (ga mở), 114 (đang tăng ga); dự đoán 128 khi máy ấm. Chưa kiểm |
| d15 | **tốc độ km/h** | **xác nhận một điểm**: bánh sau quay tự do, đỉnh 26, đúng số đồng hồ 26 km/h, tụt dần khi nhả ga. Cần thêm điểm thứ hai (~10 km/h) để loại sai hệ số |
| d16–d18 | luôn 0 | chưa có nghĩa |

Đã sửa trong mã (commit cùng bản bàn giao này): `profile_db.cpp` bố cục `kK2c17` đổi tốc độ từ d14 sang **d15**; `ecu_sim.py`
mô phỏng cũng ghi tốc độ ở d15.
Chưa sửa (đợi người dùng đồng ý): nhãn d8/d9 nên là "nhiệt độ dầu" (hiện "không có" khi FF), chứ không phải MAP như bố cục K2C đã khai.

## 5. Việc dở (theo thứ tự nên làm)
1. **Chân chống**: mọi mẫu 0xD1 đều lấy lúc xe **chống chân**. Cần một lần ghi vết lúc xe **nhấc chân chống**, máy cầm chừng, giữ phanh,
   rồi so byte 3 và 5 của 0xD1 (và byte 0 của 0x20). Người dùng đang chuẩn bị. Cách làm: kết nối lại bằng WS (`ecu_disconnect` rồi
   `ecu_connect`), chạy `node tools/dev/devlink.mjs trace --seconds 40 --quiet` song song.
2. **Hiệu chuẩn hai điểm tốc độ** và các số khác: dùng `trace --ref rpm=…,ect=…,vbat=…` kèm số đọc độc lập (đồng hồ, máy chẩn đoán).
   Chưa có số RPM/TPS độc lập. Kiểm d14 = 0x80 khi máy ấm; thang INJ; công thức IGN.
3. **Firmware (đợi người dùng đồng ý)**: hỏi liên tục bảng 0x20, 0xD1 (có thể 0xD0) để theo dõi biến thiên; đổi nhãn d8/d9; giải d14.
   Flash còn ít (docs/12 mục 4.0), cân nhắc trước.
4. Tìm vị trí cảm biến O2 (chưa thấy trong bảng nào); bảng 0x20/0xD0 có thể liên quan.
5. Cập nhật `web/knowledge/vehicles.json` nếu sửa bố cục trong firmware (có kiểm thử đối chiếu), và ghi mức bằng chứng ở
   `docs/05_dac_ta_giao_thuc_honda_kline.md`.

## 6. Việc phần cứng/môi trường khác còn mở
- **Thẻ SD 8 GB là hàng giả** (CID: MID 0x00, tên "APPSD", số seri 88888888): ghi bị từ chối (phản hồi dữ liệu 0x0D), bộ đọc
  Windows báo "No Media". Người dùng đã dừng việc này. Mua thẻ hãng (SanDisk/Samsung/Kingston 8–32 GB). Thử thẻ mới an toàn:
  chỉ đọc trước, ghi **một** sector xa đầu thẻ, dừng ngay nếu lỗi, định dạng sau cùng. Công cụ ở `hwtest`: `sdprobe`,
  `sdwrite yes`, `sdtry yes`, `sdformat yes`, `sdmulti`, `msc yes` (biến board thành đầu đọc USB). Đừng lặp lại thao tác ghi khi
  lần đầu đã lỗi (người dùng đã bực vì thẻ biến mất khỏi đầu đọc).
- Màn hình vẫn trắng (docs/12 mục 5); khi cắm lại phải hiệu chỉnh cảm ứng.
- Ắc quy xe yếu (11,7 V lúc nghỉ); board từng mất nguồn USB tự nhiên (docs/12 mục 4.1).
- Công cụ: `make` chưa cài trên máy này, các bộ kiểm thử PC (`dut_runner.exe`, `unit_tests.exe`) dựng bằng `g++` (dựng lại sau khi đổi
  bố cục, kẻo mô phỏng dùng bản cũ). Kết quả cuối: 375 mô phỏng + 978 unit đạt. `pio` ở `C:\Users\vietk\.platformio\penv\Scripts\pio.exe`,
  đặt `PYTHONUTF8=1` khi in tiếng Việt từ Python. Máy này Smart App Control **tắt** nên PlatformIO chạy thẳng trên Windows.
- Máy kia (người dùng làm 2 máy): nhánh `setup-platformio` đã được rebase lên 4 commit của máy kia (`9252180`).
