#!/usr/bin/env bash
# Dựng bộ công cụ làm APP (Flutter + Android) trong WSL Ubuntu-24.04. Không cài gì lên Windows.
# Chạy một lần trên máy mới:   bash tools/setup/setup_app_tools_wsl.sh
# An toàn chạy lại (bỏ qua phần đã có). Dung lượng ~5 GB, lần đầu mất vài chục phút.
# Phiên bản ghim theo máy gốc (2026-12-29): Flutter 3.50.4, JDK 17 (Temurin), Android SDK 36 / build-tools 36.0.0,
# emulator + ảnh Android 34 (google_apis, x86_64). NDK r28c do Gradle tự tải ở lần dựng đầu.
set -euo pipefail
DEV="$HOME/dev"
FLUTTER_VER="3.50.4"
CMDTOOLS="commandlinetools-linux-11076708_latest.zip"
mkdir -p "$DEV/android-sdk/cmdline-tools" "$DEV/dl"
cd "$DEV/dl"

need() { command -v "$1" >/dev/null || { echo "Thiếu '$1'. Chạy: sudo apt update && sudo apt install -y $2"; exit 1; }; }
need curl curl; need unzip unzip; need xz xz-utils; need git git

echo "== JDK 17"
if [ ! -d "$DEV/jdk17" ]; then
  curl -fsSL 'https://api.adoptium.net/v3/binary/latest/17/ga/linux/x64/jdk/hotspot/normal/eclipse' -o jdk17.tgz
  mkdir -p "$DEV/jdk17" && tar xzf jdk17.tgz -C "$DEV/jdk17" --strip-components=1
fi
export JAVA_HOME="$DEV/jdk17" ANDROID_HOME="$DEV/android-sdk"
export PATH="$DEV/flutter/bin:$JAVA_HOME/bin:$ANDROID_HOME/cmdline-tools/latest/bin:$ANDROID_HOME/platform-tools:$ANDROID_HOME/emulator:$PATH"
java -version 2>&1 | head -1

echo "== Flutter $FLUTTER_VER"
if [ ! -d "$DEV/flutter" ]; then
  curl -fsSL "https://storage.googleapis.com/flutter_infra_release/releases/stable/linux/flutter_linux_${FLUTTER_VER}-stable.tar.xz" -o flutter.tar.xz
  tar xJf flutter.tar.xz -C "$DEV"
fi

echo "== Android cmdline-tools"
if [ ! -d "$ANDROID_HOME/cmdline-tools/latest" ]; then
  curl -fsSL "https://dl.google.com/android/repository/$CMDTOOLS" -o cmdtools.zip
  rm -rf cmdtools_tmp && unzip -q cmdtools.zip -d cmdtools_tmp
  mv cmdtools_tmp/cmdline-tools "$ANDROID_HOME/cmdline-tools/latest"
  chmod +x "$ANDROID_HOME"/cmdline-tools/latest/bin/*
fi

echo "== Android SDK + emulator"
yes | sdkmanager --licenses >/dev/null 2>&1 || true
sdkmanager "platform-tools" "platforms;android-36" "build-tools;36.0.0" "emulator" "system-images;android-34;google_apis;x86_64" 2>&1 | tail -3
if ! avdmanager list avd 2>/dev/null | grep -q pixel_api34; then
  echo no | avdmanager create avd -n pixel_api34 -k "system-images;android-34;google_apis;x86_64" -d pixel_6 --force | tail -1
fi

echo "== Flutter cấu hình"
flutter config --android-sdk "$ANDROID_HOME" --no-analytics >/dev/null 2>&1 || true
flutter config --enable-web >/dev/null 2>&1 || true

echo "== Biến môi trường (~/.bashrc)"
if ! grep -q "tools/setup/app_env.sh\|# OCDDOS app env" "$HOME/.bashrc"; then
  cat >> "$HOME/.bashrc" <<'RC'
# OCDDOS app env
export JAVA_HOME=$HOME/dev/jdk17
export ANDROID_HOME=$HOME/dev/android-sdk
export PATH=$HOME/dev/flutter/bin:$JAVA_HOME/bin:$ANDROID_HOME/cmdline-tools/latest/bin:$ANDROID_HOME/platform-tools:$ANDROID_HOME/emulator:$PATH
RC
fi

echo "== Kiểm tra"
flutter --version 2>&1 | head -2
flutter doctor 2>&1 | grep -E "^\[" || true
echo "XONG. Lưu ý: shell không tương tác (như Claude Code gọi 'bash -lc') KHÔNG đọc ~/.bashrc;"
echo "hãy 'source tools/setup/app_env.sh' trước khi chạy flutter. Emulator cần /dev/kvm: xem docs/23_ban_giao_may_khac.md."
