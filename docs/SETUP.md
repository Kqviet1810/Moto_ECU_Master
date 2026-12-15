# Cài môi trường lập trình (Windows)

## Máy mới
1. Cài **Git** và **VS Code**.
2. `git clone https://github.com/Kqviet1810/Moto_ECU_Master`
   Đặt ngoài OneDrive/Google Drive, đường dẫn không dấu, không khoảng trắng (ví dụ `D:\Projects\`).
3. Đặt tên cho Git (một lần mỗi máy):
   `git config --global user.name "..."` và `git config --global user.email "..."`
4. Mở thư mục bằng VS Code, đồng ý cài extension **PlatformIO** được gợi ý.
5. Bấm **Build** (✓ ở thanh dưới). Lần đầu cần mạng để tải bộ công cụ.

## Nạp và xem log
Cắm board qua USB-C, bấm **Upload** (→) rồi **Serial Monitor** (115200).
Nếu không nạp được: giữ BOOT, nhấn RESET, thả BOOT, rồi Upload lại.

## Bộ test trên PC (không cần board)
Trong WSL Ubuntu, cần `g++`, `make`, `python3`:

    cd tools/pc_tests && make test

GitHub Actions cũng tự build firmware và chạy bộ test này sau mỗi lần push.

## Làm việc trên 2 máy
* Bắt đầu: `git pull`.
* Trước khi rời máy: commit rồi `git push`.

## Nếu Windows chặn PlatformIO
Lỗi "An Application Control policy has blocked this file" là do **Smart App Control** chặn file
không có chữ ký số (`pio.exe`, có thể cả trình biên dịch).
Kiểm tra tại Windows Security → App & browser control → Smart App Control.

## Cách đã dùng khi Smart App Control chặn PlatformIO: build và nạp trong WSL
Windows 11 có thể chặn `pio.exe` (file không có chữ ký). Cách không phải tắt Smart App Control:

1. **Một lần**, PowerShell quản trị:
   `wsl --install -d Ubuntu-24.04` (nếu chưa có), rồi `winget install --exact dorssel.usbipd-win`.
2. Trong Ubuntu (WSL), tại thư mục repo (`/mnt/d/...` hoặc clone riêng trong WSL):
   `bash tools/board/install_wsl.sh`
3. **Mỗi board (một lần)**, PowerShell quản trị: `usbipd list` → ghi BUSID của thiết bị `303a:1001`, rồi
   `usbipd bind --busid <BUSID>`.
   Trong Ubuntu, một lần: `sudo usermod -aG dialout $USER` rồi đóng và mở lại WSL (`wsl --shutdown`).
4. **Mỗi lần cắm board**, PowerShell thường (để chạy nền): `usbipd attach --wsl --busid <BUSID> --auto-attach`.
5. Nạp: `bash tools/board/flash.sh hwtest` (hoặc `headless`, `esp32s3`).
6. Chạy lệnh test: `~/.platformio/penv/bin/python tools/board/serial_cmd.py all`
   (`--yes` cho lệnh cần xác nhận như `pinscan`, `--watch 30` để chỉ đọc log).

Ghi chú: chỉ cổng `/dev/ttyACM0` xuất hiện sau bước 4. Nếu board tắt rồi bật lại, `--auto-attach` tự gắn lại.
