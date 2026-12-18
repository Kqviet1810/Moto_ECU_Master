#!/usr/bin/env python3
"""Sinh logo MOTRIX cho trang web (web/icons/): bốn tệp SVG mặt nạ (chữ M và chữ MOTRIX, mỗi cái hai lớp: trắng và xanh lơ)
để CSS tô màu theo giao diện sáng/tối, cùng các biểu tượng ứng dụng PNG (192, 512, maskable, apple-touch).
Logo dạng SVG (vài KB) nên đi cùng gói web nạp vào chip được (gói chip không kèm PNG). Dùng chung phần tách lớp màu với gen_brand_assets.py.

Chạy:  python3 tools/ui_preview/gen_web_brand.py
Cần:   pip install pillow numpy contourpy
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_brand_assets as gb  # noqa: E402

OUT = os.path.join(HERE, "..", "..", "web", "icons")
CYAN = (0x00, 0xC9, 0xFD)


def _rdp(pts, tol):
    """Douglas-Peucker cho đường hở dạng mảng (n,2)."""
    if len(pts) < 3:
        return pts
    a, b = pts[0], pts[-1]
    ab = b - a
    n = np.hypot(*ab)
    if n > 1e-9:
        d = np.abs(ab[0] * (pts[:, 1] - a[1]) - ab[1] * (pts[:, 0] - a[0])) / n
    else:
        d = np.hypot(*(pts - a).T)
    i = int(np.argmax(d))
    if d[i] > tol:
        return np.vstack([_rdp(pts[:i + 1], tol)[:-1], _rdp(pts[i:], tol)])
    return np.vstack([a, b])


def mask_svg(layers, cls_list, path, tol=0.55, level=0.4):
    """Vector hoá lớp màu (độ phân giải ảnh gốc) thành SVG một đường (fill evenodd): dùng làm mặt nạ CSS, nét sắc ở mọi cỡ."""
    import contourpy
    a = np.clip(sum(layers[c] for c in cls_list), 0, 1)
    a = np.pad(a, 1)
    h, w = a.shape
    gen = contourpy.contour_generator(z=a, name="serial", line_type=contourpy.LineType.Separate)
    d = []
    for line in gen.lines(level):
        pts = np.asarray(line, np.float64)
        if len(pts) < 4:
            continue
        if np.allclose(pts[0], pts[-1]):
            pts = pts[:-1]
        k = int(np.argmax(np.hypot(*(pts - pts[0]).T)))   # cắt đường kín tại điểm xa nhất để Douglas-Peucker ổn định
        simp = np.vstack([_rdp(pts[:k + 1], tol)[:-1], _rdp(np.vstack([pts[k:], pts[:1]]), tol)[:-1]])
        if len(simp) < 3:
            continue
        d.append("M" + "L".join("%.1f %.1f" % (x - 1, y - 1) for x, y in simp) + "Z")
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d"><path fill="#fff" fill-rule="evenodd" d="%s"/></svg>\n'
           % (w - 2, h - 2, "".join(d)))
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(svg)
    return len(svg)


def main():
    src = gb.classify_source()
    m_only = src.copy()
    m_only[2] = 0
    bm = gb.bbox_of(m_only[:, 90:420, 500:1140], (0, 1))
    mbox = (500 + bm[0] - 2, 90 + bm[1] - 2, 500 + bm[2] + 2, 90 + bm[3] + 2)
    mcrop = m_only[:, mbox[1]:mbox[3], mbox[0]:mbox[2]]
    n1 = mask_svg(mcrop, (0,), os.path.join(OUT, "brand-m-w.svg"))
    n2 = mask_svg(mcrop, (1,), os.path.join(OUT, "brand-m-c.svg"))
    bw = gb.bbox_of(src[:, 428:545, 320:1215], (0, 1))
    wbox = (320 + bw[0] - 2, 428 + bw[1] - 2, 320 + bw[2] + 2, 428 + bw[3] + 2)
    wcrop = src[:, wbox[1]:wbox[3], wbox[0]:wbox[2]]
    n3 = mask_svg(wcrop, (0,), os.path.join(OUT, "brand-word-w.svg"))
    n4 = mask_svg(wcrop, (1,), os.path.join(OUT, "brand-word-c.svg"))
    print("SVG logo: M %d + %d byte (%.2f:1), chữ %d + %d byte (%.2f:1)" % (
        n1, n2, mcrop.shape[2] / mcrop.shape[1], n3, n4, wcrop.shape[2] / wcrop.shape[1]))

    # biểu tượng ứng dụng: nền đen, chữ M ở giữa (trắng + xanh lơ)
    def icon(size, frac, rounded, path):
        iw = int(size * frac)
        ih = int(round(iw * (mbox[3] - mbox[1]) / (mbox[2] - mbox[0])))
        L = gb.crop_resize(m_only, mbox, (iw, ih))
        bg = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        d = ImageDraw.Draw(bg)
        col = (6, 9, 14, 255)
        if rounded:
            d.rounded_rectangle((0, 0, size - 1, size - 1), radius=int(size * 0.22), fill=col)
        else:
            d.rectangle((0, 0, size, size), fill=col)
        canvas = np.array(bg, np.float32)
        x0, y0 = (size - iw) // 2, (size - ih) // 2 + int(size * 0.01)
        for c, rgb in ((0, (245, 248, 250)), (1, CYAN)):
            a = L[c][..., None]
            region = canvas[y0:y0 + ih, x0:x0 + iw, :3]
            canvas[y0:y0 + ih, x0:x0 + iw, :3] = region * (1 - a) + np.array(rgb, np.float32) * a
        Image.fromarray(np.clip(canvas, 0, 255).astype(np.uint8), "RGBA").save(path, optimize=True)

    icon(512, 0.64, True, os.path.join(OUT, "icon-512.png"))
    icon(192, 0.64, True, os.path.join(OUT, "icon-192.png"))
    icon(512, 0.46, False, os.path.join(OUT, "icon-maskable-512.png"))   # vùng an toàn của maskable nhỏ hơn
    icon(180, 0.58, False, os.path.join(OUT, "apple-touch-icon.png"))


if __name__ == "__main__":
    main()
