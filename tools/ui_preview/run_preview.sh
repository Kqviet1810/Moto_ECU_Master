#!/bin/bash
# Build + chụp ảnh giao diện trên PC. Dùng: tools/ui_preview/run_preview.sh /đường/dẫn/LovyanGFX /thư/mục/ra
set -e
LGFX=${1:?"cần đường dẫn LovyanGFX"}; OUT=${2:?"cần thư mục ra"}
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$OUT/build" "$OUT/shots"
cd "$OUT/build"
cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS=-O1 -DLGFX_DIR="$LGFX" "$HERE" >/dev/null
make -j8 2>&1 | grep -E "error|warning" || true
./preview "$OUT/shots" | tee "$OUT/preview.log" | grep -E "FAIL|CHECK"
python3 -I - "$OUT/shots" <<'PY'
import sys, glob
from PIL import Image
for f in glob.glob(sys.argv[1] + "/*.ppm"):
    Image.open(f).resize((960, 640), Image.NEAREST).save(f[:-4] + ".png")
PY
