#!/usr/bin/env python3
"""Sinh firmware/MotoECU/src/ui/oc_assets.h: logo "ỐC" (thương hiệu từ V1.1) dựng từ brand/oc_logo.png.

Logo màu xanh nhiều sắc độ nên không dùng mặt nạ 4 lớp như logo MOTRIX cũ mà dùng ảnh bảng màu 255 màu (chỉ số 255 = trong suốt,
firmware thay bằng màu nền lúc vẽ). Giao diện chỉ còn tối nên nền cố định, nhưng trong suốt giúp logo nằm khớp trên mọi nền tối.
Mỗi ảnh chia dải <= 10000 byte, nén DEFLATE từng dải (cùng khuôn với brand_assets.h: giải vào vùng đệm dùng chung).

Chạy:  py -X utf8 tools/ui_preview/gen_oc_assets.py [--preview-dir thư_mục]
Cần:   pip install pillow numpy
"""
import argparse
import os
import zlib

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "brand", "oc_logo.png")
OUT = os.path.join(HERE, "..", "..", "firmware", "MotoECU", "src", "ui", "oc_assets.h")
BAND_MAX = 10000
TRANSP = 255


def hull(points):
    pts = sorted(set(points))
    if len(pts) < 3:
        return pts

    def cross(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lo, up = [], []
    for p in pts:
        while len(lo) >= 2 and cross(lo[-2], lo[-1], p) <= 0:
            lo.pop()
        lo.append(p)
    for p in reversed(pts):
        while len(up) >= 2 and cross(up[-2], up[-1], p) <= 0:
            up.pop()
        up.append(p)
    return lo[:-1] + up[:-1]


def alpha_mask(rgb):
    """Nền trắng quanh logo -> trong suốt (tô loang từ mép). Ô trắng của cờ caro (nằm trong bao lồi của các ô đen) được giữ."""
    w, h = rgb.size
    work = rgb.copy()
    mark = (255, 0, 255)
    for seed in [(0, 0), (w - 1, 0), (0, h - 1), (w - 1, h - 1), (w // 2, 0), (w // 2, h - 1), (0, h // 2), (w - 1, h // 2),
                 (w // 4, 0), (3 * w // 4, 0), (w // 4, h - 1), (3 * w // 4, h - 1), (0, h // 4), (0, 3 * h // 4)]:
        if work.getpixel(seed) != mark:
            ImageDraw.floodfill(work, seed, mark, thresh=48)
    a = np.array(work)
    bg = (a[..., 0] == 255) & (a[..., 1] == 0) & (a[..., 2] == 255)
    # cờ caro: vùng trái logo, các ô đen -> bao lồi -> giữ lại phần trắng bên trong
    src = np.array(rgb).astype(np.int32)
    x1, y0, y1 = 300, 340, 560
    reg = src[y0:y1, 0:x1]
    ys, xs = np.nonzero(reg.max(axis=2) < 70)
    if len(xs) > 10:
        poly = hull(list(zip(xs.tolist(), (ys + y0).tolist())))
        m = Image.new("L", (w, h), 0)
        ImageDraw.Draw(m).polygon(poly, fill=255)
        keep = np.array(m) > 0
        bg &= ~keep
    soft = Image.fromarray((~bg * 255).astype(np.uint8)).filter(__import__("PIL.ImageFilter", fromlist=["x"]).GaussianBlur(0.8))
    return np.array(soft).astype(np.float32) / 255.0


def make(rgb, alpha, width):
    h = round(rgb.height * width / rgb.width)
    col = np.array(rgb).astype(np.float32) / 255.0
    pm = np.dstack([col * alpha[..., None], alpha])                  # RGB đã nhân alpha + alpha
    chans = [np.array(Image.fromarray(pm[..., i], "F").resize((width, h), Image.LANCZOS)) for i in range(4)]
    a = np.clip(chans[3], 0, 1)
    rgbp = np.clip(np.dstack(chans[:3]), 0, 1)                       # đã nhân alpha = tô trên nền đen
    return rgbp, a


WORD_BOX = (225, 338, 935, 572)
REF = os.path.join(HERE, "brand", "motrix_home_ref.png")


def make_hero(logo_rgb, logo_alpha, width):
    """Lấy vùng logo+đầu xe+khẩu hiệu của ảnh thiết kế trang chính, xoá chữ MOTRIX cũ, dán logo ỐC vào chỗ đó."""
    ref = Image.open(REF).convert("RGB")
    y0, y1 = 128, 486
    reg = np.array(ref.crop((0, y0, 1536, y1))).astype(np.float32)
    reg[:, :40] = reg[:, 40:41]; reg[:, -40:] = reg[:, -41:-40]   # bỏ viền khung của ảnh thiết kế
    bgc = reg[170 - y0 + 40:170 - y0 + 60, 30:60].reshape(-1, 3).mean(axis=0)
    x0, x1, ya, yb = 60, 1075, 150 - y0, 405 - y0          # hộp chứa logo MOTRIX cũ (toạ độ ảnh gốc)
    # xoá chữ cũ: mỗi hàng nội suy ngang giữa cột sát trái và cột sát phải hộp (giữ quầng tối của thiết kế)
    for yy in range(ya, yb):
        l = reg[yy, x0 - 14:x0 - 4].mean(axis=0)
        r = reg[yy, x1 + 4:x1 + 14].mean(axis=0)
        t = np.linspace(0, 1, x1 - x0)[:, None]
        reg[yy, x0:x1] = l * (1 - t) + r * t
    base = Image.fromarray(reg.astype(np.uint8))
    # logo mới: cao 250, căn giữa hộp
    lh = 272
    lw = round(logo_rgb.width * lh / logo_rgb.height)
    lg = logo_rgb.resize((lw, lh), Image.LANCZOS)
    la = Image.fromarray((logo_alpha * 255).astype(np.uint8)).resize((lw, lh), Image.LANCZOS)
    px = (x0 + x1) // 2 - lw // 2
    base.paste(lg, (px, ya + (yb - ya - lh) // 2), la)
    h = round(base.height * width / base.width)
    arr = np.array(base.resize((width, h), Image.LANCZOS)).astype(np.float32) / 255.0
    # nền thiết kế (gần đen, có quầng tối) -> đúng màu nền giao diện, để ảnh hoà vào màn hình, không thành khung
    arr = np.clip(arr - bgc / 255.0, 0, 1) + np.array([0x07, 0x09, 0x0D], np.float32) / 255.0
    return np.clip(arr, 0, 1), np.ones((h, width), np.float32)


HOME_REF = os.path.join(HERE, "brand", "ocddos_home_ref.png")
HOME_CROP = (18, 12, 1518, 1012)          # 1500x1000 = 3:2 như màn 480x320
# vùng động (xoá khỏi ảnh nền, firmware vẽ lại): giờ/ngày, pin, "FW v1.0.0"   (toạ độ ảnh gốc: x0, y0, x1, y1)
HOME_ERASE = [(50, 28, 640, 100), (1336, 30, 1512, 92), (588, 920, 780, 978)]


def make_homebg(width):
    im = Image.open(HOME_REF).convert("RGB")
    a = np.array(im).astype(np.float32)
    for x0, y0, x1, y1 in HOME_ERASE:
        for yy in range(y0, y1):
            l = a[yy, x0 - 6:x0 - 2].mean(axis=0)
            r = a[yy, x1 + 2:x1 + 6].mean(axis=0)
            t = np.linspace(0, 1, x1 - x0)[:, None]
            a[yy, x0:x1] = l * (1 - t) + r * t
    im = Image.fromarray(a.astype(np.uint8)).crop(HOME_CROP)
    h = round(im.height * width / im.width)
    im = im.resize((width, h), Image.LANCZOS)
    arr = np.array(im).astype(np.float32) / 255.0
    return arr, np.ones((h, width), np.float32)


def make_bike(width):
    ref = Image.open(REF).convert("RGB")
    box = (1040, 112, 1536, 496)
    reg = np.array(ref.crop(box)).astype(np.float32)
    bgc = np.array(ref.getpixel((40, 300)), np.float32)
    h0, w0 = reg.shape[:2]
    yy, xx = np.mgrid[0:h0, 0:w0].astype(np.float32)
    ramp = lambda v, n: np.clip(v / n, 0, 1)
    m = ramp(xx, w0 * 0.42) * ramp(yy, h0 * 0.22) * ramp(h0 - 1 - yy, h0 * 0.28) * ramp(w0 - 1 - xx, w0 * 0.14)
    m = m * m * (3 - 2 * m)                                   # smoothstep
    img = Image.fromarray(np.clip(reg - bgc, 0, 255).astype(np.uint8))
    h = round(h0 * width / w0)
    arr = np.array(img.resize((width, h), Image.LANCZOS)).astype(np.float32) / 255.0
    mm = np.array(Image.fromarray((m * 255).astype(np.uint8)).resize((width, h), Image.LANCZOS)).astype(np.float32) / 255.0
    arr = np.clip(arr * 1.25 * mm[..., None], 0, 1) + np.array([0x07, 0x09, 0x0D], np.float32) / 255.0
    return np.clip(arr, 0, 1), np.ones((h, width), np.float32)


def add_caption(rgbp, a, text, extra=30):
    from PIL import ImageFont
    h, w = a.shape
    im = Image.new("L", (w * 4, extra * 4), 0)
    f = ImageFont.truetype(os.path.join(HERE, "fonts", "Barlow-Medium.ttf"), 13 * 4)
    d = ImageDraw.Draw(im)
    tw = d.textlength(text, font=f)
    d.text(((w * 4 - tw) / 2, 6 * 4), text, font=f, fill=255)
    t = np.array(im.resize((w, extra), Image.BOX)).astype(np.float32) / 255.0
    col = np.array([0xC6, 0xD0, 0xDB], np.float32) / 255.0
    rgbp2 = np.concatenate([rgbp, t[..., None] * col], axis=0)
    a2 = np.concatenate([a, t], axis=0)
    return rgbp2, a2


def drop_specks(a, thr=0.18, min_size=40):
    """Xoá các cụm điểm ảnh rời nhỏ hơn min_size (không nối với thân logo)."""
    h, w = a.shape
    solid = a >= thr
    seen = np.zeros_like(solid)
    out = a.copy()
    for y0 in range(h):
        for x0 in range(w):
            if not solid[y0, x0] or seen[y0, x0]:
                continue
            stack, comp = [(y0, x0)], []
            seen[y0, x0] = True
            while stack:
                y, x = stack.pop()
                comp.append((y, x))
                for dy in (-1, 0, 1):
                    for dx in (-1, 0, 1):
                        yy, xx = y + dy, x + dx
                        if 0 <= yy < h and 0 <= xx < w and solid[yy, xx] and not seen[yy, xx]:
                            seen[yy, xx] = True
                            stack.append((yy, xx))
            if len(comp) < min_size:
                for y, x in comp:
                    out[y, x] = 0
    return out


def to_pal(rgbp, a, dither=False):
    h, w = a.shape
    img = Image.fromarray((rgbp * 255 + 0.5).astype(np.uint8), "RGB")
    q = img.quantize(colors=254, method=Image.MEDIANCUT, dither=Image.FLOYDSTEINBERG if dither else Image.NONE)
    idx = np.array(q).astype(np.uint8)
    pal = q.getpalette()[:254 * 3]
    idx[a < 0.18] = TRANSP
    colors = []
    for i in range(254):
        r, g, b = pal[3 * i:3 * i + 3]
        colors.append(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3))
    colors += [0x0000, 0x0000]                                         # 254 (dự phòng), 255 = trong suốt
    return idx, colors


def bands(idx):
    h, w = idx.shape
    rows = max(1, BAND_MAX // w)
    res = []
    for y in range(0, h, rows):
        n = min(rows, h - y)
        raw = idx[y:y + n].tobytes()
        co = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
        z = co.compress(raw) + co.flush()
        res.append((y, n, z if len(z) < len(raw) else None, raw))
    return res


def c_array(name, data, per_line=24, typ="uint8_t"):
    s = "static const %s %s[] PROGMEM = {\n" % (typ, name)
    for i in range(0, len(data), per_line):
        s += "  " + ",".join(str(b) for b in data[i:i + per_line]) + ",\n"
    return s + "};\n"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--preview-dir")
    ap.add_argument("--out", default=OUT)
    args = ap.parse_args()
    rgb = Image.open(SRC).convert("RGB")
    alpha = alpha_mask(rgb)
    jobs = [("SPLASH", 300), ("HOME", 190), ("READ", 212), ("GHOST", 150), ("GHOSTS", 100), ("BAR", 56), ("LOGOL", 176), ("BIKEG", 150)]
    out = ["// SINH TỰ ĐỘNG bởi tools/ui_preview/gen_oc_assets.py từ brand/oc_logo.png – ĐỪNG sửa tay.",
           "// Logo ỐC (V1.1): ảnh bảng màu 255 màu + chỉ số 255 = trong suốt; mỗi dải nén DEFLATE (z = số byte nén, 0 = thô).",
           "#pragma once", "#include <stdint.h>", "#ifndef PROGMEM", "#define PROGMEM", "#endif", "", "namespace oc {", "",
           "struct Band { uint16_t y, h, z; const uint8_t* a; };",
           "struct Pic { uint16_t w, h, nb; const Band* b; const uint16_t* pal; };",
           "static const uint16_t BAND_MAX_BYTES = %d;" % BAND_MAX, "", ]
    total = 0
    for name, width in jobs:
        if name == "HOMEBG":
            rgbp, a = make_homebg(width)
        elif name == "BIKEG":     # đầu xe mờ của thiết kế, tan dần ở mép; nền = đúng màu nền giao diện nên không có khung
            rgbp, a = make_bike(width)
        elif name == "WORD":      # chữ "ỐC" nghệ thuật cắt từ logo (góc trái trên thanh tiêu đề)
            box = WORD_BOX
            rgbp, a = make(rgb.crop(box), alpha[box[1]:box[3], box[0]:box[2]], width)
        elif name == "HERO":    # trang chính: logo ỐC ở trái + đầu xe mờ, gạch và khẩu hiệu giữ nguyên từ thiết kế cũ
            rgbp, a = make_hero(rgb, alpha, width)
        else:
            rgbp, a = make(rgb, alpha, width)
        # SPLASH: V1.1.1 không còn in sẵn dòng phiên bản vào ảnh; firmware vẽ chữ phiên bản lúc chạy (đúng với kFwVersion).
        if name == "SPLASH":     # bỏ vài điểm ảnh lẻ (hạt bụi của ảnh gốc ở hai góc trên) để màn chào sạch
            a = drop_specks(a)
        idx, colors = to_pal(rgbp, a, dither=(name == "HOMEBG"))
        out.append(c_array("%s_PAL" % name, colors, 12, "uint16_t"))
        rows = []
        for i, (y, n, z, raw) in enumerate(bands(idx)):
            data = z if z else raw
            total += len(data)
            out.append(c_array("%s_%d" % (name, i), list(data)))
            rows.append("{%d,%d,%d,%s_%d}" % (y, n, len(z) if z else 0, name, i))
        out.append("static const Band %s_B[] = {%s};" % (name, ", ".join(rows)))
        out.append("static const Pic %s = {%d,%d,%d,%s_B,%s_PAL};\n" % (name, idx.shape[1], idx.shape[0], len(rows), name, name))
        if args.preview_dir:
            os.makedirs(args.preview_dir, exist_ok=True)
            prev = np.zeros(idx.shape + (3,), np.uint8)
            prev[:] = (0x07, 0x09, 0x0D)
            for i, c in enumerate(colors[:254]):
                m = idx == i
                prev[m] = (((c >> 11) & 31) * 255 // 31, ((c >> 5) & 63) * 255 // 63, (c & 31) * 255 // 31)
            Image.fromarray(prev).save(os.path.join(args.preview_dir, "oc_%s.png" % name.lower()))
    out.append("}  // namespace oc")
    out.append("// tổng dữ liệu ảnh: %d byte" % total)
    with open(args.out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out) + "\n")
    print("ghi %s: %d byte dữ liệu ảnh" % (os.path.abspath(args.out), total))


if __name__ == "__main__":
    main()
