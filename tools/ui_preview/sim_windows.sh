#!/bin/bash
# Chụp ảnh giao diện trên Windows (g++ của scoop, không cần WSL/SDL): dựng LovyanGFX kiểu framebuffer, chạy sim_screens.cpp,
# ghi PNG vào thư mục ra. Cần: pio run -e esp32s3 một lần (để có .pio/libdeps/.../LovyanGFX), g++, python + pillow.
#   bash tools/ui_preview/sim_windows.sh [thư_mục_ra]      (mặc định: ~/.cache/ui_sim/shots)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
B=${UI_SIM_BUILD:-$HOME/.cache/ui_sim/win}; OUT=${1:-$HOME/.cache/ui_sim/shots}
mkdir -p "$OUT"
bash "$HERE/build_sim_windows.sh" "${UI_SIM_MAIN:-sim_screens.cpp}" sim_screens.exe
rm -f "$OUT"/*.ppm "$OUT"/*.png; "$B/sim_screens.exe" "$OUT"
python - "$OUT" <<'P'
import sys,glob
from PIL import Image
for f in glob.glob(sys.argv[1] + '/*.ppm'): Image.open(f).save(f[:-4] + '.png')
P
echo "ảnh: $OUT"
