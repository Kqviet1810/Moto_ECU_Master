#!/usr/bin/env bash
# Bật emulator Android không cửa sổ trong WSL, chờ khởi động xong. Dùng: bash tools/setup/emulator_start.sh
# Cần /dev/kvm ghi được. Nếu không: chạy TỪ WINDOWS (PowerShell): wsl.exe -d Ubuntu-24.04 -u root chmod 666 /dev/kvm
# (chỉ có hiệu lực đến khi WSL khởi động lại). Cần ~3 GB RAM trống; khởi động nguội ~75 s, sau đó chờ thêm ~60 s mới ổn.
set -e
source "$(dirname "$0")/app_env.sh"
[ -w /dev/kvm ] || { echo "Không ghi được /dev/kvm (xem chú thích đầu file)"; exit 1; }
(setsid nohup emulator -avd pixel_api34 -no-window -no-audio -no-boot-anim -no-snapshot -gpu swiftshader_indirect -memory 3072 -cores 4 > "$HOME/emu.log" 2>&1 &)
for i in $(seq 1 60); do sleep 5; [ "$(adb shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" = 1 ] && break; done
sleep 60
echo "Emulator sẵn sàng. Chụp màn hình: adb exec-out screencap -p > shot.png . Tắt: adb emu kill"
