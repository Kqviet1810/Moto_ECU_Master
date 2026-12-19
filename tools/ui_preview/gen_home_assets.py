#!/usr/bin/env python3
"""Sinh src/ui/home_assets.h cho màn hình chính (bố cục theo brand/motrix_home_ref.png).

Khung, ô, đường viền do firmware tự vẽ. Ở đây chỉ dựng: logo + đầu xe (mặt nạ lớp màu lấy từ bản thiết kế, tô theo giao diện),
biểu tượng 5 ô (vẽ bằng hình học), và chữ (phông Barlow).
"""
import math, os
import numpy as np
from PIL import Image, ImageDraw, ImageFont
import gen_brand_assets as gb

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "..", "firmware", "MotoECU", "src", "ui", "home_assets.h")
ref = np.array(Image.open(os.path.join(HERE, "brand", "motrix_home_ref.png")).convert("RGB")).astype(np.float32)
S = 4

out = ["// SINH TỰ ĐỘNG bởi tools/ui_preview/gen_home_assets.py – ĐỪNG sửa tay.",
       "#pragma once", "#include <stdint.h>", '#include "assets.h"', '#include "brand_assets.h"', "#ifndef PROGMEM", "#define PROGMEM", "#endif", "",
       "namespace home {", ""]
total = 0

def arr(name, data):
    global total
    total += len(data)
    out.append(gb.c_array(name, list(data)).rstrip())

# ---------------------------------------------------------------- ảnh lớp màu (logo, đầu xe)
def img_def(name, layers):
    a = gb.encode(layers)
    rows = []
    for i, (y, n, z, raw) in enumerate(gb.bands(a)):
        arr("%s_%d" % (name, i), z if z else raw)
        rows.append("{%d,%d,%d,%s_%d}" % (y, n, len(z) if z else 0, name, i))
    out.append("static const brand::Band %s_B[] = {%s};" % (name, ", ".join(rows)))
    out.append("static const brand::Img %s = {%d,%d,%d,%s_B};" % (name, a.shape[1], a.shape[0], len(rows), name))

def resize_layer(a, size):
    return np.clip(np.array(Image.fromarray(a.astype(np.float32), "F").resize(size, Image.LANCZOS)), 0, 1)

def logo():
    x0, y0, x1, y1 = 112, 176, 1044, 344      # chữ M + chữ MOTRIX
    c = ref[y0:y1, x0:x1]
    mx, r, b = c.max(axis=2), c[..., 0], c[..., 2]
    a = np.clip((mx - 40) / 190.0, 0, 1)
    cyan = (b - r) / np.maximum(b, 1) > 0.5
    w, h = 291, 66                           # 291x52 logo + dòng chữ phụ bên dưới
    lay = np.zeros((4, h, w), np.float32)
    lay[0][:52] = resize_layer(np.where(cyan, 0, a), (w, 52))
    lay[1][:52] = resize_layer(np.where(cyan, np.clip(a * 1.15, 0, 1), 0), (w, 52))
    # ENGINEERING INTELLIGENCE giãn chữ, thẳng hàng dưới chữ MOTRIX
    f = font("SemiBold", 10 * S)
    text = "ENGINEERING INTELLIGENCE"
    tx0, tx1 = int((446 - x0) / 3.2) - 2, int((1022 - x0) / 3.2) + 4
    adv = [f.getlength(ch) for ch in text]
    track = ((tx1 - tx0) * S - sum(adv)) / (len(text) - 1)
    im = Image.new("L", (w * S, h * S), 0)
    d, x = ImageDraw.Draw(im), tx0 * S
    for ch, cw in zip(text, adv):
        d.text((x, 54 * S), ch, font=f, fill=255)
        x += cw + track
    im = im.transform(im.size, Image.AFFINE, (1, 0.18, -0.18 * 62 * S, 0, 1, 0), Image.BICUBIC)
    lay[3] = np.array(im.resize((w, h), Image.BOX), np.float32) / 255.0
    img_def("LOGO", lay)

# ---------------------------------------------------------------- mặt nạ một màu
def mask_def(name, im):
    raw = im.tobytes()
    co = gb.zlib.compressobj(9, gb.zlib.DEFLATED, -15, 9)
    z = co.compress(raw) + co.flush()
    packed = len(z) < len(raw) and len(raw) <= gb.BAND_MAX
    arr(name + "_a", z if packed else raw)
    out.append("static const assets::Mask %s = {%d, %d, %s_a, %d};" % (name, im.width, im.height, name, len(z) if packed else 0))

def font(weight, size):
    return ImageFont.truetype(os.path.join(HERE, "fonts", "Barlow-%s.ttf" % weight), size)

def text(name, s, size, weight="SemiBold", italic=0.0):
    f = font(weight, size * S)
    l, t, r, b = f.getbbox(s)
    asc, desc = f.getmetrics()
    W, H = int(r + asc * italic) + 2 * S, asc + desc
    im = Image.new("L", (W, H), 0)
    ImageDraw.Draw(im).text((S, 0), s, font=f, fill=255)
    if italic:
        im = im.transform(im.size, Image.AFFINE, (1, italic, -italic * asc, 0, 1, 0), Image.BICUBIC)
    mask_def(name, im.resize(((W + S - 1) // S, (H + S - 1) // S), Image.BOX))

# biểu tượng 40x34, vẽ ở 4x
def icon(name, paint, w=40, h=34):
    im = Image.new("L", (w * S, h * S), 0)
    paint(ImageDraw.Draw(im))
    mask_def(name, im.resize((w, h), Image.LANCZOS))

def P(*v):
    return [x * S for x in v]

def ic_ecu(d):
    d.rounded_rectangle(P(15, 1, 27, 4), S, fill=255); d.rectangle(P(19, 3, 23, 8), fill=255)
    d.polygon(P(8, 7, 30, 7, 36, 13, 36, 27, 30, 31, 12, 31, 8, 27), fill=255)
    d.rectangle(P(1, 12, 4, 27), fill=255); d.rectangle(P(3, 18, 9, 21), fill=255); d.rectangle(P(35, 17, 39, 27), fill=255)
    f = font("Bold", 11 * S)
    d.text((22 * S, 19 * S), "ECU", font=f, fill=0, anchor="mm")

def ic_dtc(d):
    d.rounded_rectangle(P(1, 1, 33, 27), 3 * S, outline=255, width=int(2.6 * S))
    d.line(P(5, 16, 10, 16, 13, 9, 17, 22, 20, 13, 23, 16, 28, 16), fill=255, width=2 * S, joint="curve")
    d.ellipse(P(22, 16, 36, 30), fill=0)
    d.ellipse(P(23, 17, 34, 28), outline=255, width=int(2.6 * S))
    d.line(P(32, 26, 38, 32), fill=255, width=int(3.6 * S))

def ic_live(d):
    for x, y in ((6, 20), (17, 11), (28, 2)):
        d.rounded_rectangle(P(x, y, x + 7, 32), S, fill=255)

def ic_set(d):
    cx, cy, pts = 20, 17, []
    for i in range(8):
        a = i * math.pi / 4
        for da, rad in ((-0.30, 12), (-0.19, 16.5), (0.19, 16.5), (0.30, 12)):
            pts.append(((cx + rad * math.cos(a + da)) * S, (cy + rad * math.sin(a + da)) * S))
    d.polygon(pts, fill=255)
    d.ellipse(P(cx - 6, cy - 6, cx + 6, cy + 6), fill=0)

def ic_dev(d):   # hộp thiết bị có màn hình, đang phát sóng kết nối
    d.rounded_rectangle(P(2, 12, 31, 33), 4 * S, fill=255)
    d.rounded_rectangle(P(6, 16, 23, 29), 1 * S, fill=0)
    d.line(P(8, 23, 11, 23, 13, 19, 16, 26, 18, 23, 21, 23), fill=255, width=int(1.7 * S), joint="curve")
    d.ellipse(P(25.5, 21, 29, 24.5), fill=0)
    for r in (5.5, 10.5):
        d.arc(P(27 - r, 11.5 - r, 27 + r, 11.5 + r), 272, 358, fill=255, width=int(3 * S))

def ic_dev_s(d):   # cùng hình, cỡ 20x20 cho cột mục
    d.rounded_rectangle(P(1, 8, 16, 19), int(2.5 * S), fill=255)
    d.rectangle(P(3.5, 10.5, 11, 16.5), fill=0)
    d.ellipse(P(12.5, 12.5, 14.5, 14.5), fill=0)
    for r in (3.2, 6.4):
        d.arc(P(13 - r, 7.5 - r, 13 + r, 7.5 + r), 272, 358, fill=255, width=int(1.7 * S))

# ---------------------------------------------------------------- đầu xe: ảnh màu lấy nguyên từ bản thiết kế
def pic_def(name, box, height, width=0, edge=(1, 1, 1, 1), erase=True):
    """Ảnh 256 màu lấy nguyên từ bản thiết kế, lưu PHẦN SÁNG HƠN NỀN (đen = không có gì) để đặt lên nền nào cũng liền.
    edge = bề rộng (điểm ảnh gốc) làm mờ ở mép trái, phải, trên, dưới."""
    a = ref.copy()
    bg = np.median(ref[450:480, 990:1030].reshape(-1, 3), axis=0)
    if erase:
        a[412:446, 960:1162] = bg                              # xoá đường kẻ cạnh khẩu hiệu
    x0, y0, x1, y1 = box
    d = np.clip((a[y0:y1, x0:x1] - bg - 3) * 1.012, 0, 255)
    if not erase:
        d[:, :44] = 0                                          # viền khung ở mép trái ảnh gốc
    yy, xx = np.mgrid[0:d.shape[0], 0:d.shape[1]]
    l, r, t, bt = edge
    fade = np.clip(np.minimum.reduce([xx / float(l), (d.shape[1] - 1 - xx) / float(r), yy / float(t), (d.shape[0] - 1 - yy) / float(bt)]), 0, 1)
    im = Image.fromarray((d * fade[..., None]).astype(np.uint8))
    w = width or int(round(im.width * height / im.height))
    q = im.resize((w, height), Image.LANCZOS).quantize(colors=256, method=Image.MEDIANCUT, kmeans=4, dither=Image.NONE)
    pal = (q.getpalette() + [0] * 768)[:768]
    idx = q.tobytes()
    rows = gb.BAND_MAX // w
    bands = []
    for i, y in enumerate(range(0, height, rows)):
        raw = idx[y * w:(y + rows) * w]
        co = gb.zlib.compressobj(9, gb.zlib.DEFLATED, -15, 9)
        z = co.compress(raw) + co.flush()
        arr("%s_%d" % (name, i), z)
        bands.append("{%d,%d,%d,%s_%d}" % (y, len(raw) // w, len(z), name, i))
    out.append("static const brand::Band %s_B[] = {%s};" % (name, ", ".join(bands)))
    out.append("static const uint32_t %s_PAL[256] = {%s};" % (name, ",".join("0x%02X%02X%02X" % tuple(pal[k * 3:k * 3 + 3]) for k in range(256))))
    out.append("static const Pic %s = {%d,%d,%d,%s_B,%s_PAL};" % (name, w, height, len(bands), name, name))

out.append("struct Pic { uint16_t w, h, nb; const brand::Band* b; const uint32_t* pal; };")
logo()
pic_def("HERO", (0, 128, 1536, 486), 112, width=480, edge=(130, 34, 22, 22), erase=False)   # trang chính (giao diện tối)
pic_def("BIKE", (1040, 135, 1516, 505), 124, edge=(120, 24, 24, 50))     # trang Đọc ECU, và trang chính giao diện sáng
pic_def("BIKE_S", (1040, 135, 1516, 505), 78, edge=(150, 60, 40, 90))    # lòng đồng hồ vòng tua

icon("IC_ECU", ic_ecu); icon("IC_DTC", ic_dtc); icon("IC_LIVE", ic_live); icon("IC_SET", ic_set); icon("IC_DEV", ic_dev); icon("IC_DEV_S", ic_dev_s, 20, 20)
text("T_READ", "Đọc ECU", 13)
text("T_DTC", "Chẩn đoán lỗi", 12)
text("T_LIVE1", "Dữ liệu", 12); text("T_LIVE2", "thời gian thực", 12)
text("T_SET", "Cài đặt", 13)
text("T_INFO1", "Thiết bị", 12); text("T_INFO2", "& kết nối", 12)
text("T_DEVICE", "Thiết bị & kết nối", 14)
text("V_TRY", "Dùng thử giao diện", 13)
text("V_GAUGE1", "Đồng hồ", 12, "Medium"); text("V_GAUGE2", "vòng tua", 12, "Medium")
text("V_NEEDECU", "Cần kết nối ECU trước", 12, "Medium")
text("V_TRYING", "Đang dùng thử – dữ liệu mô phỏng, không phải ECU", 12, "Medium")
# tên mã lỗi PGM-FI theo số chính (tham khảo; phải đối chiếu sổ sửa chữa đúng đời xe)
for n, t in (("MAP", "Cảm biến áp suất cổ hút (MAP)"), ("ECT", "Cảm biến nhiệt độ máy (ECT)"), ("TPS", "Cảm biến vị trí bướm ga (TP)"),
             ("IAT", "Cảm biến nhiệt độ khí nạp (IAT)"), ("VSS", "Cảm biến tốc độ xe"), ("INJ", "Mạch kim phun"),
             ("CKP", "Cảm biến đánh lửa (CKP)"), ("O2", "Cảm biến oxy (O2)"), ("O2H", "Bộ sấy cảm biến oxy"),
             ("IACV", "Van khí cầm chừng (IACV)"), ("EEP", "Bộ nhớ EEPROM trong ECU"), ("BANK", "Cảm biến góc nghiêng xe"),
             ("UNKNOWN", "Chưa có mô tả cho mã này")):
    text("D_" + n, t, 15)
text("D_HINT", "Kiểm tra giắc cắm, dây dẫn rồi đến linh kiện.", 12, "Medium")
text("D_HINT_ECU", "Nên đưa xe tới thợ để kiểm tra ECU.", 12, "Medium")
text("D_REF", "Tham khảo – đối chiếu sổ sửa chữa đúng đời xe.", 11, "Medium")
text("D_CLOSE", "Đóng", 13)
text("T_TAG", "Chẩn đoán thông minh - Đồng hành bền bỉ", 11, "Medium", 0.2)
text("TITLE_READ", "Đọc ECU", 17)
out += ["", "}  // namespace home", ""]
open(OUT, "w", encoding="utf-8", newline="\n").write("\n".join(out))
print("dữ liệu: %d byte" % total)
