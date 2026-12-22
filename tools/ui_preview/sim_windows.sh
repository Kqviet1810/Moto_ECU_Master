#!/bin/bash
# Chụp ảnh giao diện trên Windows (g++ của scoop, không cần WSL/SDL): dựng LovyanGFX kiểu framebuffer, chạy sim_screens.cpp,
# ghi PNG vào thư mục ra. Cần: pio run -e esp32s3 một lần (để có .pio/libdeps/.../LovyanGFX), g++, python + pillow.
#   bash tools/ui_preview/sim_windows.sh [thư_mục_ra]      (mặc định: ~/.cache/ui_sim/shots)
set -e
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd)
SRC=$ROOT/.pio/libdeps/esp32s3/LovyanGFX/src
B=${UI_SIM_BUILD:-$HOME/.cache/ui_sim/win}; OUT=${1:-$HOME/.cache/ui_sim/shots}
mkdir -p "$B/obj" "$B/stub/linux" "$OUT"; : > "$B/stub/linux/fb.h"   # linux/fb.h giả: chỉ để biên dịch common.cpp
FLAGS="-DLGFX_LINUX_FB -DLGFX_USE_V1 -I$SRC -I$B/stub -I$HERE -O1 -w -D__linux__ -DLGFX_NO_FB_PANEL"
OBJS=""
for f in $(for d in lgfx/Fonts/efont lgfx/Fonts/IPA lgfx/Fonts/lvgl lgfx/utility lgfx/v1/lv_font lgfx/v1 lgfx/v1/panel lgfx/v1/touch lgfx/v1/misc; do find "$SRC/$d" -maxdepth 1 \( -name "*.c" -o -name "*.cpp" \); done) "$SRC/lgfx/v1/platforms/framebuffer/common.cpp"; do
  o="$B/obj/$(echo "${f#$SRC/}" | tr '/' '_').o"; OBJS="$OBJS $o"
  [ -f "$o" ] || { case $f in *.c) gcc $FLAGS -c "$f" -o "$o";; *) g++ -std=c++17 $FLAGS -c "$f" -o "$o";; esac & }
  while [ "$(jobs -r | wc -l)" -ge 8 ]; do sleep 0.05; done
done; wait
g++ -std=c++17 $FLAGS "$HERE/${UI_SIM_MAIN:-sim_screens.cpp}" $OBJS -lpthread -o "$B/sim_screens.exe"
rm -f "$OUT"/*.ppm "$OUT"/*.png; "$B/sim_screens.exe" "$OUT"
python - "$OUT" <<'P'
import sys,glob
from PIL import Image
for f in glob.glob(sys.argv[1] + '/*.ppm'): Image.open(f).save(f[:-4] + '.png')
P
echo "ảnh: $OUT"
