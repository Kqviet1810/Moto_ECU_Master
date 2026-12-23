#!/usr/bin/env python3
"""Sinh firmware/MotoECU/src/ui/assets.h: nhãn tiếng Việt, icon, phông số, hình xe Vision.

Vì sao phải sinh sẵn: phông dựng sẵn của LovyanGFX/TFT_eSPI không có chữ tiếng Việt có dấu.
Nhãn được vẽ bằng phông Barlow (SIL OFL, thư mục fonts/, có đủ dấu tiếng Việt) rồi lưu thành mặt nạ
alpha 8 bit; firmware chỉ việc tô màu và đặt lên màn hình. Icon vẽ bằng SVG nét mảnh (cairosvg).
Hình xe Vision là minh hoạ SVG tự vẽ (vision_art.py).

Chạy:  python3 tools/ui_preview/gen_ui_assets.py [--out file.h] [--vision-png xe.png]
Cần:   pip install pillow cairosvg
"""
import argparse
import io
import math
import os
import sys
import zlib

import re

try:
    import cairosvg
except (ImportError, OSError):  # không có cairosvg: dùng lại icon cũ và hình xe đã có trong assets.h (xem reuse_existing)
    cairosvg = None
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ui_extra  # noqa: E402
if cairosvg:
    import vision_art  # noqa: E402

DEFAULT_OUT = os.path.join(HERE, "..", "..", "firmware", "MotoECU", "src", "ui", "assets.h")
FONT_DIR = os.path.join(HERE, "fonts")

BG = (0x0A, 0x10, 0x20)          # phải trùng col::BG trong ui.h
VISION_W_OUT = 124               # bề rộng hình xe đưa vào firmware (chiều cao tự tính theo tỉ lệ)
ICON = 20                        # icon vuông 20x20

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

# (id, các dòng, cỡ chữ px, kiểu)  kiểu: r=Regular m=Medium s=SemiBold b=Bold; thêm "+x" = giãn chữ x px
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
    ("TITLE",      ["ECU MONITOR"], 15, "s+1.6"),
    ("BRAND",      ["HONDA"], 15, "b+2.2"),
    # trạng thái
    ("ST_DEMO",    ["DEMO"], 12, "m+0.8"),
    ("ST_OK",      ["ECU kết nối"], 12, "m"),
    ("ST_LOST",    ["Chưa có ECU"], 12, "m"),
    ("ST_WARN",    ["CẢNH BÁO"], 12, "m+0.8"),
    ("ST_ALARM",   ["BÁO ĐỘNG"], 12, "m+0.8"),
    # trang cài đặt – chung
    ("SET_TITLE",  ["Cài đặt"], 17, "s"),
    ("SET_BRIGHT", ["Độ sáng màn hình"], 14, "m"),
    ("SET_DEMO",   ["Dữ liệu mô phỏng (DEMO)"], 14, "m"),
    ("SET_TEMP",   ["Đơn vị nhiệt độ"], 14, "m"),
    ("SET_SPEEDU", ["Đơn vị tốc độ"], 14, "m"),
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
    # ---- trang Kết nối ECU ----
    ("LK_TITLE",   ["Kết nối ECU"], 17, "s"),
    ("LK_T_OVER",  ["Tổng quan"], 13, "s"),
    ("LK_T_TABLES", ["Chi tiết"], 13, "s"),
    ("LK_T_LAYOUT", ["Bố cục"], 13, "s"),
    ("LK_T_DTC",   ["Mã lỗi"], 13, "s"),
    ("LK_T_ANALYZE", ["Phân tích"], 13, "s"),
    ("LS_IDLE",    ["Chưa kết nối"], 15, "s"),
    ("LS_PROBING", ["Đang dò ECU…"], 15, "s"),
    ("LS_CONN",    ["Đã kết nối"], 15, "s"),
    ("LS_LOST",    ["Mất kết nối – đang nối lại"], 15, "s"),
    ("LS_FAILED",  ["Không dò được ECU"], 15, "s"),
    ("LS_DEMO",    ["DEMO đang bật – dữ liệu mô phỏng, không phải ECU"], 13, "m"),
    ("SRC_TITLE",  ["Nguồn dữ liệu ECU (dùng ở lần kết nối sau)"], 12, "m"),
    ("SRC_SIM",    ["Mô phỏng"], 13, "s"),
    ("SRC_REAL",   ["K-line thật"], 13, "s"),
    ("LS_SIM",     ["ECU MÔ PHỎNG – không phải xe thật"], 12, "s"),
    ("FR_STUCK",   ["Đường K bị kéo thấp – kiểm tra dây / chân"], 12, "m"),
    ("FR_BUSY",    ["Đường K đang có tín hiệu – không phát để khỏi phá bus"], 12, "m"),
    ("FR_NORESP",  ["ECU không trả lời ở mọi tổ hợp đã thử"], 12, "m"),
    ("FR_ABORT",   ["Đã hủy theo yêu cầu"], 12, "m"),
    ("FR_BLOCK",   ["Một lệnh bị chính sách an toàn chặn"], 12, "m"),
    ("BT_CONNECT", ["Kết nối"], 13, "s"),
    ("BT_RECONNECT", ["Kết nối lại"], 13, "s"),
    ("BT_CANCEL",  ["Hủy"], 13, "s"),
    ("BT_REREAD",  ["Đọc lại"], 13, "s"),
    ("BT_START",   ["Bắt đầu chụp"], 13, "s"),
    ("BT_STOP",    ["Dừng"], 13, "s"),
    ("BT_LOGSAVE", ["Lưu log"], 13, "s"),
    ("BT_LOGDUMP", ["Xuất Serial"], 13, "s"),
    ("SG_PRE",     ["Kiểm tra đường K"], 13, "m"),
    ("SG_WAKE",    ["Đánh thức ECU"], 13, "m"),
    ("SG_ID",      ["Nhận diện ECU"], 13, "m"),
    ("SG_TBL",     ["Kiểm kê bảng dữ liệu"], 13, "m"),
    ("SG_LAYOUT",  ["Đoán bố cục byte"], 13, "m"),
    ("KV_WAKE",    ["Đánh thức"], 12, "m"),
    ("KV_ECHO",    ["Echo"], 12, "m"),
    ("KV_ECM",     ["ECM ID"], 12, "m"),
    ("KV_PROFILE", ["Hồ sơ"], 12, "m"),
    ("KV_LAYOUT",  ["Bố cục"], 12, "m"),
    ("KV_FRAMES",  ["Khung nhận"], 12, "m"),
    ("KV_RECON",   ["Nối lại"], 12, "m"),
    ("KV_TIME",    ["Thời gian"], 12, "m"),
    ("KV_ATTEMPT", ["Lần thử"], 12, "m"),
    ("KV_TABLE",   ["Bảng chính"], 12, "m"),
    ("KV_SCORED",  ["Khung chấm"], 12, "m"),
    ("V_YES",      ["có"], 12, "m"),
    ("V_NO",       ["không"], 12, "m"),
    ("V_UNK",      ["chưa rõ"], 12, "m"),
    ("YR_HINT",    ["Đời xe (dùng ở lần dò sau)"], 12, "m"),
    ("V_NODB",     ["chưa có trong cơ sở dữ liệu"], 12, "m"),
    ("VD_CONF",    ["Ứng viên – chưa xác nhận trên xe"], 14, "s"),
    ("VD_AMB",     ["Chưa chắc chắn – nhiều bố cục gần điểm nhau"], 14, "s"),
    ("VD_NONE",    ["Không nhận dạng được bố cục"], 14, "s"),
    ("VD_VERIF",   ["Đã đối chiếu với log xe thật"], 14, "s"),
    ("VD_NOTE_VERIF", ["Chỉ đúng cho dòng xe đã có log đối chiếu; xe khác vẫn là ứng viên."], 12, "m"),
    ("VD_MIXED",   ["Một phần là ứng viên (chấm vàng)"], 14, "s"),
    ("VD_NOTE_MIXED", ["Các giá trị có chấm vàng chưa được đối chiếu với xe thật."], 12, "m"),
    ("VD_WAIT",    ["Chưa có kết quả bố cục"], 14, "s"),
    ("VD_NOTE_CONF", ["Giá trị hợp lý về vật lý, nhưng CHƯA được đối chiếu với xe thật."], 12, "m"),
    ("VD_NOTE_AMB", ["Số liệu hiển thị là bố cục điểm cao nhất – hãy kiểm tra bằng cách vặn ga."], 12, "m"),
    ("VD_NOTE_NONE", ["Không hiển thị số liệu. Dùng tab Phân tích để xem byte thô."], 12, "m"),
    ("LY_RANK",    ["Xếp hạng bố cục"], 12, "m"),
    ("LY_VIOL",    ["vi phạm"], 11, "m"),
    ("TB_DATA",    ["Có dữ liệu"], 12, "m"),
    ("TB_EMPTY",   ["Rỗng"], 12, "m"),
    ("TB_SILENT",  ["Im lặng"], 12, "m"),
    ("TB_BAD",     ["Lỗi khung"], 12, "m"),
    ("TB_LIST",    ["Bảng đọc được (mã : số byte)"], 12, "m"),
    ("TB_NONE",    ["Chưa kiểm kê bảng nào"], 13, "m"),
    ("TB_TECH",    ["Chế độ kỹ thuật: quét 0x00–0xFF"], 13, "m"),
    ("TB_TECHNOTE", ["Áp dụng ở lần kết nối kế tiếp. Chỉ phát lệnh đọc bảng (0x71)."], 11, "m"),
    ("DT_CUR",     ["Đang có"], 13, "s"),
    ("DT_STO",     ["Đã lưu"], 13, "s"),
    ("DT_NONE",    ["Không có mã lỗi"], 13, "m"),
    ("DT_NOTREAD", ["Chưa đọc"], 13, "m"),
    ("DT_NOTE",    ["Chỉ đọc. Xóa mã lỗi bị khóa trong firmware."], 12, "m"),
    ("AN_HOWTO1",  ["Nổ máy, rồi vặn ga lên xuống chậm khoảng 20–30 giây."], 12, "m"),
    ("AN_HOWTO2",  ["Bấm Dừng để xem byte nào bám theo vòng tua."], 12, "m"),
    ("AN_NEEDCONN", ["Cần kết nối ECU trước"], 13, "m"),
    ("AN_CAPTURING", ["Đang chụp…"], 13, "s"),
    ("AN_DONE",    ["Đã chụp xong"], 13, "s"),
    ("AN_IDLE",    ["Chưa chụp"], 13, "m"),
    ("CL_FOLLOW",  ["theo vòng tua"], 11, "m"),
    ("CL_ANTI",    ["ngược vòng tua"], 11, "m"),
    ("CL_CONST",   ["hằng số"], 11, "m"),
    ("CL_VARY",    ["biến thiên"], 11, "m"),
    ("AN_FRAMES",  ["khung"], 11, "m"),
    ("LG_SAVED",   ["Đã lưu log"], 12, "s"),
    ("LG_FAIL",    ["Lưu log thất bại"], 12, "s"),
    ("LG_SENT",    ["Đã xuất log ra Serial"], 12, "s"),
    ("ST_CAND",    ["ECU · ứng viên"], 12, "m"),
    ("ST_PROBE",   ["Đang dò ECU"], 12, "m"),
    ("CAND_TAG",   ["Ứng viên – chưa xác nhận trên xe này"], 11, "m"),
]
# nhãn theo thông số được thêm vào LABELS ở hàm build_metric_labels()


def build_metric_labels():
    out = []
    for mid, c2, c1, title, unit, icon in METRICS:
        out.append(("M2_" + mid, c2, 12, "m"))
        out.append(("M1_" + mid, [c1], 13, "m"))
        out.append(("MT_" + mid, [title], 17, "s"))
    return out


ALL_LABELS = LABELS + ui_extra.EXTRA_LABELS + build_metric_labels()

# Hệ số tăng cỡ chữ của mọi nhãn (cỡ ghi trong bảng là cỡ gốc). 1.0 = như bản đầu; người dùng muốn chữ to hơn một chút.
TEXT_BUMP = 1.15
import os
LABEL_LEVELS = int(os.environ.get("LABEL_LEVELS", "16"))
# Nhãn giữ cỡ gốc vì chỗ chứa quá sát (thanh tab, chú thích dài).
NO_BUMP = {"SRC_TITLE", "VP_MANUAL", "SLOT_HINT", "NT_P_WARN", "NT_P_CONF", "FH_1", "FH_2", "FH_3"}
NO_BUMP |= {"CAT_%s_S" % k for k in ("SCREEN", "GENERAL", "SLOTS", "ALARM", "GAUGE", "SENSOR", "NET", "INFO")}


def bump(ident, px):
    if ident in NO_BUMP or ident.startswith(("TAB_", "M2_", "M1_")):
        return px
    return int(round(px * TEXT_BUMP))


# Nhãn bản màn hình dọc (320 px): đoạn dài của bản ngang được ngắt dòng lại theo bề rộng cho trước (px). (id mới, [id nguồn], bề rộng tối đa)
PORTRAIT_WRAPS = [
    ("LS_DEMO_P", ["LS_DEMO"], 290), ("FR_BUSY_P", ["FR_BUSY"], 290), ("VD_AMB_P", ["VD_AMB"], 280),
    ("VD_NOTE_VERIF_P", ["VD_NOTE_VERIF"], 296), ("VD_NOTE_MIXED_P", ["VD_NOTE_MIXED"], 296), ("VD_NOTE_CONF_P", ["VD_NOTE_CONF"], 296),
    ("VD_NOTE_AMB_P", ["VD_NOTE_AMB"], 296), ("VD_NOTE_NONE_P", ["VD_NOTE_NONE"], 296),
    ("TB_TECHNOTE_P", ["TB_TECHNOTE"], 296), ("AN_HOWTO_P", ["AN_HOWTO1", "AN_HOWTO2"], 296),
    ("VP_AUTO_N_P", ["VP_AUTO_N"], 236), ("VP_NOTE_P", ["VP_NOTE"], 296),
    ("NT_NEEDSTA_P", ["NT_NEEDSTA"], 296), ("NT_IPHONE_P", ["NT_IPHONE"], 296), ("NT_P_CONF_P", ["NT_P_CONF"], 296),
    ("NT_P_WARN_P", ["NT_P_WARN"], 296),
    ("RS_B1_P", ["RS_B1"], 258), ("RS_B2_P", ["RS_B2"], 258), ("RS_B3_P", ["RS_B3"], 258),
    ("CS_ONE_P", ["CS_ONE"], 296), ("CS_NOTE_P", ["CS_NOTE"], 296),
    ("CS_D1_P", ["CS_D1"], 246), ("CS_D2_P", ["CS_D2"], 246), ("CS_D3_P", ["CS_D3"], 246), ("CS_D4_P", ["CS_D4"], 246), ("CS_D5_P", ["CS_D5"], 246),
    ("FR_TEXT_P", ["FR_TEXT"], 246),
    ("NG_TEXT_P", ["NG_TEXT"], 250),
    ("ST_NOVEH_P", ["ST_NOVEH"], 296), ("ST_SURE_P", ["ST_SURE"], 250), ("ST_SURE2_P", ["ST_SURE2"], 250), ("ST_SURE3_P", ["ST_SURE3"], 250),
] + [("TM_B%d_P" % i, ["TM_B%d" % i], 258) for i in range(1, 10)] + [("TM_T%d_P" % i, ["TM_T%d" % i], 258) for i in (2, 3, 6, 9)]


def portrait_wraps(fonts):
    src = {i: (l, px, k) for i, l, px, k in ALL_LABELS}
    out = []
    probe = ImageDraw.Draw(Image.new("L", (4, 4)))
    for new, srcs, maxw in PORTRAIT_WRAPS:
        px, kind = src[srcs[0]][1], src[srcs[0]][2]
        text = " ".join(" ".join(src[i][0]) for i in srcs)
        bullet = text.lstrip().startswith("•")
        if bullet:
            text = text.lstrip()[1:]
        words = text.split()
        key, _, trk = kind.partition("+")
        font = ImageFont.truetype(fonts[key], int(round(px * TEXT_BUMP)) if srcs[0] not in NO_BUMP else px)
        first, rest = ("•  " if bullet else ""), ("   " if bullet else "")
        lines, cur = [], []
        for w in words:
            pre = first if not lines else rest
            if cur and probe.textlength(pre + " ".join(cur + [w]), font=font) > maxw:
                lines.append(pre + " ".join(cur))
                cur = [w]
            else:
                cur.append(w)
        lines.append((first if not lines else rest) + " ".join(cur))
        out.append((new, lines, px, kind))
        if srcs[0] in NO_BUMP:
            NO_BUMP.add(new)
    return out


# phông số: (id, cỡ chữ px) – Barlow Semi Condensed SemiBold, chữ số đứng, ô cố định (tabular)
NUM_SIZES = [("S", 20), ("M", 38), ("G", 52), ("L", 72)]
NUM_CHARS = "0123456789.-:ABCDEF"

# phông ASCII (0x20..0x7E) cho mã hex, id, số: ô cố định theo từng ký tự, cao chung
ASC_SIZES = [("S", 12, "m"), ("M", 14, "s")]
ASC_FIRST, ASC_LAST = 0x20, 0x7E

CAIRO_ICONS = ["thermo", "wind", "throttle", "o2", "battery", "speed", "warn", "gear", "back", "bars", "drop", "bolt"]  # vẽ bằng SVG
ICONS = CAIRO_ICONS + ui_extra.EXTRA_ICONS                                                                                  # + icon vẽ bằng Pillow


def reuse_existing(path):
    """Đọc lại icon SVG và hình xe từ assets.h hiện có khi máy không có cairosvg (kết quả giống hệt lần sinh trước)."""
    txt = open(path, encoding="utf-8").read()
    icons = {}
    for name in CAIRO_ICONS:
        m = re.search(r"ico_%s\[\] PROGMEM = \{([^}]*)\}" % name, txt)
        if not m:
            sys.exit("assets.h hiện có không chứa icon %s; cần cài cairosvg để sinh lại" % name)
        icons[name] = Image.frombytes("L", (ICON, ICON), bytes(int(v) for v in m.group(1).split(",")))
    m = re.search(r"vision_pixels\[\] PROGMEM = \{([^}]*)\}", txt)
    wh = re.search(r"VISION_W = (\d+), VISION_H = (\d+)", txt)
    if not (m and wh):
        sys.exit("assets.h hiện có không chứa hình xe; cần cài cairosvg để sinh lại")
    w, h = int(wh.group(1)), int(wh.group(2))
    px = [int(v, 16) for v in m.group(1).replace("\n", "").split(",") if v.strip()]
    img = Image.new("RGB", (w, h))
    for i, v in enumerate(px):
        r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31
        img.putpixel((i % w, i // w), ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)))
    return icons, img, px, (w, h)


# ----------------------------------------------------------------------------------
def find_fonts(font_dir=None):
    d = font_dir or FONT_DIR
    names = {"r": "Barlow-Regular.ttf", "m": "Barlow-Medium.ttf", "s": "Barlow-SemiBold.ttf",
             "b": "Barlow-Bold.ttf", "n": "BarlowSemiCondensed-SemiBold.ttf"}
    found = {}
    for k, n in names.items():
        p = os.path.join(d, n)
        if not os.path.exists(p):
            sys.exit("Thiếu phông %s (xem thư mục fonts/)" % p)
        found[k] = p
    return found


def render_lines(lines, font, line_gap=2, track=0.0):
    """Vẽ nhiều dòng chữ trắng trên nền đen, cắt sát mực, trả ảnh L. track = giãn chữ (px)."""
    probe = Image.new("L", (4, 4))
    d = ImageDraw.Draw(probe)
    asc, desc = font.getmetrics()
    lh = asc + desc + line_gap

    def width(ln):
        if not track:
            return d.textbbox((0, 0), ln, font=font)[2]
        return int(sum(d.textlength(c, font=font) + track for c in ln)) + 2

    pad = int(font.size * 0.6) + 2   # dấu tiếng Việt vượt lên trên đường ascent của phông → chừa chỗ, khỏi bị cắt
    w = max(width(ln) for ln in lines) + 6
    h = lh * len(lines) + 4 + 2 * pad
    img = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(img)
    for i, ln in enumerate(lines):
        if not track:
            d.text((2, pad + i * lh), ln, font=font, fill=255)
        else:
            x = 2.0
            for c in ln:
                d.text((x, pad + i * lh), c, font=font, fill=255)
                x += d.textlength(c, font=font) + track
    bbox = img.getbbox()
    if bbox is None:
        return Image.new("L", (1, 1), 0)
    return img.crop(bbox)


def _gear_path(cx=12, cy=12, ro=9.6, ri=7.3, teeth=8):
    pts = []
    for i in range(teeth):
        a0 = 2 * math.pi * i / teeth
        step = 2 * math.pi / teeth
        for frac, r in ((0.0, ri), (0.18, ri), (0.30, ro), (0.58, ro), (0.70, ri)):
            a = a0 + step * frac
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return "M" + " L".join("%.2f,%.2f" % p for p in pts) + " Z"


ICON_SVG = {
    "thermo": '<path d="M10 14.3V5.2a2 2 0 0 1 4 0v9.1a4.2 4.2 0 1 1-4 0z"/><path d="M12 9.5v7.2"/>'
              '<circle cx="12" cy="17.4" r="1.7" fill="#fff"/><path d="M16.8 5.5h2.4M16.8 9h1.8M16.8 12.5h2.4"/>',
    "wind": '<path d="M3 8.5h10.2a2.6 2.6 0 1 0-2.6-2.6"/><path d="M3 12.5h14.6a2.6 2.6 0 1 1-2.6 2.6"/>'
            '<path d="M3 16.5h7.6a2.1 2.1 0 1 1-2.1 2.1"/>',
    "throttle": '<circle cx="12" cy="12" r="9"/><path d="M6.6 16.6 17.4 7.4"/><circle cx="12" cy="12" r="1.5" fill="#fff"/>',
    "o2": '<circle cx="12" cy="12" r="9.2"/><path d="M8.2 6.8 16 17.4M12.2 12.3 8.2 17.2"/>',
    "battery": '<rect x="3" y="8" width="18" height="11.5" rx="1.8"/><path d="M7 8V5.6h3V8M14 8V5.6h3V8"/>'
               '<path d="M6.4 13.8h3.4M14.2 13.8h3.4M15.9 12.1v3.4"/>',
    "speed": '<path d="M5.4 18.6a9 9 0 1 1 13.2 0"/><path d="M12 13.6l4.4-4.6"/><circle cx="12" cy="13.6" r="1.6" fill="#fff"/>'
             '<path d="M12 4.6v1.6M5.2 12H6.8M17.2 12h1.6"/>',
    "warn": '<path d="M12 3.6 21.8 20.4H2.2z"/><path d="M12 9.8v5M12 17.5v.1"/>',
    "gear": '<path d="%s"/><circle cx="12" cy="12" r="3"/>' % _gear_path(),
    "back": '<path d="M14.6 5 7.6 12l7 7"/>',
    "bars": '<rect x="4" y="12.5" width="3.6" height="7.5" rx="0.8"/><rect x="10.2" y="8" width="3.6" height="12" rx="0.8"/>'
            '<rect x="16.4" y="4" width="3.6" height="16" rx="0.8"/>',
    "drop": '<path d="M12 3c3.7 4.5 6.2 7.7 6.2 11a6.2 6.2 0 0 1-12.4 0c0-3.3 2.5-6.5 6.2-11z"/>'
            '<path d="M9 14.6a3 3 0 0 0 3 3"/>',
    "bolt": '<path d="M13.2 2.6 5.4 13.4h5.8l-.9 8L18.6 10.2h-5.9z"/>',
}


def make_icons():
    out = {}
    for name in CAIRO_ICONS:
        svg = ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="%d" height="%d" fill="none" '
               'stroke="#fff" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">%s</svg>'
               % (ICON * 4, ICON * 4, ICON_SVG[name]))
        png = cairosvg.svg2png(bytestring=svg.encode())
        im = Image.open(io.BytesIO(png)).convert("RGBA").getchannel("A")
        out[name] = im.resize((ICON, ICON), Image.LANCZOS)
    out.update(ui_extra.make_extra_icons(ICON))
    return out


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


def make_ascii(fonts):
    sets = {}
    for key, px, kind in ASC_SIZES:
        font = ImageFont.truetype(fonts[kind], px)
        asc, desc = font.getmetrics()
        H = asc + desc + 2
        glyphs = {}
        top, bot = 10 ** 9, -1
        for c in range(ASC_FIRST, ASC_LAST + 1):
            ch = chr(c)
            adv = max(2, int(round(font.getlength(ch))))
            cell = Image.new("L", (adv + 4, H), 0)
            ImageDraw.Draw(cell).text((1, 1), ch, font=font, fill=255)
            glyphs[c] = (cell, adv)
            bb = cell.getbbox()
            if bb and ch not in " ":
                top, bot = min(top, bb[1]), max(bot, bb[3])
        # chiều cao chung: từ đỉnh cao nhất tới đáy thấp nhất của mọi ký tự (kể cả đuôi g, y, p, q)
        out = {}
        for c, (cell, adv) in glyphs.items():
            out[c] = cell.crop((1, top, 1 + adv, bot))
        hexw = max(out[ord(c)].width for c in "0123456789ABCDEF")
        sets[key] = dict(h=bot - top, glyphs=out, hexw=hexw)
    return sets


# ---------------------------------------------------------------- xe Vision ----------
def make_vision(png_path=None):
    """Trả ảnh RGB đã trộn sẵn với màu nền UI (firmware chỉ việc đẩy ra màn hình)."""
    if png_path:
        src = Image.open(png_path).convert("RGBA")
        h = int(round(VISION_W_OUT * src.height / src.width))
        src = src.resize((VISION_W_OUT, h), Image.LANCZOS)
    else:
        src = vision_art.render(VISION_W_OUT)
    canvas = Image.new("RGBA", src.size, BG + (255,))
    canvas.alpha_composite(src)
    return canvas.convert("RGB")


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


def prune_unused_labels():
    """Bỏ nhãn không còn được mã nào gọi tên (L_xxx) để tiết kiệm flash. Nhãn theo thông số (M1_/M2_/MT_/UNIT_) luôn giữ vì tra bằng bảng.
    Đặt UI_KEEP_ALL_LABELS=1 để tắt."""
    import re
    if os.environ.get("UI_KEEP_ALL_LABELS"):
        return
    root = os.path.join(HERE, "..", "..")
    used = set()
    for sub in ("firmware", os.path.join("tools", "ui_preview"), os.path.join("tools", "pc_tests")):
        for dp, _dn, fns in os.walk(os.path.join(root, sub)):
            for fn in fns:
                if not fn.endswith((".h", ".cpp", ".ino", ".c", ".inc")) or (fn == "assets.h" and dp.endswith(os.path.join("src", "ui"))):
                    continue
                try:
                    with open(os.path.join(dp, fn), encoding="utf8", errors="ignore") as f:
                        used.update(re.findall(r"\bL_([A-Z0-9_]+)", f.read()))
                except OSError:
                    pass
    keep = [e for e in ALL_LABELS if e[0] in used or e[0].startswith(("M1_", "M2_", "MT_", "UNIT_"))]
    print("nhãn bỏ vì không dùng: %d" % (len(ALL_LABELS) - len(keep)))
    ALL_LABELS[:] = keep


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--font-dir", help="thư mục chứa Barlow-*.ttf (mặc định: fonts/)")
    ap.add_argument("--out", default=DEFAULT_OUT)
    ap.add_argument("--vision-png")
    ap.add_argument("--dump-raw", help="ghi toàn bộ nhãn chưa nén (w,h,dữ liệu) ra tệp này để inflate_test.cpp đối chiếu")
    ap.add_argument("--preview-dir", help="lưu ảnh PNG xem thử nhãn/icon/xe vào thư mục này")
    args = ap.parse_args()

    fonts = find_fonts(args.font_dir)
    ALL_LABELS.extend(portrait_wraps(fonts))
    prune_unused_labels()
    reused = reuse_existing(args.out) if (not cairosvg and os.path.exists(args.out)) else None
    if not cairosvg and not reused:
        sys.exit("cần cairosvg (pip install cairosvg) hoặc assets.h hiện có để lấy lại icon và hình xe")

    out = []
    out.append("// SINH TỰ ĐỘNG bởi tools/ui_preview/gen_ui_assets.py – ĐỪNG sửa tay.\n"
               "// Mặt nạ alpha 8 bit (nhãn, icon, phông số) và hình xe Vision RGB565.\n"
               "#pragma once\n#include <stdint.h>\n#ifndef PROGMEM\n#define PROGMEM\n#endif\n\n"
               "namespace assets {\n\n"
               "// Nhãn chữ được nén DEFLATE (z > 0: `a` là z byte nén, giải bằng ui::inf::inflateRaw); icon và phông số để thô (z = 0).\n"
               "struct Mask { uint16_t w, h; const uint8_t* a; uint16_t z; };\n\n")

    previews = {}

    # nhãn
    total_raw = total_z = max_px = 0
    dump = []
    names = []
    tbl = []
    for ident, lines, px, kind in ALL_LABELS:
        key, _, trk = kind.partition("+")
        font = ImageFont.truetype(fonts[key], bump(ident, px))
        img = render_lines(lines, font, line_gap=3 if len(lines) > 1 else 0, track=float(trk or 0))
        if LABEL_LEVELS < 256:   # lượng tử hóa alpha: ít mức xám hơn thì nén nhỏ hơn mà chữ vẫn mịn (firmware không phải đổi)
            q = LABEL_LEVELS - 1
            img = img.point(lambda v: (int(v * q / 255.0 + 0.5) * 255 + q // 2) // q)
        raw = img.tobytes()
        co = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
        z = co.compress(raw) + co.flush()
        if len(z) >= len(raw):   # nén không lợi thì để thô
            z = None
        total_raw += len(raw)
        total_z += len(z) if z else len(raw)
        max_px = max(max_px, len(raw))
        dump.append((img.width, img.height, raw))
        out.append(c_array("lbl_%s" % ident.lower(), list(z if z else raw)))
        names.append(ident)
        tbl.append("  {%d,%d,lbl_%s,%d}" % (img.width, img.height, ident.lower(), len(z) if z else 0))
        previews["lbl_" + ident] = img
    out.append("enum LabelId : uint16_t {\n  " + ",\n  ".join("L_" + n for n in names) + ",\n  L_COUNT\n};\n")
    out.append("static const Mask LABELS[] = {\n" + ",\n".join(tbl) + "\n};\n")
    out.append("static const uint16_t LABEL_MAX_BYTES = %d;   // nhãn lớn nhất sau khi giải nén\n\n" % max_px)
    print("nhãn: %d KB thô -> %d KB nén (%d nhãn)" % (total_raw // 1024, total_z // 1024, len(dump)))
    if args.dump_raw:
        with open(args.dump_raw, "wb") as f:
            import struct
            for w, h, raw in dump:
                f.write(struct.pack("<HHI", w, h, len(raw)) + raw)
    # bảng tra theo thông số (thứ tự = enum Metric trong ui.h)
    out.append("static const uint8_t METRIC_COUNT_ASSETS = %d;\n" % len(METRICS))
    for key, prefix in (("CARD2", "M2_"), ("CARD1", "M1_"), ("TITLE", "MT_")):
        out.append("static const uint16_t METRIC_%s[] = {%s};\n" % (
            key, ",".join("L_" + prefix + m[0] for m in METRICS)))
    out.append("static const uint16_t METRIC_UNIT[] = {%s};\n" % ",".join("L_UNIT_" + m[4] for m in METRICS))

    # icon
    if reused:
        icons = dict(reused[0])
        icons.update(ui_extra.make_extra_icons(ICON))
    else:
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

    # phông ASCII
    asc = make_ascii(fonts)
    out.append("struct AscFont { uint8_t h; uint8_t hexw; const Mask* g; };  // ký tự 0x20..0x7E, rộng = g[c-0x20].w\n")
    for key, _px, _k in ASC_SIZES:
        a = asc[key]
        masks = []
        for c in range(ASC_FIRST, ASC_LAST + 1):
            im = a["glyphs"][c]
            out.append(c_array("asc_%s_%d" % (key.lower(), c), list(im.tobytes())))
            masks.append("  {%d,%d,asc_%s_%d}" % (im.width, im.height, key.lower(), c))
            previews["asc_%s_%d" % (key, c)] = im
        out.append("static const Mask asc_%s_masks[] = {\n%s\n};\n" % (key.lower(), ",\n".join(masks)))
        out.append("static const AscFont ASC_%s = {%d,%d,asc_%s_masks};\n\n" % (key, a["h"], a["hexw"], key.lower()))

    # xe Vision
    if reused:
        vimg, px565 = reused[1], reused[2]
    else:
        vimg = make_vision(args.vision_png)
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
        allv = ALL_LABELS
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
