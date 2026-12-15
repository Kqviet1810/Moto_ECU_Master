#!/usr/bin/env bash
# Cài PlatformIO + pyserial trong WSL Ubuntu (chạy một lần; không cần sudo nếu python3-venv đã có).
set -e
if ! python3 -c "import ensurepip, venv" 2>/dev/null; then
  echo "Thiếu python3-venv. Chạy:  sudo apt update && sudo apt install -y python3-venv"
  exit 1
fi
python3 -m venv "$HOME/.platformio/penv"
"$HOME/.platformio/penv/bin/pip" install -q platformio pyserial pyyaml
"$HOME/.platformio/penv/bin/pio" --version
echo "Xong. Nạp: bash tools/board/flash.sh hwtest"
