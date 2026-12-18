#!/usr/bin/env python3
"""Sinh firmware/MotoECU/src/ui/brand_assets.h: logo MOTRIX + màn chào, dựng từ bản thiết kế brand/motrix_splash_ref.png.

Mỗi ảnh là "mặt nạ 4 lớp màu": một byte/điểm = (lớp << 6) | alpha 6 bit. Lớp 0 trắng, 1 xanh lơ (màu thương hiệu), 2 bóng xe mờ,
3 xám nhạt. Firmware tô màu từng lớp lúc vẽ (màn chào: màu cố định theo bản thiết kế; logo trong ứng dụng: màu theo giao diện sáng/tối).
Mỗi ảnh chia thành các dải <= BAND_MAX_BYTES, nén DEFLATE từng dải, giải vào vùng đệm dùng chung với nhãn (không tốn thêm RAM).

Chữ nhỏ (khẩu hiệu, FW, MOTRIX TECH, "Khởi tạo hệ thống...") dựng lại bằng phông Barlow cho nét gọn ở cỡ nhỏ;
logo (chữ M, bóng xe, chữ MOTRIX, biểu tượng xe) lấy thẳng từ bản thiết kế.

Chạy:  python3 tools/ui_preview/gen_brand_assets.py [--out file.h] [--preview-dir thư_mục]
Cần:   pip install pillow numpy
"""
import argparse
import os
import zlib

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
REF = os.path.join(HERE, "brand", "motrix_splash_ref.png")
FONT_DIR = os.path.join(HERE, "fonts")
OUT = os.path.join(HERE, "..", "..", "firmware", "MotoECU", "src", "ui", "brand_assets.h")

SW, SH = 480, 320
K = SW / 1536.0                  # tỉ lệ bản thiết kế -> màn hình (0,3125)
BAND_MAX = 10000                 # <= LABEL_MAX_BYTES trong assets.h: dùng chung vùng đệm giải nén
FW_TEXT = "FW V1.0.0"            # trùng kFwVersion trong MotoECU.ino
COLORS = [(0xF5, 0xF8, 0xFA), (0x00, 0xC9, 0xFD), (0x41, 0x4B, 0x57), (0xC6, 0xD0, 0xDB)]   # lớp 0..3 của màn chào


# --------------------------------------------------------------------------- tách lớp màu từ ảnh thiết kế
def classify_source():
    """Trả về mảng (4, H, W) float 0..1: độ phủ từng lớp (trắng, xanh, bóng xe mờ, xám) tại độ phân giải gốc."""
    a = np.array(Image.open(REF).convert("RGB")).astype(np.float32)
    mx = a.max(axis=2)
    r, b = a[..., 0], a[..., 2]
    bright = (mx > 150).astype(np.uint8)
    # vùng quanh phần sáng (cạnh khử răng cưa của chữ M/MOTRIX cũng thuộc về nó, không phải bóng xe)
    near = np.array(Image.fromarray(bright * 255).filter(ImageFilter_MaxFilter(9))) > 0
    cyanness = (b - r) / np.maximum(b, 1.0)
    is_cyan = cyanness > 0.5
    out = np.zeros((4,) + mx.shape, np.float32)
    core = near & (mx > 6)
    out[0] = np.where(core & ~is_cyan, np.clip(mx / 246.0, 0, 1), 0)
    out[1] = np.where(core & is_cyan, np.clip(b / 253.0, 0, 1), 0)
    sil = (~near) & (mx > 6)
    out[2] = np.where(sil, np.clip(mx / 90.0, 0, 1), 0)
    return out


def ImageFilter_MaxFilter(n):
    from PIL import ImageFilter
    return ImageFilter.MaxFilter(n)


def crop_resize(src, box, size):
    """Cắt vùng box=(x0,y0,x1,y1) của ảnh gốc rồi co về size=(w,h): từng lớp một, LANCZOS."""
    x0, y0, x1, y1 = box
    out = np.zeros((4, size[1], size[0]), np.float32)
    for c in range(4):
        im = Image.fromarray(src[c, y0:y1, x0:x1], "F").resize(size, Image.LANCZOS)
        out[c] = np.clip(np.array(im), 0, 1)
    return out


def bbox_of(layers, classes):
    m = np.zeros(layers.shape[1:], bool)
    for c in classes:
        m |= layers[c] > 0.18
    ys, xs = np.where(m)
    return xs.min(), ys.min(), xs.max() + 1, ys.max() + 1


# --------------------------------------------------------------------------- chữ dựng bằng Barlow
def font(name, px):
    return ImageFont.truetype(os.path.join(FONT_DIR, name), px)


def cap_ratio(name):
    f = font(name, 400)
    b = f.getbbox("H")
    return (b[3] - b[1]) / 400.0


def text_layer(canvas, cls, text, fname, x0, x1, y_top, cap_px, alpha=1.0, track_fit=True, italic=0.0, size_px=None, y_center=None):
    """Vẽ chữ vào canvas[cls] (float, độ phân giải màn hình) bằng cách dựng ở 4x rồi co về.
    Chữ in hoa: cao cap_px (px), đặt mép trên tại y_top, trải ngang từ x0 tới x1 bằng khoảng cách chữ.
    Nếu size_px: dùng cỡ đó, chỉ căn giữa theo (x0+x1)/2 và y_center, trải theo bề rộng tự nhiên (chữ thường, có dấu)."""
    S = 4
    if size_px is None:
        size = cap_px / cap_ratio(fname)
    else:
        size = size_px
    f = font(fname, size * S)
    chars = list(text)
    adv = [f.getlength(c) for c in chars]
    nat = sum(adv)
    if size_px is None and track_fit and len(chars) > 1:
        track = ((x1 - x0) * S - nat) / (len(chars) - 1)
    else:
        track = 0.0
    total = nat + track * (len(chars) - 1)
    W, H = int(SW * S), int(SH * S)
    img = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(img)
    asc = f.getmetrics()[0]
    if size_px is None:
        ref = f.getbbox("H")
        ytop = y_top * S - ref[1]          # mép trên của chữ H nằm đúng y_top
    else:
        ytop = (y_center * S) - asc * 0.62   # căn giữa thị giác cho chữ thường
    x = (x0 + x1) / 2 * S - total / 2 if size_px is not None else x0 * S
    for c, w in zip(chars, adv):
        d.text((x, ytop), c, font=f, fill=255)
        x += w + track
    if italic:
        base = ytop + asc
        img = img.transform((W, H), Image.AFFINE, (1, italic, -italic * base, 0, 1, 0), Image.BICUBIC)
    small = img.resize((SW, SH), Image.BOX)
    canvas[cls] = np.maximum(canvas[cls], np.array(small, np.float32) / 255.0 * alpha)


def hline(canvas, cls, x0, x1, y, alpha):
    ix0, ix1 = int(round(x0)), int(round(x1))
    canvas[cls][y, ix0:ix1] = np.maximum(canvas[cls][y, ix0:ix1], alpha)


# --------------------------------------------------------------------------- mã hoá
def encode(layers):
    """layers (4,H,W) float -> mảng uint8 (H,W): lớp trội << 6 | alpha 6 bit."""
    tot = np.clip(layers.sum(axis=0), 0, 1)
    cls = layers.argmax(axis=0)
    a6 = np.rint(tot * 63).astype(np.uint8)
    return np.where(a6 > 0, (cls.astype(np.uint8) << 6) | a6, 0).astype(np.uint8)


def bands(arr):
    h, w = arr.shape
    rows = max(1, BAND_MAX // w)
    res = []
    for y in range(0, h, rows):
        n = min(rows, h - y)
        blk = arr[y:y + n]
        if not blk.any():
            continue
        raw = blk.tobytes()
        co = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
        z = co.compress(raw) + co.flush()
        res.append((y, n, z if len(z) < len(raw) else None, raw))
    return res


def c_array(name, data, per_line=24):
    s = "static const uint8_t %s[] PROGMEM = {\n" % name
    for i in range(0, len(data), per_line):
        s += "  " + ",".join(str(b) for b in data[i:i + per_line]) + ",\n"
    return s + "};\n"


def preview(arr, path, cols=COLORS, bg=(0, 0, 0)):
    h, w = arr.shape
    out = np.zeros((h, w, 3), np.float32)
    out[:] = bg
    cls, a = arr >> 6, (arr & 63) / 63.0
    for c in range(4):
        m = (cls == c) & (a > 0)
        for k in range(3):
            out[..., k] = np.where(m, cols[c][k] * a + out[..., k] * (1 - a), out[..., k])
    Image.fromarray(np.clip(out, 0, 255).astype(np.uint8)).save(path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=OUT)
    ap.add_argument("--preview-dir")
    args = ap.parse_args()

    src = classify_source()
    imgs = {}

    # ---- màn chào: bố cục đúng bản thiết kế (480x320 = 1536x1024 x 0,3125)
    full = np.zeros((4, SH, SW), np.float32)
    for box in ((500, 90, 1140, 420), (320, 428, 1215, 545), (290, 880, 430, 955)):   # logo+bóng xe, chữ MOTRIX, biểu tượng xe
        x0, y0, x1, y1 = box
        sx0, sy0, sx1, sy1 = int(x0 * K), int(y0 * K), int(x1 * K) + 1, int(y1 * K) + 1
        # co cả vùng về độ phân giải màn hình (giữ đúng vị trí tuyệt đối)
        whole = np.zeros_like(src)
        whole[:, y0:y1, x0:x1] = src[:, y0:y1, x0:x1]
        for c in range(4):
            im = Image.fromarray(whole[c], "F").resize((SW, SH), Image.LANCZOS)
            full[c] = np.maximum(full[c], np.clip(np.array(im), 0, 1))
    # chữ dựng lại (đường chữ nhật theo toạ độ bản thiết kế × K)
    text_layer(full, 0, "MOTORCYCLE ECU DIAGNOSTICS", "Barlow-SemiBold.ttf", 329 * K, 1209 * K, 178, 8, alpha=0.93)
    text_layer(full, 0, FW_TEXT, "Barlow-SemiBold.ttf", 513 * K, 736 * K, 282, 9)
    text_layer(full, 3, "MOTRIX TECH", "Barlow-Medium.ttf", 967 * K, 1243 * K, 284, 7)
    # "Khởi tạo hệ thống..." nghiêng, trắng, giữa màn hình (cỡ chữ chỉnh cho bề rộng ~152 px)
    status = "Khởi tạo hệ thống..."
    f0 = font("Barlow-Medium.ttf", 100)
    size = 152 / (sum(f0.getlength(c) for c in status) / 100.0)
    text_layer(full, 0, status, "Barlow-Medium.ttf", 163.1, 314.7, 0, 0, size_px=size, italic=0.2, y_center=217.8)
    # đường kẻ hai bên khẩu hiệu và vạch đứng ở chân trang
    hline(full, 3, 34.1, 89.7, 181, 0.62)
    hline(full, 3, 390.0, 445.3, 181, 0.62)
    full[3][277:296, 145] = np.maximum(full[3][277:296, 145], 0.85)
    imgs["SPLASH"] = encode(full)

    # ---- logo trong ứng dụng (màu theo giao diện): bóng xe + M (hero), chỉ M (thanh trên), chữ MOTRIX
    bx = bbox_of(src[:, 90:420, 500:1140], (0, 1, 2))
    mark_box = (500 + bx[0] - 2, 90 + bx[1] - 2, 500 + bx[2] + 2, 90 + bx[3] + 2)
    hh = 56
    ww = int(round((mark_box[2] - mark_box[0]) * hh / (mark_box[3] - mark_box[1])))
    imgs["MARK_HERO"] = encode(crop_resize(src, mark_box, (ww, hh)))
    m_only = src.copy()
    m_only[2] = 0
    bm = bbox_of(m_only[:, 90:420, 500:1140], (0, 1))
    mbox = (500 + bm[0] - 1, 90 + bm[1] - 1, 500 + bm[2] + 1, 90 + bm[3] + 1)
    mh = 22
    mw = int(round((mbox[2] - mbox[0]) * mh / (mbox[3] - mbox[1])))
    imgs["MARK_SMALL"] = encode(crop_resize(m_only, mbox, (mw, mh)))
    bw = bbox_of(src[:, 428:545, 320:1215], (0, 1))
    wbox = (320 + bw[0] - 1, 428 + bw[1] - 1, 320 + bw[2] + 1, 428 + bw[3] + 1)
    wh = 12
    ww2 = int(round((wbox[2] - wbox[0]) * wh / (wbox[3] - wbox[1])))
    imgs["WORD_SMALL"] = encode(crop_resize(src, wbox, (ww2, wh)))

    out = ["// SINH TỰ ĐỘNG bởi tools/ui_preview/gen_brand_assets.py từ brand/motrix_splash_ref.png – ĐỪNG sửa tay.\n"
           "// Logo MOTRIX và nền màn chào: mặt nạ 4 lớp màu, mỗi byte = (lớp << 6) | alpha 6 bit, chia dải, nén DEFLATE.\n"
           "#pragma once\n#include <stdint.h>\n#ifndef PROGMEM\n#define PROGMEM\n#endif\n\n"
           "namespace brand {\n\n"
           "struct Band { uint16_t y, h, z; const uint8_t* a; };   // z > 0: a là z byte nén; z = 0: a là w*h byte thô\n"
           "struct Img { uint16_t w, h, nb; const Band* b; };\n"
           "static const uint16_t BAND_MAX_BYTES = %d;\n"
           "static const char FW_TEXT[] = \"%s\";   // chữ phiên bản đã in sẵn trong màn chào\n\n" % (BAND_MAX, FW_TEXT)]
    total = 0
    for name, arr in imgs.items():
        bl = bands(arr)
        rows = []
        for i, (y, n, z, raw) in enumerate(bl):
            data = list(z if z else raw)
            total += len(data)
            out.append(c_array("%s_%d" % (name.lower(), i), data))
            rows.append("  {%d,%d,%d,%s_%d}" % (y, n, len(z) if z else 0, name.lower(), i))
        out.append("static const Band %s_BANDS[] = {\n%s\n};\n" % (name.lower(), ",\n".join(rows)))
        out.append("static const Img %s = {%d,%d,%d,%s_BANDS};\n\n" % (name, arr.shape[1], arr.shape[0], len(bl), name.lower()))
        print("%-10s %3dx%-3d  %2d dải" % (name, arr.shape[1], arr.shape[0], len(bl)))
        if args.preview_dir:
            os.makedirs(args.preview_dir, exist_ok=True)
            preview(arr, os.path.join(args.preview_dir, name.lower() + ".png"))
    out.append("}  // namespace brand\n")
    with open(args.out, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(out))
    print("tổng %d byte nén -> %s" % (total, os.path.relpath(args.out)))


if __name__ == "__main__":
    main()
