# 11. Trang web và giao thức thiết bị – trang

Trạng thái: **web và firmware đều đã có giao thức, kiểm trên máy tính; chưa chạy trên board** (xem mục 6 và `docs/14_ket_noi_va_ram.md`). Mã nguồn ở `web/` và `firmware/MotoECU/src/{link,net}/`.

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
| Khung khác | sửa `LineJsonDecoder`/`LineJsonCodec` (`protocol.js`) và `link/bin_frame.*`; thiết bị báo `codecs` trong `hello` |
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

### Phần bổ sung (web 0.4)
**Bắt tay và quyền.** `hi` có thể kèm `key` (mã ghép nối) và `codec`. `hello` thêm `name` (`MotoECU-XXXX`), `codecs`, `scale`, `auth` và chỉ với máy có quyền: `key` (trang lưu riêng, không đưa vào bản ghi). Đường không được tin (Bluetooth, WiFi nhà) muốn gửi lệnh hay đổi cấu hình phải có mã; thiếu thì nhận `err need_key`, sai nhận `bad_key`, sai 8 lần khóa 30 giây.

**Khung số liệu nhị phân (`codec: "bin1"`)**, xen được với các dòng JSON (byte đầu `0xFF` không bao giờ mở đầu một dòng chữ):
```
FF | loại=1 | dài u8 | ts u32 | n u16 | q u16 | ok u32 | cand u32 | int16 cho mỗi bit ok | CRC-16/CCITT-FALSE (từ loại tới hết dữ liệu)
```
Số nguyên = giá trị × `scale[i]`; mọi số đa byte là little-endian. `q` = số ms dữ liệu đã chờ trong thiết bị (cũng có trong `live` dạng JSON).

**Thông điệp mới:** `stat_get` → `stat{heap,heap_min,heap_big,psram,psram_total,uptime,clients}`; `cfg_get`, `cfg_set{ble,wifi:"off|ap|sta",ssid,pass,usb:"serial|net|midi",reboot}` → `cfg{...,ssid,pass_set,ap_ssid,ap_pass,host,ip,key,reboot_needed}` (mật khẩu WiFi nhà không bao giờ được gửi ngược lại).

`sub.hz` là nhịp mong muốn (tối đa 20); thiết bị gửi mỗi số mới, có thể nhanh hơn tới một phần ba để số không phải nằm chờ.

**Ghép nối bằng QR.** Mã là địa chỉ `<trang>#/pair/n=<tên>&k=<mã>[&s=<WiFi>&p=<mật khẩu>][&h=<máy chủ .local hoặc IP>]`; phần sau `#` không được gửi lên máy chủ, trang đọc xong thì xóa khỏi thanh địa chỉ.

### Lưu trữ trên thiết bị (caps có `"store"`)
Web gửi `{"t":"st","op":"...","rq":N,...}`, thiết bị trả `{"t":"st","op":"...","rq":N,"ok":true|false,...}` (lỗi: `"err":"nostore|bad|nofile|io|busy|big|confirm|unknown"`). Chỉ máy đã có quyền (tin cậy hoặc đúng mã ghép nối) được dùng: dữ liệu này có tên xe và nhật ký chat. Yêu cầu được xếp hàng (4 chỗ) cho luồng `loop()` xử lý vì thẻ SD chung bus SPI với màn hình; đầy thì thiết bị báo `err busy` và web tự thử lại. Mọi thao tác chỉ chạm thẻ nhớ, **không có lệnh nào tới ECU**.
| op | tham số | trả về |
|---|---|---|
| `info` | | `media:"sd"\|"flash"`, `total_mb`, `free_mb`, `veh`, `ses`, `unm`, `rec`, `saved`, `rec_sim`, `save_fail` |
| `veh` | `skip` | tối đa 3 xe, mới nhất trước: `v:[{id,name,ecm,lab,n,last}]`, `more` |
| `ses` | `vid` ("" = chưa ra xe), `skip` | tối đa 5 phiên, mới nhất trước: `s:[{q,r,d,pin,red,sim}]`, `more` |
| `files` | `vid`, `seq` | `f:[{n,s}]` |
| `get` | `vid`, `seq` (0 = tệp cấp xe: vehicle.jsn, profile.jsn, changes.log), `f`, `off` | đoạn tối đa 360 byte: `n`, `size`, `eof`, `crc` (CRC32 của đoạn), `b` (base64) |
| `pin` | `vid`, `seq`, `on` | |
| `del` / `delveh` | `vid` [, `seq`] | từ chối (`busy`) khi đang ghi một phiên |
| `ren` | `vid`, `name` | |
| `fmt` | `confirm:"FORMAT"` | xóa sạch `/MOTOECU` |
| `sim` | `on` | ghi cả phiên ECU mô phỏng |
Tên tệp được kiểm (chỉ chữ, số, `.`, `_`), `vid` chỉ chữ + số, đường dẫn dựng ở phía thiết bị. Web: `Session.stCall()`, `stFile()` (đọc cả tệp, 3 yêu cầu song song, kiểm CRC từng đoạn).

## 4. Các đường truyền

| Id | Trình duyệt | Ghi chú |
|---|---|---|
| `serial` | Chrome/Edge máy tính, Chrome Android bản mới | Cáp USB. Nhanh nhất. Sau khi mở cổng ép `RTS=0, DTR=1` để tránh reset ESP32-S3 |
| `ble` | Chrome (Android, máy tính), **Bluefy trên iPhone** | Dịch vụ kiểu Nordic UART: service `6e400001-b5a3-f393-e0a9-e50e24dcca9e`, ghi vào `…0002…`, thiết bị notify trên `…0003…`. Tên quảng bá bắt đầu bằng `MotoECU` |
| `ws` | mọi trình duyệt | Chỉ chạy khi trang do **chính thiết bị phát** (http) hoặc `localhost`; trang HTTPS bị chặn nội dung hỗn hợp |
| `webusb` | Chrome Android | Thử nghiệm, chưa kiểm chứng. Hỏng nếu Android đã chiếm giao diện CDC |
| `midi` | Chrome/Edge | USB MIDI, SysEx `F0 7D <7 byte thành 8> F7`; thiết bị phải ở chế độ USB `midi` |
| (USB mạng) | mọi trình duyệt | chế độ USB `net`: mở `http://192.168.7.1/`, trang trên thiết bị nối bằng `ws` |
| `sim` | mọi trình duyệt | Thiết bị ảo nói đúng giao thức; banner luôn ghi rõ dữ liệu mô phỏng |
| `replay` | mọi trình duyệt | Phát lại tệp `.jsonl` do trang xuất |

Độ trễ là **ước tính**, chưa đo trên phần cứng. Nút thắt thật là K-line (10400 baud, mỗi lần hỏi đáp khoảng 30–60 ms), nên mọi đường truyền ở trên đều đủ nhanh.

## 5. Triển khai
* Chạy kiểm thử lõi trong CI (`.github/workflows/ci.yml`, job `web`).
* Đăng lên GitHub Pages bằng `.github/workflows/pages.yml` (thư mục `web/`, đường dẫn tương đối nên chạy được dưới `/<tên repo>/`). Có thể chuyển sang Cloudflare Pages sau mà không đổi mã.
* PWA: lần mở đầu tải và lưu đệm toàn bộ tệp, từ lần sau mở được khi không có mạng.

## 6. Phía firmware
| Phần | Tệp |
|---|---|
| Giao thức (C++ thuần, chạy được trên PC) | `src/link/link_server.*`, `bin_frame.*`, `json_min.*` |
| Điều phối các đường, lệnh `:` | `src/net/net_service.*` |
| USB serial/JTAG, console chung | `src/net/console.*` |
| BLE (NimBLE) | `src/net/ble_nus.*` |
| WiFi, máy chủ web, WebSocket | `src/net/wifi_net.*`, `web_server.*` |
| USB mạng và MIDI (TinyUSB) | `src/net/usb_gadget.*`, `usb_ncm.*`, `tinyusb_ncm.c` (mã TinyUSB, MIT) |
| Lưu trữ (thẻ SD / LittleFS) | `src/storage/*` (C++ thuần), `src/storage_hw/*` (SD, LittleFS, bus SPI) |
| Trang web nhúng | `tools/web_pack/pack.py` → `src/web/web_assets.h` (tự sinh, không đưa vào git) |

Kiểm thử đầu-cuối trang web ↔ mã C++ của thiết bị: `make -C tools/pc_tests build/device_native && node tools/web_tests/e2e_link.mjs`.
Bộ tạo QR (`js/core/qr.js`) đối chiếu với zxing-cpp: `node tools/web_tests/qr_dump.mjs | python3 tools/web_tests/qr_check.py`.
`web/vendor/jsqr.js` là jsQR 1.4.0 (Apache-2.0), chỉ tải khi trình duyệt không có `BarcodeDetector`.

## 7. Chưa kiểm chứng
Mọi đường truyền trên phần cứng: Web Serial, BLE (Android, Bluefy), WiFi, USB mạng (đặc biệt trên iPhone), MIDI, WebUSB; độ trễ thật; camera quét QR trên điện thoại thật.
