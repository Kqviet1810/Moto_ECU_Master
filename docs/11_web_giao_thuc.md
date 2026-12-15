# 11. Trang web và giao thức thiết bị – trang

Trạng thái: **bản đầu, chạy được với thiết bị ảo**. Firmware chưa phát giao thức này (xem mục 6). Mã nguồn ở `web/`.

## 1. Chạy thử

| Cách | Lệnh / địa chỉ |
|---|---|
| Xem ngay, không cần board | mở trang với `?demo` (hoặc `?demo=fault`, `?demo=overheat`) |
| Chạy cục bộ | `cd web` rồi `python -m http.server 8080`, mở `http://localhost:8080/?demo` |
| Kiểm thử lõi (không cần trình duyệt) | `node tools/web_tests/web_tests.mjs` |

Web Serial, Web Bluetooth, WebUSB chỉ hoạt động trên trang **HTTPS** hoặc `localhost`.

## 2. Cấu trúc

```
web/
  index.html, css/app.css, manifest.webmanifest, sw.js     vỏ trang, PWA offline
  js/core/protocol.js      khung + codec (NƠI DUY NHẤT biết cách mã hóa)
  js/core/session.js       phiên: bắt tay, đo trễ (ping/pong), canh mất tín hiệu, danh sách trắng lệnh
  js/core/metrics.js       mô tả chỉ số: tên, đơn vị, thang, ngưỡng cảnh báo
  js/transports/           mỗi đường truyền một tệp; index.js là sổ đăng ký
  js/store/store.js        giá trị mới nhất, lịch sử biểu đồ, nhật ký, bản ghi, cài đặt
  js/ui/                   mỗi trang một tệp (live, chart, dtc, ecu, log, connect, settings)
  knowledge/dtc.json       kho kiến thức mã lỗi (đang trống, bổ sung dần)
```

### Chỗ để phát triển tiếp (đường lui)
| Muốn thêm | Làm gì |
|---|---|
| Đường truyền mới (ví dụ relay Cloudflare) | tạo lớp kế thừa `Transport` (`transports/base.js`), gọi `registerTransport` ở `transports/index.js`. Phiên và giao diện không phải sửa |
| Khung nhị phân nhanh hơn | thêm codec cùng giao diện `{encode, createDecoder}` vào `CODECS` (`protocol.js`); thiết bị báo `codec` trong `hello` |
| Chỉ số mới | thêm một dòng vào `METRICS` (`metrics.js`) và tên vào `metrics` của `hello`; ô trên trang Số liệu thêm vào mảng `TILES` |
| Trang mới | tạo `{id, label, icon, mount(root, ctx)}` rồi thêm vào mảng `pages` ở `main.js` |
| Thu thập dữ liệu | bản ghi đã ở `store.rec` (cùng định dạng tệp xuất). Việc gửi lên máy chủ chưa có, phải có đồng ý của người dùng |
| Lưu bền vững | thay phần `store.rec` bằng IndexedDB |

## 3. Giao thức v1

Mỗi thông điệp là **một đối tượng JSON trên một dòng**, kết thúc `\n`. Khóa `"t"` là loại thông điệp. Loại lạ bị **bỏ qua** (tương thích về sau). Dòng không bắt đầu bằng `{` là log gỡ lỗi của firmware, trang đưa vào Nhật ký, không coi là dữ liệu.

### Thiết bị gửi lên web
```json
{"t":"hello","proto":1,"dev":"MotoECU","fw":"0.1.0","codec":"jsonl","sim":false,
 "metrics":["rpm","ect","iat","tps","map","o2","batt","speed","inj","ign","dtc"],
 "caps":["live","link","dtc"],"hz_max":20,"uptime":1234}

{"t":"live","ts":123456,"n":812,"v":[1650,38.2,31,0,34,0.45,13.7,0,1.4,10,0],"ok":2047,"cand":1056}

{"t":"link","sim":false,"state":"connected","stage":"done","fail":"none","attempt":1,"attempt_max":8,
 "tables":[24,24],"ecm":"39 10 K0 5 0","ecm_label":"","profile":"","layout":"",
 "verdict":"confident","conf":7,"cand":3,"frames":812,"reconn":0,"wake":"A","primary":17}

{"t":"dtc","read":true,"cur":["12-1"],"sto":["13-1"]}
{"t":"pong","id":7,"dts":123460}
{"t":"log","msg":"..."}
{"t":"err","code":"cmd_denied","msg":"..."}
```
* `live.v` theo thứ tự `hello.metrics`. `ok` là mặt nạ bit: bit i = 1 khi chỉ số i **hợp lệ** (bit 0 = ô đầu). Chỉ số không hợp lệ hiện `--`, giá trị trong `v` bị bỏ qua. `cand`: bit i = 1 khi giá trị chỉ là **ứng viên** (chưa đối chiếu xe thật), giao diện gắn dấu `?`.
* Đơn vị chuẩn: °C, km/h, kPa, V, ms, độ, vòng/phút (giống `ui::Data` ở firmware). Đổi °F là việc của trang.
* `ts` là ms từ khi thiết bị bật. `link.state`: `idle|probing|connected|lost|failed`; `stage`: `none|pre|wake|identify|tables|layout|done`; `fail`: `none|stuck|busy|noresp|abort|block`; `verdict`: `none|ambiguous|confident`.
* Mã lỗi dạng `chính-phụ` đúng như ECU Honda trả về (ví dụ `12-1`).
* Khi chưa nối ECU, thiết bị gửi `ok:0` (không có số nào hợp lệ); **không gửi số giả**.

### Web gửi xuống thiết bị
```json
{"t":"hi","proto":1,"client":"web/0.1"}
{"t":"sub","hz":10,"what":["live","link","dtc"]}
{"t":"ping","id":7}
{"t":"cmd","c":"ecu_connect","backend":"kline"}
```
Lệnh cho phép (danh sách trắng): `ecu_connect`, `ecu_disconnect`, `ecu_cancel`, `dtc_read`. **Không có lệnh ghi hay xóa ECU**; thiết bị phải từ chối mọi lệnh khác bằng `err cmd_denied` và mọi lệnh đều đi qua `EcuService` / `SafetyPolicy`, không chạm thẳng vào transport K-line.

### Luồng bắt tay
1. Web mở đường truyền, gửi `hi` (lặp mỗi giây tới khi có `hello`).
2. Thiết bị trả `hello`. Web gửi `sub` rồi `ping`. Thiết bị **chủ động đẩy** `live` theo `hz`, không chờ hỏi từng lần (bớt một vòng trễ).
3. Web ping mỗi 2 giây, hiển thị độ trễ trung vị. Không nhận gì trong 3 giây thì báo "mất tín hiệu" và làm mờ số.

## 4. Các đường truyền

| Id | Trình duyệt | Ghi chú |
|---|---|---|
| `serial` | Chrome/Edge máy tính, Chrome Android bản mới | Cáp USB. Nhanh nhất. Sau khi mở cổng ép `RTS=0, DTR=1` để tránh reset ESP32-S3 |
| `ble` | Chrome (Android, máy tính), **Bluefy trên iPhone** | Dịch vụ kiểu Nordic UART: service `6e400001-b5a3-f393-e0a9-e50e24dcca9e`, ghi vào `…0002…`, thiết bị notify trên `…0003…`. Tên quảng bá bắt đầu bằng `MotoECU` |
| `ws` | mọi trình duyệt | Chỉ chạy khi trang do **chính thiết bị phát** (http) hoặc `localhost`; trang HTTPS bị chặn nội dung hỗn hợp |
| `webusb` | Chrome Android | Thử nghiệm, chưa kiểm chứng. Hỏng nếu Android đã chiếm giao diện CDC |
| `sim` | mọi trình duyệt | Thiết bị ảo nói đúng giao thức; banner luôn ghi rõ dữ liệu mô phỏng |
| `replay` | mọi trình duyệt | Phát lại tệp `.jsonl` do trang xuất |

Độ trễ là **ước tính**, chưa đo trên phần cứng. Nút thắt thật là K-line (10400 baud, mỗi lần hỏi đáp khoảng 30–60 ms), nên mọi đường truyền ở trên đều đủ nhanh.

## 5. Triển khai
* Chạy kiểm thử lõi trong CI (`.github/workflows/ci.yml`, job `web`).
* Đăng lên GitHub Pages bằng `.github/workflows/pages.yml` (thư mục `web/`, đường dẫn tương đối nên chạy được dưới `/<tên repo>/`). Có thể chuyển sang Cloudflare Pages sau mà không đổi mã.
* PWA: lần mở đầu tải và lưu đệm toàn bộ tệp, từ lần sau mở được khi không có mạng.

## 6. Việc firmware còn phải làm (chưa có)
1. Phát `hello/live/link/dtc` và nhận `hi/sub/ping/cmd` trên USB CDC; log gỡ lỗi phải **tách** khỏi dữ liệu (dòng không bắt đầu bằng `{`).
2. Thêm BLE (NimBLE) với dịch vụ như bảng trên.
3. WiFi + WebSocket phục vụ trang nhúng, **mặc định tắt**; sau khi thêm phải chạy lại bài thử K-line (B2) vì có thể lệch thời gian.
4. Phân vùng flash đổi để chứa trang web (LittleFS).
5. Nối lệnh vào `EcuService::postConnect/postDisconnect/postCancel/postRefreshDtc` và dữ liệu từ `EcuService::latest()` (`ui::Data` → mảng `v`, `valid` → `ok`, `candidate` → `cand`).

## 7. Chưa kiểm chứng
Web Serial trên Android Chrome, WebUSB với ESP32-S3, Bluefy trên iPhone, độ trễ BLE trên iPhone, tốc độ thực tế qua từng đường. Cần thiết bị thật.
