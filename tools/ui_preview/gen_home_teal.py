#!/usr/bin/env python3
"""Sinh firmware/MotoECU/src/ui/home_teal_assets.h: trang chủ 2 tông màu (0 = xanh ngọc, 1 = xanh dương).

Nguồn:
  brand/bg_teal_480.png, brand/bg_blue_480.png  - ảnh nền ĐÚNG 480x320 do nhà thiết kế đưa (núi, đường, logo ỐC, khẩu hiệu, khung viên thuốc + chữ OC).
                                                   Chỉ nén JPEG (không thu nhỏ, không ghép lớp) nên từng điểm ảnh lên màn đúng như ảnh gốc.
  brand/home_teal_ref.png, brand/home_blue_ref.png - ảnh thiết kế cả màn hình: chỉ dùng để ĐO màu nền/viền 5 ô, và cắt chữ + biểu tượng trong ô thành mặt nạ.
Firmware vẽ bằng code: chấm trạng thái, chữ "Chưa có ECU", bánh răng, 5 ô (màu theo bảng đo), chữ và biểu tượng trong ô.
Chạy:  py -X utf8 tools/ui_preview/gen_home_teal.py
"""
import io
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_oc_assets as oc  # noqa: E402

BRAND = os.path.join(HERE, "brand")
REF = {"T": os.path.join(BRAND, "home_teal_ref.png"), "B": os.path.join(BRAND, "home_blue_ref.png")}
BG = {"T": os.path.join(BRAND, "bg_teal_480.png"), "B": os.path.join(BRAND, "bg_blue_480.png")}
OUT = os.path.join(HERE, "..", "..", "firmware", "MotoECU", "src", "ui", "home_teal_assets.h")
K = 3.2                      # ảnh thiết kế cả màn hình / màn hình
JPEG_Q = 93
SC_H = 240                   # số hàng ảnh nền (từ trên xuống): dưới đó là nền phẳng

# vùng chữ/biểu tượng trong ảnh thiết kế cả màn hình (x0, y0, x1, y1)
ITEMS = {
    "T_NOECU": (150, 55, 420, 105), "I_GEAR": (1395, 45, 1465, 115),
    "I_CHIP": (120, 690, 245, 800), "T_READ": (95, 822, 270, 880),
    "I_WARN": (425, 690, 535, 795), "T_DTC": (360, 822, 600, 880),
    "I_BARS": (725, 690, 825, 790), "T_LIVE": (650, 805, 890, 910),
    "I_SET": (1005, 690, 1125, 800), "T_SET": (990, 822, 1140, 880),
    "I_NET": (1295, 695, 1430, 800), "T_NET": (1290, 822, 1435, 880),
}
TX = [10, 106, 198, 288, 381]          # mép trái (điểm ảnh màn hình) của 5 ô: đo từ đỉnh viền trong ảnh thiết kế


def warp_blue(img):
    """ảnh thiết kế xanh dương có khung, ô thấp hơn và lệch vài điểm: kéo từng đoạn về đúng bố cục ảnh xanh ngọc để dùng chung phép đo
    (mốc đo bằng đỉnh viền: viên thuốc 88..186, ô 699..952; mép ô trái/phải ở các cột)"""
    src_y = [60, 88, 186, 699, 952, 1024]
    dst_y = [0, 28, 128, 650, 948, 1024]
    src_x = [10, 44, 338, 364, 627, 653, 915, 940, 1203, 1229, 1492, 1526]
    dst_x = [0, 34, 323, 341, 617, 634, 905, 922, 1204, 1222, 1502, 1536]
    v = Image.new("RGB", (img.width, 1024))
    y = 0
    for i in range(len(dst_y) - 1):
        seg = img.crop((0, src_y[i], img.width, src_y[i + 1])).resize((img.width, dst_y[i + 1] - dst_y[i]), Image.LANCZOS)
        v.paste(seg, (0, y)); y += seg.height
    out = Image.new("RGB", (1536, 1024))
    x = 0
    for i in range(len(dst_x) - 1):
        seg = v.crop((src_x[i], 0, src_x[i + 1], 1024)).resize((dst_x[i + 1] - dst_x[i], 1024), Image.LANCZOS)
        out.paste(seg, (x, 0)); x += seg.width
    return out


def c565(r, g, b):
    """làm tròn tới màu RGB565 gần nhất"""
    return (min(31, (int(r) * 31 + 127) // 255) << 11) | (min(63, (int(g) * 63 + 127) // 255) << 5) | min(31, (int(b) * 31 + 127) // 255)


def mask_from(ref, box, name):
    x0, y0, x1, y1 = box
    reg = np.array(ref.crop(box)).astype(np.float32)
    r = reg[..., 0]
    ring = np.concatenate([r[0], r[-1], r[:, 0], r[:, -1]])
    lo, hi = np.percentile(ring, 90) + 6, np.percentile(r, 99.8)   # nền ô trừ đi: chỉ giữ nét sáng
    al = np.clip((r - lo) / max(hi - lo, 1), 0, 1)
    ys, xs = np.nonzero(al > 0.25)
    if len(xs) == 0:
        raise SystemExit("không thấy nét trong vùng " + name)
    bx0, bx1, by0, by1 = x0 + xs.min() - 2, x0 + xs.max() + 3, y0 + ys.min() - 2, y0 + ys.max() + 3
    # căn theo lưới điểm ảnh màn hình: thu nhỏ bằng trung bình khối đúng ô 3,2 x 3,2
    px0, py0 = int(np.floor(bx0 / K)), int(np.floor(by0 / K))
    px1, py1 = int(np.ceil(bx1 / K)), int(np.ceil(by1 / K))
    pad = 8
    cx0, cy0 = max(0, int(px0 * K) - pad), max(0, int(py0 * K) - pad)
    sub = np.array(ref.crop((cx0, cy0, int((px1 + 3) * K), int((py1 + 3) * K)))).astype(np.float32)[..., 0]
    full = np.clip((sub - lo) / max(hi - lo, 1), 0, 1)
    w, h = px1 - px0, py1 - py0
    im = Image.fromarray(full, "F").resize((w, h), Image.BOX, box=(px0 * K - cx0, py0 * K - cy0, px1 * K - cx0, py1 * K - cy0))
    m = np.clip(np.array(im), 0, 1)
    return (np.round(m * 255).astype(np.uint8), px0, py0)


def rowprof(ref, x0, x1, n, y0=650.0):
    """màu trung bình theo từng hàng màn hình (3,2 hàng ảnh gốc) của dải cột x0..x1 trong ảnh thiết kế"""
    a = np.array(ref).astype(np.float32)
    res = []
    for i in range(n):
        ya, yb = int(round(y0 + i * K)), max(int(round(y0 + (i + 1) * K)), int(round(y0 + i * K)) + 1)
        res.append(a[ya:yb, x0:x1].reshape(-1, 3).mean(0))
    return np.array(res)


def edgeprof(ref, tx, n, y0=650.0):
    """màu viền theo hàng (cột viền trái = khối 3,2 px); hàng góc bo nội suy từ mép trên/dưới"""
    a = np.array(ref).astype(np.float32)
    res = rowprof(ref, int(round(tx * K)), int(round((tx + 1) * K)), n, y0)
    midx0, midx1 = int(round((tx + 24) * K)), int(round((tx + 60) * K))
    top = a[int(round(y0)):int(round(y0 + K)), midx0:midx1].reshape(-1, 3).mean(0)
    yb = int(round(y0 + (n - 1) * K))
    bot = a[yb:yb + int(round(K)), midx0:midx1].reshape(-1, 3).mean(0)
    c = 12
    for i in range(c):
        t = i / c
        res[i] = top * (1 - t) + res[c] * t
        res[n - 1 - i] = bot * (1 - t) + res[n - 1 - c] * t
    return res


def field2d(ref, tx, w, h, gx=12, gy=13, y0=650.0):
    """ô chính có nền chuyển màu hai chiều: bỏ biểu tượng/chữ bằng chuẩn hoá tích chập rồi lấy lưới gx x gy"""
    from PIL import ImageFilter
    xa, xb = int(round((tx + 1) * K)), int(round((tx + w - 1) * K))
    ya, yb = int(round(y0 + K)), int(round(y0 + (h - 1) * K))
    a = np.array(ref).astype(np.float32)[ya:yb, xa:xb]
    m = (a.min(axis=2) > 110).astype(np.uint8) * 255                      # chữ/biểu tượng trắng (kênh nhỏ nhất vẫn sáng)
    m = np.array(Image.fromarray(m).filter(ImageFilter.MaxFilter(15)))
    keep = 1 - m / 255.0
    sg = 14
    num = np.stack([np.array(Image.fromarray(np.clip(a[..., c] * keep, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(sg))) for c in range(3)], -1).astype(np.float32)
    den = np.array(Image.fromarray((keep * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(sg))).astype(np.float32)[..., None] / 255.0
    est = num / np.maximum(den, 0.03)
    G = []
    H, W = est.shape[:2]
    for j in range(gy):
        for i in range(gx):
            cx, cy = int(round(i / (gx - 1) * (W - 1))), int(round(j / (gy - 1) * (H - 1)))
            cx, cy = min(max(cx, 44), W - 45), min(max(cy, 44), H - 45)       # tránh góc bo tròn (nền ngoài ô)
            G.append(est[max(0, cy - 6):cy + 7, max(0, cx - 6):cx + 7].reshape(-1, 3).mean(0))
    return G


def carr(name, prof):
    """màu làm tròn tới RGB565 rồi nở ra 888 đúng bội số (r,b: x8; g: x4) để firmware không cắt bớt thêm lần nữa"""
    v = []
    for p in prof:
        c = c565(*[max(0, min(255, x)) for x in p])
        v.append("0x%02X%02X%02X" % (((c >> 11) & 31) << 3, ((c >> 5) & 63) << 2, (c & 31) << 3))
    return "static const uint32_t %s[%d] = {%s};" % (name, len(v), ",".join(v))


def jpeg_bytes(rgb8):
    b = io.BytesIO()
    Image.fromarray(rgb8, "RGB").save(b, "JPEG", quality=JPEG_Q, subsampling=0, optimize=True, progressive=False)
    return b.getvalue()


def main():
    refs = {"T": Image.open(REF["T"]).convert("RGB"), "B": warp_blue(Image.open(REF["B"]).convert("RGB"))}
    out = ["// SINH TỰ ĐỘNG bởi tools/ui_preview/gen_home_teal.py – ĐỪNG sửa tay.",
           "// Trang chủ 2 tông màu (0 = xanh ngọc, 1 = xanh dương): ảnh nền JPEG 480 x %d đúng như nhà thiết kế đưa, màu 5 ô đo từ ảnh thiết kế, chữ/biểu tượng là mặt nạ." % SC_H,
           "#pragma once", "#include <stdint.h>", '#include "assets.h"', "#ifndef PROGMEM", "#define PROGMEM", "#endif", "",
           "namespace ht {", "", "struct Item { assets::Mask m; int16_t x, y; };", ""]
    total = 0
    for v in "TB":
        ref = refs[v]
        bg = np.array(Image.open(BG[v]).convert("RGB"))
        assert bg.shape[:2] == (320, 480), "ảnh nền phải đúng 480x320: %s" % (BG[v],)
        jb = jpeg_bytes(bg[:SC_H])
        total += len(jb)
        out.append(oc.c_array("BG_JPG_%s" % v, list(jb), 32))
        dec = np.array(Image.open(io.BytesIO(jb)).convert("RGB")).astype(float)
        print("  nền %s: JPEG %d byte, sai lệch trung bình %.2f / 255" % (v, len(jb), np.abs(dec - bg[:SC_H]).mean()))
        a_ = np.array(ref).astype(np.float32)

        def fillprof(tx):
            mid = rowprof(ref, int(tx * K + 8), int(tx * K + 14), 92, 650 + K)
            cor = rowprof(ref, int(tx * K + 60), int(tx * K + 80), 92, 650 + K)       # hàng góc bo tròn: lấy cột ở đoạn thẳng
            for i in range(92):
                w = 1.0 if (i < 8 or i > 83) else (0.0 if 14 <= i <= 78 else (1 - (i - 8) / 6.0 if i < 14 else (i - 78) / 6.0))
                mid[i] = cor[i] * w + mid[i] * (1 - w)
            return mid
        out.append(carr("GRID_%s" % v, field2d(ref, TX[0], 91, 94)))
        out.append(carr("FILL_L_%s" % v, fillprof(TX[0])))
        out.append(carr("FILL_N_%s" % v, np.mean([fillprof(t) for t in TX[1:]], axis=0)))
        out.append(carr("BORD_L_%s" % v, edgeprof(ref, TX[0], 94)))
        out.append(carr("BORD_N_%s" % v, np.mean([edgeprof(ref, t, 94) for t in TX[1:]], axis=0)))
        # màu nền chỗ vẽ chữ "Chưa có ECU"/bánh răng và nền phẳng dưới cùng: đo từ chính ảnh nền
        pill_bg = bg[20:29, 90:300].reshape(-1, 3).mean(0)
        flat = bg[300:320].reshape(-1, 3).mean(0)
        dot = a_[72:88, 92:118].reshape(-1, 3)
        dot = dot[dot.sum(1) > np.percentile(dot.sum(1), 60)].mean(0)
        bar = (a_[909:915, 150:215] if v == "T" else a_[919:927, 160:215]).reshape(-1, 3).mean(0)
        ring = np.concatenate([bg[11:39, 433:461].reshape(-1, 3)[[i for i in range(28 * 28) if not (4 <= i % 28 < 24 and 4 <= i // 28 < 24)]]])
        out.append(carr("MISC_%s" % v, [dot, bar, pill_bg, flat, ring.mean(0)]))      # chấm trạng thái, thanh ô chính, nền chữ, nền phẳng, nền bánh răng
    prev = {}
    out.append("")
    for name, box in ITEMS.items():
        m, x, y = mask_from(refs["T"], box, name)
        prev[name] = (m, x, y)
        h, w = m.shape
        out.append(oc.c_array("%s_a" % name, list(m.flatten())))
        out.append("static const Item %s = {{%d, %d, %s_a, 0}, %d, %d};" % (name, w, h, name, x, y))
        total += w * h
    out.append("""
struct Theme {
  const uint8_t* jpg; unsigned jpgLen;
  const uint32_t *grid, *fillL, *fillN, *bordL, *bordN, *misc;   // misc = {chấm trạng thái, thanh ô chính, nền chữ trong viên thuốc, nền phẳng, nền bánh răng}
};
static const Theme TH[2] = {
  {BG_JPG_T, sizeof(BG_JPG_T), GRID_T, FILL_L_T, FILL_N_T, BORD_L_T, BORD_N_T, MISC_T},
  {BG_JPG_B, sizeof(BG_JPG_B), GRID_B, FILL_L_B, FILL_N_B, BORD_L_B, BORD_N_B, MISC_B},
};
""")
    out.append("}  // namespace ht")
    out.append("// tổng dữ liệu ảnh: %d byte" % total)
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out) + "\n")
    print("ghi %s: %d byte dữ liệu" % (os.path.abspath(OUT), total))
    for k, (m, x, y) in prev.items():
        print("  %-8s %2dx%-2d tại (%d,%d)" % (k, m.shape[1], m.shape[0], x, y))


if __name__ == "__main__":
    main()
