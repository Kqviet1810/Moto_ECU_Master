#!/bin/bash
# Dựng một chương trình mô phỏng giao diện cho Windows (g++ của scoop, không cần WSL/SDL):
#   bash tools/ui_preview/build_sim_windows.sh [nguồn.cpp] [tên.exe]      (mặc định: sim_stream.cpp sim_stream.exe)
# Ra ~/.cache/ui_sim/win/<tên>.exe. Cần: pio run -e esp32s3 một lần (để có .pio/libdeps/.../LovyanGFX).
set -e
MAIN=${1:-sim_stream.cpp}; EXE=${2:-sim_stream.exe}
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd)
SRC=$ROOT/.pio/libdeps/esp32s3/LovyanGFX/src
B=${UI_SIM_BUILD:-$HOME/.cache/ui_sim/win}
mkdir -p "$B/obj" "$B/stub/linux"; : > "$B/stub/linux/fb.h"   # linux/fb.h giả: chỉ để biên dịch common.cpp
FLAGS="-DLGFX_LINUX_FB -DLGFX_USE_V1 -I$SRC -I$B/stub -I$HERE -O1 -w -D__linux__ -DLGFX_NO_FB_PANEL"
OBJS=""
for f in $(for d in lgfx/Fonts/efont lgfx/Fonts/IPA lgfx/Fonts/lvgl lgfx/utility lgfx/v1/lv_font lgfx/v1 lgfx/v1/panel lgfx/v1/touch lgfx/v1/misc; do find "$SRC/$d" -maxdepth 1 \( -name "*.c" -o -name "*.cpp" \); done) "$SRC/lgfx/v1/platforms/framebuffer/common.cpp"; do
  o="$B/obj/$(echo "${f#$SRC/}" | tr '/' '_').o"; OBJS="$OBJS $o"
  [ -f "$o" ] || { case $f in *.c) gcc $FLAGS -c "$f" -o "$o";; *) g++ -std=c++17 $FLAGS -c "$f" -o "$o";; esac & }
  while [ "$(jobs -r | wc -l)" -ge 8 ]; do sleep 0.05; done
done; wait
g++ -std=c++17 $FLAGS "$HERE/$MAIN" $OBJS -lpthread -o "$B/$EXE"
