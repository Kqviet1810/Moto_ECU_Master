#!/bin/bash
# Dựng bản mô phỏng giao diện màn hình (ui_sim.cpp).
#   tools/ui_preview/build_sim.sh native [LovyanGFX_dir] [thư_mục_build]   -> sim_shot (kiểm tra trên PC)
#   tools/ui_preview/build_sim.sh wasm   [LovyanGFX_dir] [thư_mục_build]   -> ui_sim.wasm + ui_sim.js (cần emcc; xem docs/15)
# LovyanGFX_dir mặc định: .pio/libdeps/esp32s3/LovyanGFX (có sau khi chạy `pio run`).
set -e
MODE=${1:?"native hoặc wasm"}
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
LGFX=${2:-$ROOT/.pio/libdeps/esp32s3/LovyanGFX}
OUT=${3:-$HOME/.cache/ui_sim/$MODE}
[ -d "$LGFX/src/lgfx" ] || { echo "không thấy LovyanGFX ở $LGFX"; exit 1; }
mkdir -p "$OUT/obj"
mkdir -p "$OUT/stub/linux"; [ -f "$OUT/stub/linux/fb.h" ] || : > "$OUT/stub/linux/fb.h"   # Windows/emscripten không có linux/fb.h: chỉ cần để biên dịch common.cpp
SRC=$LGFX/src
FILES=$(for d in lgfx/Fonts/efont lgfx/Fonts/IPA lgfx/Fonts/lvgl lgfx/utility lgfx/v1/lv_font lgfx/v1 lgfx/v1/panel lgfx/v1/touch lgfx/v1/misc; do
  find "$SRC/$d" -maxdepth 1 \( -name "*.c" -o -name "*.cpp" \) 2>/dev/null
done)
# Nền "framebuffer" của LovyanGFX = không cần SDL/màn hình, chỉ cần sprite.
FLAGS="-DLGFX_LINUX_FB -DLGFX_USE_V1 -I$SRC -I$OUT/stub -O1 -w"
case $MODE in
  native)
    CC=${CC:-clang}; CXX=${CXX:-clang++}
    PLAT=$(find "$SRC/lgfx/v1/platforms/framebuffer" -name "*.cpp")
    ;;
  wasm)
    CC=emcc; CXX=em++
    # emscripten không định nghĩa __linux__ → ép nền framebuffer; Panel_fb dùng <linux/fb.h> nên không biên dịch ở đây
    FLAGS="$FLAGS -D__linux__ -DLGFX_NO_FB_PANEL -include cstdlib"
    PLAT=$SRC/lgfx/v1/platforms/framebuffer/common.cpp
    ;;
  *) echo "chế độ lạ: $MODE"; exit 1;;
esac
OBJS=""
for f in $FILES $PLAT; do
  o="$OUT/obj/$(echo "${f#$SRC/}" | tr '/' '_').o"
  OBJS="$OBJS $o"
  if [ ! -f "$o" ] || [ "$f" -nt "$o" ]; then
    case $f in *.c) $CC $FLAGS -c "$f" -o "$o" ;; *) $CXX -std=c++17 $FLAGS -c "$f" -o "$o" ;; esac &
    while [ "$(jobs -r | wc -l)" -ge 8 ]; do sleep 0.05; done
  fi
done
wait
case $MODE in
  native)
    $CXX -std=c++17 $FLAGS "$HERE/sim_shot.cpp" $OBJS -lpthread -o "$OUT/sim_shot"
    $CXX -std=c++17 $FLAGS "$HERE/sim_stream.cpp" $OBJS -lpthread -o "$OUT/sim_stream"
    echo "$OUT/sim_shot  $OUT/sim_stream"
    ;;
  wasm)
    EXPORTS='["_sim_init","_sim_loop","_sim_touch","_sim_rgba","_sim_dirty","_sim_width","_sim_height","_sim_set_override","_sim_set_fail_mode","_sim_force_redraw","_sim_page","_sim_demo","_sim_ecu_state","_sim_last_request","_sim_backlight","_sim_fahrenheit","_malloc","_free"]'
    $CXX -std=c++17 -Os $FLAGS "$HERE/ui_sim.cpp" $OBJS -o "$OUT/ui_sim.js" \
      -sMODULARIZE=1 -sEXPORT_NAME=UiSim -sEXPORTED_FUNCTIONS="$EXPORTS" -sEXPORTED_RUNTIME_METHODS='["HEAPU8","HEAP32"]' \
      -sALLOW_MEMORY_GROWTH=0 -sINITIAL_MEMORY=4MB -sSTACK_SIZE=256KB -sENVIRONMENT=web -sFILESYSTEM=0 -sASSERTIONS=0 -sWASM_BIGINT=0
    echo "$OUT/ui_sim.js"
    ;;
esac
