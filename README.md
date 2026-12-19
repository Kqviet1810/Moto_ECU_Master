# MOTRIX – Moto ECU Master

**Máy đọc và chẩn đoán ECU xe máy cầm tay**, tự thiết kế từ mạch in đến phần mềm: ESP32-S3, màn cảm ứng 3,5 inch 480×320,
đọc ECU qua dây K-line, xem được cả trên điện thoại. Giao diện tiếng Việt.

> Đây là dự án thử nghiệm, đang phát triển. Thiết bị **chỉ đọc** ECU: không ghi, không xóa mã lỗi, không can thiệp vào xe.

<p align="center">
  <img src="docs/pcb/3D_Moto-ECU-Master_2026-12-19.png" width="460" alt="Ảnh dựng 3D bo mạch Moto ECU Master">
</p>

## Thiết bị làm được gì

- **Tự nhận diện ECU** Honda trên K-line: đánh thức, đọc mã ECM, dò các bảng dữ liệu rồi chọn cách giải mã phù hợp.
  Người dùng không phải chọn đời xe.
- **Số liệu thời gian thực:** vòng tua, tốc độ, nhiệt độ máy, nhiệt độ khí nạp, độ mở bướm ga, điện áp ắc quy, biểu đồ 60 giây,
  ngưỡng cảnh báo tự đặt.
- **Đọc mã lỗi**, chạm vào từng mã để xem mô tả (mô tả chỉ để tham khảo).
- **Lưu phiên đo** theo từng xe vào thẻ nhớ hoặc bộ nhớ trong.
- **Kết nối điện thoại và máy tính** qua Bluetooth, WiFi hoặc USB, ghép nối bằng mã QR.
- **Màn ngang hoặc dọc**, giao diện tối hoặc sáng, một nút bấm làm phím chức năng.
- **Công cụ cho người phát triển:** nạp code và xem vết trao đổi với ECU qua WiFi, bộ mô phỏng giao diện chạy trên máy tính.

## Giao diện

| Trang chủ | Số liệu |
|---|---|
| <img src="docs/images/trang-chu.png" width="400" alt="Trang chủ"> | <img src="docs/images/so-lieu.png" width="400" alt="Màn số liệu"> |
| **Mã lỗi** | **Cài đặt** |
| <img src="docs/images/ma-loi.png" width="400" alt="Giải thích mã lỗi"> | <img src="docs/images/cai-dat.png" width="400" alt="Cài đặt"> |

*Ảnh chụp từ bộ mô phỏng, số liệu trong ảnh là dữ liệu giả.*

Xem thử ngay trang web dùng trên điện thoại, không cần thiết bị:
**<https://kqviet1810.github.io/Moto_ECU_Master/?demo>**

## Trạng thái hiện tại

| Hạng mục | Tình trạng |
|---|---|
| Đọc K-line trên xe thật | **Đã đọc được** một ECU Honda (K2CF-VA1-V01), chi tiết ở [docs/17](docs/17_ket_qua_xe_that.md) |
| Điện áp ắc quy | Đã xác nhận |
| Tốc độ | Mới xác nhận một điểm (26 km/h), cần thêm điểm thứ hai |
| Vòng tua, bướm ga, nhiệt độ | Giá trị hợp lý, **chưa đối chiếu** với thiết bị đo độc lập |
| Thời gian phun, góc đánh lửa | **Chưa chốt** công thức |
| Giao diện mới | Đã nạp lên bo mạch, đang thử. Chưa chạy lại trên xe |
| CAN (dòng xe khác, Yamaha) | Có sẵn phần cứng, **phần mềm chưa hỗ trợ** |

## Phần cứng

| Khối | Linh kiện |
|---|---|
| Vi điều khiển | ESP32-S3-WROOM-1-N4R2 (4 MB flash, 2 MB PSRAM) |
| Màn hình | TFT 3,5 inch 480×320 (ST7796U), cảm ứng điện trở (XPT2046) |
| Giao tiếp xe | K-line L9637D, CAN SN65HVD230, bảo vệ quá áp và xung nhiễu |
| Nguồn | 12 V từ xe (XL1509 xuống 5 V, SY8089 xuống 3,3 V) hoặc USB-C; có sẵn mạch sạc pin Li-Po (TP4056A), bản đầu chạy không pin |
| Lưu trữ và đo | Khe microSD, EEPROM AT24C02, INA219, ADS1115 |

### Sơ đồ nguyên lý

[![Sơ đồ nguyên lý](docs/schematic/SCH_Moto-ECU-Master_2026-12-19.png)](docs/schematic/SCH_Moto-ECU-Master_2026-12-19.pdf)

Bản đầy đủ: [SCH_Moto-ECU-Master_2026-12-19.pdf](docs/schematic/SCH_Moto-ECU-Master_2026-12-19.pdf) ·
bảng chân: [docs/08](docs/08_so_do_2026-12-15.md)

### Mạch in

| Lớp trên | Lớp dưới |
|---|---|
| <img src="docs/pcb/PCB_lop-tren_2026-12-19.png" width="300" alt="Lớp trên"> | <img src="docs/pcb/PCB_lop-duoi_2026-12-19.png" width="300" alt="Lớp dưới"> |

Bản vẽ lắp ráp và khoan: [PCB_Moto-ECU-Master_2026-12-19.pdf](docs/pcb/PCB_Moto-ECU-Master_2026-12-19.pdf)

## Phần mềm

**Build và nạp** (PlatformIO; hướng dẫn cài đặt và cách nạp qua WSL ở [docs/SETUP.md](docs/SETUP.md)):

    pio run -e esp32s3 -t upload

**Xem giao diện trên máy tính**, không cần bo mạch ([docs/15](docs/15_demo_man_hinh.md)):

    bash tools/ui_preview/build_sim.sh native
    node tools/ui_preview/serve.mjs        # mở http://localhost:8090

**Kiểm thử:**

    cd tools/pc_tests && make test

## Cấu trúc thư mục

| Thư mục | Nội dung |
|---|---|
| [firmware/MotoECU](firmware/MotoECU) | Chương trình cho ESP32-S3: giao diện, giao thức K-line, dò ECU, lưu trữ, kết nối |
| [web](web) | Trang web cho điện thoại và máy tính |
| [tools](tools) | Bộ mô phỏng giao diện, giả lập ECU, kiểm thử, công cụ nạp không dây |
| [docs](docs) | Sơ đồ, mạch in, kết quả đo, tài liệu kỹ thuật |
| [ECU_RESEARCH](ECU_RESEARCH) | Ghi chép nghiên cứu giao thức ECU |

**Tài liệu chính:** [Kết quả đo trên xe thật](docs/17_ket_qua_xe_that.md) · [Trạng thái và việc đang dở](docs/12_ban_giao_viec_dang_do.md) ·
[Giao thức trang web](docs/11_web_giao_thuc.md) · [Kết nối và bộ nhớ](docs/14_ket_noi_va_ram.md) ·
[Nạp và đọc không dây](docs/13_devlink.md) · [Đo thử bo mạch](docs/09_test_board.md)

## Lưu ý an toàn

- Đấu nối vào xe là việc bạn tự chịu trách nhiệm. Cắm sai chân hoặc chập dây có thể làm hỏng ECU, thiết bị hoặc hệ thống điện của xe.
- Số liệu và mô tả mã lỗi **chỉ để tham khảo**, không thay cho sổ sửa chữa và thợ có chuyên môn.
- Dự án độc lập, không liên kết với Honda, Yamaha hay bất kỳ hãng xe nào. Tên hãng chỉ dùng để nói về khả năng tương thích.
