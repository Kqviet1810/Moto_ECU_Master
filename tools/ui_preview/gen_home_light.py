#!/usr/bin/env python3
"""Sinh firmware/MotoECU/src/ui/home_light_assets.h: ảnh nền trang chủ kiểu sáng (Apple) 480x320.

Nguồn: brand/home_light_ref.png (1440x960 = 3,0x màn hình, do người dùng đưa). Ảnh có sẵn logo, khẩu hiệu, bóng xe, bốn ô (cả chữ và biểu tượng)
và dòng chữ chân trang. Phần **động** được xóa khỏi ảnh (tô lại đúng màu nền) để firmware tự vẽ: viên thuốc trạng thái (chấm + chữ),
biểu tượng WiFi, Bluetooth và đồng hồ. Thu nhỏ đúng 3:1 bằng BOX rồi nén JPEG nền chuẩn 4:4:4.

  PYTHONUTF8=1 ~/pdfenv/bin/python gen_home_light.py        (PG_Q = chất lượng JPEG, mặc định 90)
"""
import io
import os

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "brand", "home_light_ref.png")
OUT = os.path.join(HERE, "..", "..", "firmware", "MotoECU", "src", "ui", "home_light_assets.h")
Q = int(os.environ.get("PG_Q", "90"))
WHITE = (255, 255, 255)

# vùng động (toạ độ ảnh 1440x960): (x0, y0, x1, y1, màu tô)
CLEAR = [
    (30, 14, 336, 86, WHITE),     # viên thuốc trạng thái: code tự vẽ lại viên thuốc có độ rộng theo chữ
    (1100, 20, 1172, 80, WHITE),  # WiFi
    (1196, 20, 1268, 80, WHITE),  # Bluetooth
    (1292, 20, 1424, 80, WHITE),  # đồng hồ
]


def main():
    im = Image.open(SRC).convert("RGB")
    assert im.size == (1440, 960), im.size
    for x0, y0, x1, y1, c in CLEAR:
        im.paste(c, (x0, y0, x1, y1))
    sm = im.resize((480, 320), Image.BOX)
    b = io.BytesIO()
    sm.save(b, "JPEG", quality=Q, subsampling=0, optimize=True)
    data = b.getvalue()
    lines = ["  " + ",".join("0x%02X" % v for v in data[i:i + 24]) for i in range(0, len(data), 24)]
    with open(OUT, "w", encoding="utf8", newline="\n") as f:
        f.write("// SINH TỰ ĐỘNG bởi tools/ui_preview/gen_home_light.py – ĐỪNG sửa tay.\n"
                "// Ảnh nền trang chủ kiểu sáng 480x320 (JPEG nền chuẩn 4:4:4). Phần động (viên thuốc trạng thái, WiFi, Bluetooth, đồng hồ) đã xóa khỏi ảnh.\n"
                "#pragma once\n#include <stdint.h>\n#ifndef PROGMEM\n#define PROGMEM\n#endif\n\nnamespace hl {\n"
                "static const uint8_t JPG[] PROGMEM = {\n%s\n};\n"
                "static const uint32_t JPG_LEN = sizeof JPG;\n}  // namespace hl\n" % ",\n".join(lines))
    print("JPEG %d byte (q=%d)" % (len(data), Q))


if __name__ == "__main__":
    main()
