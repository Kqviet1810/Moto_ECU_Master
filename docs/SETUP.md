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
