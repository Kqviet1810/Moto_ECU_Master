#!/usr/bin/env python3
"""Sinh firmware/MotoECU/src/ui/page_bg_assets.h: bốn ảnh nền 480x320 (JPEG) cho trang Kết nối ECU và trang Cài đặt/Thiết bị,
mỗi trang có hai tông màu (ngọc / xanh dương). Ảnh do người dùng cung cấp, đưa vào firmware nguyên điểm ảnh (chỉ nén JPEG).

  python gen_page_bg.py            (cần PIL; chạy trong WSL: ~/pdfenv/bin/python)
Biến môi trường PG_Q = chất lượng JPEG (mặc định 85).
"""
import io
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
BRAND = os.path.join(HERE, "brand")
OUT = os.path.join(HERE, "..", "..", "firmware", "MotoECU", "src", "ui", "page_bg_assets.h")
Q = int(os.environ.get("PG_Q", "85"))

# (tên mảng, tệp) — thứ tự: [tông][trang]; tông 0 = ngọc, 1 = xanh dương; trang 0 = Kết nối ECU, 1 = Cài đặt / Thiết bị
FILES = [("LINK_T", "bg_link_teal_480.png"), ("SET_T", "bg_set_teal_480.png"),
         ("LINK_B", "bg_link_blue_480.png"), ("SET_B", "bg_set_blue_480.png")]


def jpeg(path):
    im = Image.open(path).convert("RGB")
    assert im.size == (480, 320), (path, im.size)
    b = io.BytesIO()
    im.save(b, "JPEG", quality=Q, subsampling=0, optimize=True)
    return b.getvalue()


def c_array(name, data):
    lines = []
    for i in range(0, len(data), 24):
        lines.append("  " + ",".join("0x%02X" % v for v in data[i:i + 24]))
    return "static const uint8_t %s[] PROGMEM = {\n%s\n};\n" % (name, ",\n".join(lines))


def main():
    out = ["// SINH TỰ ĐỘNG bởi tools/ui_preview/gen_page_bg.py – ĐỪNG sửa tay.\n"
           "// Ảnh nền 480x320 (JPEG nền chuẩn, 4:4:4) của trang Kết nối ECU và Cài đặt, hai tông màu.\n"
           "#pragma once\n#include <stdint.h>\n#ifndef PROGMEM\n#define PROGMEM\n#endif\n\nnamespace pg {\n"]
    total = 0
    for name, fn in FILES:
        data = jpeg(os.path.join(BRAND, fn))
        total += len(data)
        out.append(c_array("JPG_" + name, data))
        print("%-8s %6d byte" % (name, len(data)))
    out.append("struct Bg { const uint8_t* jpg; uint32_t len; };\n"
               "// BG[tông][trang]\n"
               "static const Bg BG[2][2] = {{{JPG_LINK_T, sizeof JPG_LINK_T}, {JPG_SET_T, sizeof JPG_SET_T}},\n"
               "                            {{JPG_LINK_B, sizeof JPG_LINK_B}, {JPG_SET_B, sizeof JPG_SET_B}}};\n"
               "}  // namespace pg\n")
    with open(OUT, "w", encoding="utf8", newline="\n") as f:
        f.write("\n".join(out))
    print("tổng %d byte, chất lượng %d" % (total, Q))


if __name__ == "__main__":
    sys.exit(main())
