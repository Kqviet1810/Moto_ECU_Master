#!/usr/bin/env bash
# Build và nạp một môi trường PlatformIO lên board trong WSL (xem docs/SETUP.md, mục "Nếu Windows chặn PlatformIO").
#   bash tools/board/flash.sh hwtest        # hoặc: headless, esp32s3
set -e
ENV_NAME=${1:?"cần tên env: hwtest | headless | esp32s3"}
PORT=${2:-/dev/ttyACM0}
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
PIO=${PIO:-$HOME/.platformio/penv/bin/pio}
# Build trong thư mục của WSL (nhanh hơn nhiều so với /mnt/d)
export PLATFORMIO_BUILD_DIR=${PLATFORMIO_BUILD_DIR:-$HOME/.cache/pio-build/moto}
for i in $(seq 1 20); do [ -e "$PORT" ] && break; sleep 1; done
[ -e "$PORT" ] || { echo "Không thấy $PORT: kiểm tra usbipd attach (docs/SETUP.md)"; exit 1; }
cd "$ROOT"
"$PIO" run -e "$ENV_NAME" -t upload --upload-port "$PORT"
