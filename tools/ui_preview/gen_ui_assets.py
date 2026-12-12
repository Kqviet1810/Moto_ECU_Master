#!/usr/bin/env python3
"""Sinh firmware/MotoECU_UI/assets.h: nhãn tiếng Việt, icon, phông số, hình xe Vision.

Vì sao phải sinh sẵn: phông dựng sẵn của LovyanGFX/TFT_eSPI không có chữ tiếng Việt
có dấu. Nhãn được vẽ bằng phông Inter (có đủ dấu tiếng Việt) rồi lưu thành mặt nạ
alpha 8 bit; firmware chỉ việc tô màu và đặt lên màn hình.

Chạy:  python3 tools/ui_preview/gen_ui_assets.py [--font-dir /đường/dẫn/Inter] [--out file.h]
Cần:   pip install pillow  và bộ phông Inter (*.otf). Không có Inter thì dùng DejaVu.
Muốn đổi hình xe: thay hàm draw_vision() hoặc dùng --vision-png ảnh_của_bạn.png
(ảnh được thu nhỏ vừa khung 168x104, nền trong suốt sẽ được trộn với màu nền UI).
"""
import argparse
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_OUT = os.path.join(HERE, "..", "..", "firmware", "MotoECU_UI", "assets.h")

BG = (0x0B, 0x0F, 0x14)          # phải trùng C_BG trong ui.h
ACCENT = (0x22, 0xD3, 0xEE)

VISION_W, VISION_H = 168, 104
VISION_OUT_W, VISION_OUT_H = 120, 75   # kích thước hình xe thật sự đưa vào firmware
ICON = 26                         # icon vuông 26x26

# ----------------------------------------------------------------------------------
# Thông số hiển thị. THỨ TỰ PHẢI TRÙNG enum Metric trong ui.h.
# (id, nhãn thẻ 2 dòng, nhãn thẻ 1 dòng, tiêu đề trang chi tiết, id đơn vị, icon)
# ----------------------------------------------------------------------------------
METRICS = [
    ("RPM",   ["Tốc độ", "động cơ (RPM)"],   "Vòng tua (RPM)",     "Tốc độ động cơ (RPM)",        "RPM", "speed"),
    ("ECT",   ["Nhiệt độ", "động cơ (ECT)"], "Nhiệt độ động cơ",   "Nhiệt độ động cơ (ECT)",      "C",   "thermo"),
    ("IAT",   ["Nhiệt độ", "khí nạp (IAT)"], "Nhiệt độ khí nạp",   "Nhiệt độ khí nạp (IAT)",      "C",   "wind"),
    ("TPS",   ["Bướm ga", "mở (TPS)"],   "Góc mở bướm ga",     "Góc mở bướm ga (TPS)",        "PCT", "throttle"),
    ("MAP",   ["Áp suất", "nạp (MAP)"], "Áp suất nạp (MAP)", "Áp suất đường ống nạp (MAP)", "KPA", "bars"),
    ("O2",    ["Cảm biến", "oxy (O2)"],      "Cảm biến oxy (O2)",  "Cảm biến oxy (O2)",           "V",   "o2"),
    ("BATT",  ["Điện áp", "ắc-quy"],         "Điện áp ắc-quy",     "Điện áp ắc-quy",              "V",   "battery"),
    ("SPEED", ["Tốc độ", "xe"],              "Tốc độ xe",          "Tốc độ xe",                   "KMH", "speed"),
    ("INJ",   ["Thời gian", "phun xăng"],    "Thời gian phun",     "Thời gian phun xăng (INJ)",   "MS",  "drop"),
    ("IGN",   ["Góc đánh", "lửa sớm"],       "Góc đánh lửa sớm",   "Góc đánh lửa sớm (IGN)",      "DEG", "bolt"),
    ("DTC",   ["Mã lỗi", "đang có (DTC)"],   "Mã lỗi (DTC)",       "Mã lỗi đang có (DTC)",        "NONE", "warn"),
]

# (id, các dòng, cỡ chữ px, kiểu)  kiểu: m=Medium, s=SemiBold, bi=BoldItalic
LABELS = [
    # đơn vị
    ("UNIT_C",     ["°C"], 14, "s"),
    ("UNIT_F",     ["°F"], 14, "s"),
    ("UNIT_PCT",   ["%"], 14, "s"),
    ("UNIT_V",     ["V"], 14, "s"),
    ("UNIT_KMH",   ["km/h"], 13, "s"),
    ("UNIT_MPH",   ["mph"], 13, "s"),
    ("UNIT_KPA",   ["kPa"], 13, "s"),
    ("UNIT_MS",    ["ms"], 13, "s"),
    ("UNIT_DEG",   ["°"], 15, "s"),
    ("UNIT_RPM",   ["rpm"], 14, "m"),
    ("UNIT_NONE",  ["mã"], 13, "m"),
    # tiêu đề
    ("TITLE",      ["ECU MONITOR"], 19, "bi"),
    ("BRAND",      ["HONDA"], 18, "bi"),
    # trạng thái
    ("ST_DEMO",    ["DEMO"], 11, "s"),
    ("ST_OK",      ["ECU kết nối"], 11, "s"),
    ("ST_LOST",    ["Chưa có ECU"], 11, "s"),
    ("ST_WARN",    ["CẢNH BÁO"], 11, "s"),
    ("ST_ALARM",   ["BÁO ĐỘNG"], 11, "s"),
    # trang cài đặt – chung
    ("SET_TITLE",  ["Cài đặt"], 17, "s"),
    ("TAB_GENERAL", ["Chung"], 13, "s"),
    ("TAB_SLOTS",  ["Ô hiển thị"], 13, "s"),
    ("TAB_ALARM",  ["Cảnh báo"], 13, "s"),
    ("TAB_GAUGE",  ["Vòng tua"], 13, "s"),
    ("TAB_SENSOR", ["Cảm biến"], 13, "s"),
    ("SET_BRIGHT", ["Độ sáng màn hình"], 14, "m"),
    ("SET_DEMO",   ["Dữ liệu mô phỏng (DEMO)"], 14, "m"),
    ("SET_TEMP",   ["Đơn vị nhiệt độ"], 14, "m"),
    ("SET_SPEEDU", ["Đơn vị tốc độ"], 14, "m"),
    ("SET_CLOCK",  ["Đồng hồ"], 14, "m"),
    ("SET_HOUR",   ["Giờ"], 12, "m"),
    ("SET_MIN",    ["Phút"], 12, "m"),
    ("SET_CALIB",  ["Hiệu chuẩn cảm ứng"], 14, "s"),
    ("SET_BACK",   ["Quay lại"], 14, "s"),
    ("SET_ON",     ["BẬT"], 13, "s"),
    ("SET_OFF",    ["TẮT"], 13, "s"),
    # tab Ô hiển thị
    ("SLOT_HINT",  ["Chạm vào một ô để đổi thông số hiển thị"], 13, "m"),
    ("SLOT_GAUGE", ["Đồng hồ vòng tua"], 12, "s"),
    # tab Cảnh báo
    ("AL_PICK",    ["Thông số"], 12, "m"),
    ("AL_WARN_HI", ["Cảnh báo khi cao hơn"], 13, "m"),
    ("AL_ALARM_HI", ["Báo động khi cao hơn"], 13, "m"),
    ("AL_WARN_LO", ["Cảnh báo khi thấp hơn"], 13, "m"),
    ("AL_ALARM_LO", ["Báo động khi thấp hơn"], 13, "m"),
    ("AL_RESET",   ["Mặc định"], 13, "s"),
    ("AL_NONE",    ["Thông số này không có cảnh báo"], 13, "m"),
    # tab Vòng tua
    ("GA_MAX",     ["Vòng tua tối đa của đồng hồ"], 13, "m"),
    ("GA_RED",     ["Vạch đỏ bắt đầu từ"], 13, "m"),
    ("GA_NOTE",    ["Đặt theo thông số của xe bạn (chưa có số liệu xác nhận)"], 11, "m"),
    # tab Cảm biến
    ("SN_TPS",     ["Hiệu chuẩn bướm ga (TPS)"], 14, "s"),
    ("SN_TPS_NOTE", ["Công thức % TPS khác nhau giữa các ECU, nên cần lấy điểm 0% và 100% tại xe"], 11, "m"),
    ("SN_CLOSED",  ["Lấy điểm ga đóng (0%)"], 13, "s"),
    ("SN_OPEN",    ["Lấy điểm ga mở hết (100%)"], 13, "s"),
    ("SN_NOW",     ["Đang đọc"], 12, "m"),
    ("SN_SAVED",   ["Đã lưu"], 12, "m"),
    ("SN_NEEDLIVE", ["Cần có dữ liệu ECU hoặc bật DEMO"], 12, "m"),
    # trang chi tiết
    ("DET_HINT",   ["Chạm vào bất kỳ đâu để quay lại"], 12, "m"),
    ("DET_WINDOW", ["60 giây gần nhất"], 12, "m"),
    ("DET_MAX",    ["Cao nhất"], 12, "m"),
    ("DET_MIN",    ["Thấp nhất"], 12, "m"),
    ("DET_NODATA", ["Chưa có dữ liệu"], 14, "m"),
]
# nhãn theo thông số được thêm vào LABELS ở hàm build_metric_labels()


def build_metric_labels():
    out = []
    for mid, c2, c1, title, unit, icon in METRICS:
        out.append(("M2_" + mid, c2, 11, "m"))
        out.append(("M1_" + mid, [c1], 12, "m"))
        out.append(("MT_" + mid, [title], 16, "s"))
    return out


# phông số: (id, cỡ chữ px)  – dùng Inter SemiBold Italic cho vẻ thể thao
NUM_SIZES = [("S", 22), ("M", 40), ("G", 48), ("L", 74)]
NUM_CHARS = "0123456789.-:"

ICONS = ["thermo", "wind", "throttle", "o2", "battery", "speed", "warn", "gear", "back", "bars", "drop", "bolt"]


# ----------------------------------------------------------------------------------
def find_fonts(font_dir):
    cand = {
        "m":  ["Inter-Medium.otf", "Inter-Regular.otf"],
        "s":  ["Inter-SemiBold.otf", "Inter-Bold.otf"],
        "bi": ["Inter-BoldItalic.otf", "Inter-SemiBoldItalic.otf"],
        "n":  ["Inter-SemiBoldItalic.otf", "Inter-BoldItalic.otf"],
    }
    dirs = [font_dir] if font_dir else []
    dirs += ["/usr/share/fonts/opentype/inter", "/usr/share/fonts/truetype/inter",
             "/usr/share/fonts/truetype/dejavu", os.path.expanduser("~/.fonts")]
    found = {}
    for k, names in cand.items():
        for d in dirs:
            for n in names:
                p = os.path.join(d, n)
                if os.path.exists(p):
                    found[k] = p
                    break
            if k in found:
                break
    if len(found) < 4:  # DejaVu dự phòng
        fb = "/usr/share/fonts/truetype/dejavu/DejaVuSans%s.ttf"
        for k, suf in (("m", ""), ("s", "-Bold"), ("bi", "-BoldOblique"), ("n", "-BoldOblique")):
            found.setdefault(k, fb % suf)
        print("CẢNH BÁO: không thấy phông Inter, dùng DejaVu", file=sys.stderr)
    return found


def render_lines(lines, font, line_gap=2):
    """Vẽ nhiều dòng chữ trắng trên nền đen, cắt sát mực, trả ảnh L."""
    probe = Image.new("L", (4, 4))
    d = ImageDraw.Draw(probe)
    metrics = [d.textbbox((0, 0), ln, font=font) for ln in lines]
    asc, desc = font.getmetrics()
    lh = asc + desc + line_gap
    w = max(m[2] for m in metrics) + 4
    h = lh * len(lines) + 4
    img = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(img)
    for i, ln in enumerate(lines):
        d.text((1, 1 + i * lh), ln, font=font, fill=255)
    bbox = img.getbbox()
    if bbox is None:
        return Image.new("L", (1, 1), 0)
    return img.crop(bbox)


def supersample(draw_fn, size, factor=4):
    big = Image.new("L", (size * factor, size * factor), 0)
    draw_fn(ImageDraw.Draw(big), factor)
    return big.resize((size, size), Image.LANCZOS)


def make_icons():
    S = ICON
    icons = {}

    def thermo(d, f):
        d.rounded_rectangle([10 * f, 2 * f, 15 * f, 16 * f], radius=2.5 * f, outline=255, width=int(1.6 * f))
        d.ellipse([7 * f, 14 * f, 18 * f, 25 * f], fill=255)
        d.rectangle([11.6 * f, 8 * f, 13.4 * f, 17 * f], fill=255)
        for y in (5, 8, 11):
            d.line([18 * f, y * f, 22 * f, y * f], fill=255, width=int(1.4 * f))

    def wind(d, f):
        w = int(2 * f)
        d.arc([13 * f, 3 * f, 22 * f, 12 * f], 180, 90, fill=255, width=w)
        d.line([2 * f, 8 * f, 17.5 * f, 8 * f], fill=255, width=w)
        d.line([2 * f, 14 * f, 20 * f, 14 * f], fill=255, width=w)
        d.arc([15 * f, 10 * f, 24 * f, 19 * f], 270, 140, fill=255, width=w)
        d.line([2 * f, 20 * f, 12 * f, 20 * f], fill=255, width=w)
        d.arc([8 * f, 17 * f, 15 * f, 24 * f], 300, 100, fill=255, width=w)

    def throttle(d, f):
        w = int(2 * f)
        d.ellipse([2 * f, 2 * f, 24 * f, 24 * f], outline=255, width=w)
        d.line([2 * f, 13 * f, 24 * f, 13 * f], fill=255, width=int(1.6 * f))
        d.polygon([(7 * f, 17 * f), (19 * f, 9 * f), (20 * f, 11 * f), (8 * f, 19 * f)], fill=255)

    def o2(d, f):
        w = int(2 * f)
        d.ellipse([2 * f, 2 * f, 24 * f, 24 * f], outline=255, width=w)
        d.ellipse([6.5 * f, 7 * f, 15.5 * f, 16 * f], outline=255, width=int(1.8 * f))
        d.text((16 * f, 12 * f), "2", fill=255, font=ImageFont.truetype(ICON_FONT, int(9 * f)))

    def battery(d, f):
        d.rounded_rectangle([2 * f, 7 * f, 24 * f, 22 * f], radius=2.5 * f, outline=255, width=int(1.8 * f))
        d.rectangle([6 * f, 4 * f, 9.5 * f, 7 * f], fill=255)
        d.rectangle([16.5 * f, 4 * f, 20 * f, 7 * f], fill=255)
        d.line([6.5 * f, 14.5 * f, 11.5 * f, 14.5 * f], fill=255, width=int(1.6 * f))
        d.line([15 * f, 14.5 * f, 20 * f, 14.5 * f], fill=255, width=int(1.6 * f))
        d.line([17.5 * f, 12 * f, 17.5 * f, 17 * f], fill=255, width=int(1.6 * f))

    def speed(d, f):
        w = int(2.2 * f)
        d.arc([2 * f, 3 * f, 24 * f, 25 * f], 150, 390, fill=255, width=w)
        d.line([13 * f, 14 * f, 19 * f, 8 * f], fill=255, width=int(2 * f))
        d.ellipse([11 * f, 12 * f, 15 * f, 16 * f], fill=255)
        for a in (180, 225, 270, 315, 360):
            ang = math.radians(a)
            x0, y0 = 13 + 9.5 * math.cos(ang), 14 + 9.5 * math.sin(ang)
            x1, y1 = 13 + 7.2 * math.cos(ang), 14 + 7.2 * math.sin(ang)
            d.line([x0 * f, y0 * f, x1 * f, y1 * f], fill=255, width=int(1.2 * f))

    def warn(d, f):
        d.polygon([(13 * f, 2.5 * f), (24.5 * f, 22.5 * f), (1.5 * f, 22.5 * f)], outline=255, width=int(2 * f))
        d.rectangle([12 * f, 9 * f, 14 * f, 16 * f], fill=255)
        d.ellipse([11.8 * f, 17.5 * f, 14.2 * f, 20 * f], fill=255)

    def gear(d, f):
        cx = cy = 13 * f
        for i in range(8):
            ang = math.radians(i * 45)
            d.line([cx + 7.5 * f * math.cos(ang), cy + 7.5 * f * math.sin(ang),
                    cx + 11.5 * f * math.cos(ang), cy + 11.5 * f * math.sin(ang)], fill=255, width=int(3.6 * f))
        d.ellipse([cx - 8.5 * f, cy - 8.5 * f, cx + 8.5 * f, cy + 8.5 * f], fill=255)
        d.ellipse([cx - 3.6 * f, cy - 3.6 * f, cx + 3.6 * f, cy + 3.6 * f], fill=0)

    def back(d, f):
        w = int(2.6 * f)
        d.line([16 * f, 4 * f, 7 * f, 13 * f], fill=255, width=w)
        d.line([7 * f, 13 * f, 16 * f, 22 * f], fill=255, width=w)

    def bars(d, f):
        for i, h in enumerate((8, 13, 18)):
            x = (4 + i * 7) * f
            d.rounded_rectangle([x, (23 - h) * f, x + 4.5 * f, 23 * f], radius=1.2 * f, fill=255)
        d.line([3 * f, 25 * f, 24 * f, 25 * f], fill=255, width=int(1.2 * f))

    def drop(d, f):
        d.polygon([(13 * f, 2 * f), (21 * f, 14 * f), (13 * f, 24 * f), (5 * f, 14 * f)], fill=255)
        d.ellipse([5 * f, 11 * f, 21 * f, 25 * f], fill=255)
        d.arc([8.5 * f, 14 * f, 16 * f, 21.5 * f], 100, 190, fill=0, width=int(1.6 * f))

    def bolt(d, f):
        d.polygon([(15 * f, 1.5 * f), (5 * f, 14.5 * f), (12 * f, 14.5 * f), (10 * f, 24.5 * f),
                   (21 * f, 10.5 * f), (14 * f, 10.5 * f)], fill=255)

    fns = dict(thermo=thermo, wind=wind, throttle=throttle, o2=o2, battery=battery,
               speed=speed, warn=warn, gear=gear, back=back, bars=bars, drop=drop, bolt=bolt)
    for name in ICONS:
        icons[name] = supersample(fns[name], S)
    return icons


def make_numbers(fonts):
    sets = {}
    for key, px in NUM_SIZES:
        font = ImageFont.truetype(fonts["n"], px)
        glyphs = {}
        for ch in NUM_CHARS:
            glyphs[ch] = render_lines([ch], font, 0)
        # chiều cao chung = cao nhất của các chữ số; bỏ phần thừa phía trên/dưới
        probe = Image.new("L", (px * 2, px * 2), 0)
        # dựng lại trên ô cố định để căn đường cơ sở giống nhau
        asc, desc = font.getmetrics()
        cells = {}
        top, bot = 10 ** 9, -1
        for ch in NUM_CHARS:
            cell = Image.new("L", (px * 2, asc + desc + 4), 0)
            ImageDraw.Draw(cell).text((px // 2, 2), ch, font=font, fill=255)
            bb = cell.getbbox()
            cells[ch] = cell
            if ch.isdigit() and bb:
                top, bot = min(top, bb[1]), max(bot, bb[3])
        h = bot - top
        out = {}
        for ch, cell in cells.items():
            bb = cell.getbbox()
            ink_l, ink_r = bb[0], bb[2]
            out[ch] = (cell.crop((ink_l, top, ink_r, bot)), ink_l)
        # bề rộng ô chữ số (tabular)
        digit_w = max(out[c][0].width for c in "0123456789") + max(2, px // 14)
        sets[key] = dict(h=h, digit_w=digit_w, glyphs=out, px=px)
    return sets


# ---------------------------------------------------------------- xe Vision ----------
ICON_FONT = None


def chaikin(pts, it=2):
    for _ in range(it):
        out = []
        n = len(pts)
        for i in range(n):
            p, q = pts[i], pts[(i + 1) % n]
            out.append((0.75 * p[0] + 0.25 * q[0], 0.75 * p[1] + 0.25 * q[1]))
            out.append((0.25 * p[0] + 0.75 * q[0], 0.25 * p[1] + 0.75 * q[1]))
        pts = out
    return pts


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def draw_vision():
    """Xe tay ga Honda Vision, nhìn nghiêng, quay đầu sang phải – hình cách điệu."""
    F = 4
    W, H = VISION_W * F, VISION_H * F
    img = Image.new("RGB", (W, H), BG)

    # quầng sáng dưới xe
    glow = Image.new("RGB", (W, H), BG)
    gd = ImageDraw.Draw(glow)
    gd.ellipse([8 * F, 88 * F, 160 * F, 104 * F], fill=lerp(BG, ACCENT, 0.30))
    glow = glow.filter(ImageFilter.GaussianBlur(7 * F))
    img = glow

    d = ImageDraw.Draw(img, "RGBA")

    def poly(points, fill, smooth=2, outline=None):
        pts = chaikin(points, smooth) if smooth else points
        d.polygon([(x * F, y * F) for x, y in pts], fill=fill, outline=outline)

    def line(p, q, w, fill):
        d.line([p[0] * F, p[1] * F, q[0] * F, q[1] * F], fill=fill, width=int(w * F))
        r = w * F / 2
        for x, y in (p, q):
            d.ellipse([x * F - r, y * F - r, x * F + r, y * F + r], fill=fill)

    DARK = (0x1B, 0x24, 0x2E, 255)
    DARK2 = (0x2A, 0x36, 0x42, 255)
    TIRE = (0x0A, 0x0D, 0x11, 255)
    RIM = (0x9F, 0xB1, 0xC2, 255)
    HUB = (0xD5, 0xE0, 0xEA, 255)
    BODY_HI = (0x22, 0xD3, 0xEE, 255)
    BODY_LO = (0x0E, 0x7C, 0x93, 255)

    rear = (38, 78)
    front = (131, 78)
    R_T, R_RIM = 18, 11

    # --- bánh xe (vẽ trước để thân xe che mép trên lốp) ---
    for cx, cy in (rear, front):
        d.ellipse([(cx - R_T) * F, (cy - R_T) * F, (cx + R_T) * F, (cy + R_T) * F], fill=TIRE)
        d.ellipse([(cx - R_RIM) * F, (cy - R_RIM) * F, (cx + R_RIM) * F, (cy + R_RIM) * F],
                  fill=(0x3A, 0x47, 0x54, 255))
        d.ellipse([(cx - R_RIM + 1.6) * F, (cy - R_RIM + 1.6) * F, (cx + R_RIM - 1.6) * F, (cy + R_RIM - 1.6) * F],
                  fill=(0x14, 0x1B, 0x23, 255))
        for k in range(5):
            a = math.radians(k * 72 + 18)
            line((cx, cy), (cx + 9 * math.cos(a), cy + 9 * math.sin(a)), 1.6, RIM)
        d.ellipse([(cx - 3) * F, (cy - 3) * F, (cx + 3) * F, (cy + 3) * F], fill=HUB)

    # --- phuộc trước + giảm xóc ---
    line((124, 40), (front[0] - 1, front[1]), 4.0, DARK2)
    line((126, 40), (front[0] + 1, front[1] - 2), 1.6, (0x4B, 0x5A, 0x69, 255))

    # --- hộp số CVT + động cơ ---
    d.ellipse([46 * F, 66 * F, 68 * F, 88 * F], fill=DARK2)
    d.ellipse([50 * F, 70 * F, 64 * F, 84 * F], fill=DARK)
    # ống xả
    poly([(68, 80), (96, 82), (100, 86), (68, 87)], DARK2, smooth=1)

    # --- thân sau + đuôi ---
    poly([(8, 58), (13, 49), (30, 42), (56, 41), (70, 47), (76, 58), (70, 67), (56, 66), (38, 63),
          (22, 64), (12, 64)], BODY_LO, smooth=2)
    poly([(10, 56), (15, 49), (30, 43), (56, 42), (68, 47), (72, 53), (40, 54), (20, 58)],
         BODY_HI, smooth=2)
    # yên xe
    poly([(24, 45), (32, 37), (68, 35), (80, 39), (82, 43), (70, 46), (34, 47)], (0x14, 0x1B, 0x23, 255), smooth=2)
    # tay dắt + đèn hậu
    line((9, 47), (24, 40), 2.4, DARK2)
    d.rounded_rectangle([5 * F, 51 * F, 10 * F, 58 * F], radius=2 * F, fill=(0xEF, 0x44, 0x44, 255))

    # --- sàn để chân ---
    poly([(70, 66), (104, 66), (108, 71), (104, 77), (72, 77), (68, 72)], DARK2, smooth=2)
    d.line([72 * F, 68 * F, 102 * F, 68 * F], fill=(0x22, 0xD3, 0xEE, 120), width=int(1 * F))

    # --- yếm trước (leg shield) + đầu xe ---
    poly([(98, 70), (103, 52), (106, 36), (116, 29), (126, 31), (131, 40), (128, 56), (122, 70),
          (110, 74)], BODY_LO, smooth=2)
    poly([(104, 56), (107, 38), (116, 31), (125, 33), (129, 41), (124, 42), (116, 41), (111, 49)],
         BODY_HI, smooth=2)
    # đèn pha
    poly([(124, 34), (134, 37), (133, 43), (125, 43)], (0xF3, 0xFB, 0xFF, 255), smooth=1)
    d.ellipse([131 * F, 38 * F, 140 * F, 44 * F], fill=(0xFF, 0xFF, 0xFF, 40))
    # ghi đông + gương
    line((112, 30), (104, 25), 2.4, DARK2)
    line((104, 25), (99, 18), 1.2, RIM)
    d.ellipse([94 * F, 13 * F, 101 * F, 19 * F], fill=DARK2, outline=RIM)
    # chắn bùn trước
    poly([(120, 63), (132, 60), (146, 66), (146, 70), (136, 67), (122, 69)], BODY_HI, smooth=1)

    return img.resize((VISION_OUT_W, VISION_OUT_H), Image.LANCZOS)


def vision_from_png(path):
    src = Image.open(path).convert("RGBA")
    src.thumbnail((VISION_W, VISION_H), Image.LANCZOS)
    canvas = Image.new("RGB", (VISION_W, VISION_H), BG)
    canvas.paste(src, ((VISION_W - src.width) // 2, VISION_H - src.height), src)
    return canvas


# ---------------------------------------------------------------- xuất header --------
def c_array(name, data, per_line=24):
    lines = []
    for i in range(0, len(data), per_line):
        lines.append("  " + ",".join(str(b) for b in data[i:i + per_line]))
    return "static const uint8_t %s[] PROGMEM = {\n%s\n};\n" % (name, ",\n".join(lines))


def c_array16(name, data, per_line=16):
    lines = []
    for i in range(0, len(data), per_line):
        lines.append("  " + ",".join("0x%04X" % v for v in data[i:i + per_line]))
    return "static const uint16_t %s[] PROGMEM = {\n%s\n};\n" % (name, ",\n".join(lines))


def rgb565(r, g, b):
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def main():
    global ICON_FONT
    ap = argparse.ArgumentParser()
    ap.add_argument("--font-dir")
    ap.add_argument("--out", default=DEFAULT_OUT)
    ap.add_argument("--vision-png")
    ap.add_argument("--preview-dir", help="lưu ảnh PNG xem thử nhãn/icon/xe vào thư mục này")
    args = ap.parse_args()

    fonts = find_fonts(args.font_dir)
    ICON_FONT = fonts["s"]

    out = []
    out.append("// SINH TỰ ĐỘNG bởi tools/ui_preview/gen_ui_assets.py – ĐỪNG sửa tay.\n"
               "// Mặt nạ alpha 8 bit (nhãn, icon, phông số) và hình xe Vision RGB565.\n"
               "#pragma once\n#include <stdint.h>\n#ifndef PROGMEM\n#define PROGMEM\n#endif\n\n"
               "namespace assets {\n\n"
               "struct Mask { uint16_t w, h; const uint8_t* a; };\n\n")

    previews = {}

    # nhãn
    names = []
    tbl = []
    for ident, lines, px, kind in LABELS + build_metric_labels():
        font = ImageFont.truetype(fonts[kind], px)
        img = render_lines(lines, font, line_gap=2 if len(lines) > 1 else 0)
        data = list(img.tobytes())
        out.append(c_array("lbl_%s" % ident.lower(), data))
        names.append(ident)
        tbl.append("  {%d,%d,lbl_%s}" % (img.width, img.height, ident.lower()))
        previews["lbl_" + ident] = img
    out.append("enum LabelId : uint8_t {\n  " + ",\n  ".join("L_" + n for n in names) + ",\n  L_COUNT\n};\n")
    out.append("static const Mask LABELS[] = {\n" + ",\n".join(tbl) + "\n};\n\n")
    # bảng tra theo thông số (thứ tự = enum Metric trong ui.h)
    out.append("static const uint8_t METRIC_COUNT_ASSETS = %d;\n" % len(METRICS))
    for key, prefix in (("CARD2", "M2_"), ("CARD1", "M1_"), ("TITLE", "MT_")):
        out.append("static const uint8_t METRIC_%s[] = {%s};\n" % (
            key, ",".join("L_" + prefix + m[0] for m in METRICS)))
    out.append("static const uint8_t METRIC_UNIT[] = {%s};\n" % ",".join("L_UNIT_" + m[4] for m in METRICS))

    # icon
    icons = make_icons()
    tbl = []
    for name in ICONS:
        img = icons[name]
        out.append(c_array("ico_%s" % name, list(img.tobytes())))
        tbl.append("  {%d,%d,ico_%s}" % (img.width, img.height, name))
        previews["ico_" + name] = img
    out.append("enum IconId : uint8_t {\n  " + ",\n  ".join("I_" + n.upper() for n in ICONS) + ",\n  I_COUNT\n};\n")
    out.append("static const uint8_t METRIC_ICON[] = {%s};\n\n" % ",".join("I_" + m[5].upper() for m in METRICS))
    out.append("static const Mask ICONS[] = {\n" + ",\n".join(tbl) + "\n};\n\n")

    # phông số
    nums = make_numbers(fonts)
    out.append("struct NumFont { uint8_t h; uint8_t digit_w; const Mask* g; const uint8_t* adv; };\n"
               "// thứ tự ký tự: 0-9 . - :\n")
    for key, _px in NUM_SIZES:
        ns = nums[key]
        masks, advs = [], []
        for ci, ch in enumerate(NUM_CHARS):
            gimg, ink_l = ns["glyphs"][ch]
            out.append(c_array("num_%s_%d" % (key.lower(), ci), list(gimg.tobytes())))
            masks.append("  {%d,%d,num_%s_%d}" % (gimg.width, gimg.height, key.lower(), ci))
            advs.append(ns["digit_w"] if ch.isdigit() else gimg.width + max(2, ns["px"] // 14))
            previews["num_%s_%s" % (key, ci)] = gimg
        out.append("static const Mask num_%s_masks[] = {\n%s\n};\n" % (key.lower(), ",\n".join(masks)))
        out.append("static const uint8_t num_%s_adv[] = {%s};\n" % (key.lower(), ",".join(str(a) for a in advs)))
        out.append("static const NumFont NUM_%s = {%d,%d,num_%s_masks,num_%s_adv};\n\n"
                   % (key, ns["h"], ns["digit_w"], key.lower(), key.lower()))
    out.append('static const char NUM_CHARS[] = "%s";\n\n' % NUM_CHARS)

    # xe Vision
    vimg = vision_from_png(args.vision_png) if args.vision_png else draw_vision()
    px565 = [rgb565(*vimg.getpixel((x, y))) for y in range(vimg.height) for x in range(vimg.width)]
    out.append(c_array16("vision_pixels", px565))
    out.append("static const uint16_t VISION_W = %d, VISION_H = %d;\n\n" % (vimg.width, vimg.height))
    previews["vision"] = vimg

    out.append("}  // namespace assets\n")

    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "w", encoding="utf-8") as f:
        f.write("\n".join(out))
    print("đã ghi", os.path.abspath(args.out), "(%d KB)" % (os.path.getsize(args.out) // 1024))

    if args.preview_dir:
        os.makedirs(args.preview_dir, exist_ok=True)
        for k, im in previews.items():
            if k == "vision":
                im.save(os.path.join(args.preview_dir, "vision.png"))
            else:
                big = im.resize((im.width * 3, im.height * 3), Image.NEAREST)
                big.save(os.path.join(args.preview_dir, k + ".png"))
        # tấm ghép nhãn
        allv = LABELS + build_metric_labels()
        sheet = Image.new("L", (900, 40 * (len(allv) // 2 + 2)), 0)
        y = [4, 4]
        for ident, *_ in allv:
            im = previews["lbl_" + ident]
            col = 0 if y[0] <= y[1] else 1
            sheet.paste(im, (10 + col * 450, y[col]))
            y[col] += im.height + 8
        sheet.save(os.path.join(args.preview_dir, "labels_sheet.png"))


if __name__ == "__main__":
    main()
