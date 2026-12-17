"""Nhãn và icon bổ sung cho màn hình mở đầu, chọn xe, trang "Thiết bị và kết nối" và bàn phím (dùng bởi gen_ui_assets.py).

Chữ chỉ có ASCII (Bluetooth, WiFi, USB-C, Serial, MIDI, tên xe, SSID, IP...) KHÔNG cần nhãn: ui.h vẽ bằng phông ASCII dựng sẵn.
Ở đây chỉ có chữ tiếng Việt. Icon vẽ bằng Pillow (nét 1,75/24 giống bộ icon cũ) để không phụ thuộc cairosvg.
"""
from PIL import Image, ImageDraw

# (id, các dòng, cỡ chữ px, kiểu)  – cùng quy ước với LABELS trong gen_ui_assets.py
EXTRA_LABELS = [
    # ---- màn hình mở đầu ----
    ("HM_STEPS",   ["Chuẩn bị"], 12, "s"),
    ("HM_S1",      ["Tắt máy, bật khóa điện sang ON"], 13, "m"),
    ("HM_S2",      ["Cắm giắc chẩn đoán vào xe"], 13, "m"),
    ("HM_S3",      ["Nhấn BẮT ĐẦU, máy tự dò ECU"], 13, "m"),
    ("HM_START",   ["BẮT ĐẦU DÒ ECU"], 16, "s+1"),
    ("HM_SAFE",    ["Chỉ đọc dữ liệu, không ghi hay xóa ECU"], 11, "m"),
    ("HM_DEMO",    ["Xem thử bằng dữ liệu mô phỏng"], 13, "m"),
    ("HM_CAR",     ["Xe"], 12, "m"),
    ("HM_AUTO",    ["Tự nhận diện"], 14, "s"),
    ("HM_SRC",     ["Nguồn dữ liệu"], 12, "m"),
    ("HM_QR",      ["Ghép nối bằng mã QR"], 13, "s"),
    # ---- chọn xe ----
    ("VP_TITLE",   ["Chọn xe"], 17, "s"),
    ("VP_AUTO_T",  ["Tự nhận diện (khuyên dùng)"], 14, "s"),
    ("VP_AUTO_N",  ["Máy tự thử mọi tổ hợp và đọc mã ECU, bạn không cần biết đời xe"], 11, "m"),
    ("VP_MANUAL",  ["Hoặc chọn thủ công để dò nhanh hơn"], 12, "m"),
    ("VP_MODEL",   ["Dòng xe"], 12, "m"),
    ("VP_YEAR",    ["Đời xe"], 12, "m"),
    ("VP_OTHER",   ["Khác"], 13, "s"),
    ("VP_ANY",     ["Chưa rõ"], 13, "s"),
    ("VP_NOTE",    ["Chọn đời chỉ đổi thứ tự thử cho nhanh; chưa trúng thì máy vẫn thử mọi cách."], 11, "m"),
    ("BT_DONE",    ["Xong"], 13, "s"),
    # ---- trang Kết nối ECU: nút và gợi ý khi lỗi ----
    ("BT_DISC",    ["Ngắt kết nối"], 13, "s"),
    ("BT_SHOWDATA", ["Xem số liệu"], 13, "s"),
    ("BT_HOME",    ["Trang đầu"], 13, "s"),
    ("FH_1",       ["Giắc cắm chặt vào cổng chẩn đoán của xe"], 12, "m"),
    ("FH_2",       ["Khóa điện đang ở vị trí ON"], 12, "m"),
    ("FH_3",       ["Thử chọn đúng đời xe rồi bấm Kết nối lại"], 12, "m"),
    # ---- cài đặt: tab dẫn sang trang Thiết bị ----
    ("TAB_NET",    ["Kết nối"], 13, "s"),
    # ---- trang Thiết bị và kết nối ----
    ("NT_TITLE",   ["Thiết bị và kết nối"], 17, "s"),
    ("NT_T_LINKS", ["Đường truyền"], 13, "s"),
    ("NT_T_WIFI",  ["WiFi nhà"], 13, "s"),
    ("NT_T_PAIR",  ["Ghép nối"], 13, "s"),
    ("NT_T_INFO",  ["Thông tin"], 13, "s"),
    ("NT_OFF",     ["Tắt"], 13, "s"),
    ("NT_ON",      ["Bật"], 13, "s"),
    ("NT_AP",      ["Tự phát"], 13, "s"),
    ("NT_STA",     ["WiFi nhà"], 13, "s"),
    ("NT_NET",     ["Mạng"], 13, "s"),
    ("NT_USB",     ["Cổng USB-C"], 14, "m"),
    ("NT_DEV",     ["Kênh nạp code không dây"], 14, "m"),
    ("NT_H_BLE",   ["Android, máy tính, iPhone qua Bluefy"], 11, "m"),
    ("NT_H_WOFF",  ["Tắt – đỡ tốn điện nhất"], 11, "m"),
    ("NT_H_WAP",   ["Thiết bị tự phát WiFi riêng"], 11, "m"),
    ("NT_H_WSTA",  ["Vào WiFi nhà hoặc điểm phát của điện thoại"], 11, "m"),
    ("NT_H_USBS",  ["Cổng nối tiếp, nạp code bình thường"], 11, "m"),
    ("NT_H_USBN",  ["Máy cắm dây thấy card mạng, mở 192.168.7.1"], 11, "m"),
    ("NT_H_USBM",  ["Giả làm thiết bị MIDI"], 11, "m"),
    ("NT_H_DEV",   ["Dành cho lập trình viên, mặc định tắt"], 11, "m"),
    ("NT_APPLY",   ["Áp dụng và khởi động lại"], 13, "s"),
    ("NT_REVERT",  ["Hủy thay đổi"], 13, "s"),
    ("NT_REBOOT",  ["Đang khởi động lại…"], 17, "s"),
    ("NT_NOTE",    ["Cấu hình lưu trong chip, không gửi đi đâu."], 11, "m"),
    ("NT_SSID",    ["Tên WiFi (2,4 GHz)"], 13, "m"),
    ("NT_PASS",    ["Mật khẩu"], 13, "m"),
    ("NT_TAP",     ["Chạm để nhập"], 12, "m"),
    ("NT_NEEDSTA", ["Chọn “WiFi nhà” ở tab Đường truyền để nhập tên và mật khẩu."], 12, "m"),
    ("NT_W_OFF",   ["WiFi đang tắt"], 13, "s"),
    ("NT_W_AP",    ["Đang phát WiFi riêng"], 13, "s"),
    ("NT_W_CONN",  ["Đang nối vào WiFi…"], 13, "s"),
    ("NT_W_OK",    ["Đã vào mạng"], 13, "s"),
    ("NT_W_FAIL",  ["Không vào được WiFi"], 13, "s"),
    ("NT_IPHONE",  ["iPhone làm điểm phát: bật “Tối đa hóa khả năng tương thích”."], 11, "m"),
    ("NT_PASSMIN", ["Mật khẩu WiFi phải từ 8 ký tự"], 12, "m"),
    ("NT_P_TITLE", ["Quét bằng camera điện thoại"], 13, "s"),
    ("NT_P_WIFI",  ["1. Vào WiFi của thiết bị"], 12, "m"),
    ("NT_P_LOCAL", ["2. Mở trang trên thiết bị"], 12, "m"),
    ("NT_P_SAME",  ["Cùng mạng WiFi"], 12, "m"),
    ("NT_P_BLE",   ["Bluetooth / cáp USB"], 12, "m"),
    ("NT_P_CODE",  ["Mã ghép nối"], 12, "m"),
    ("NT_P_NEWKEY", ["Đổi mã ghép nối"], 13, "s"),
    ("NT_P_WARN",  ["Ai có mã này điều khiển được việc đọc – đừng đăng ảnh mã."], 11, "m"),
    ("NT_P_CONF",  ["Đổi mã sẽ vô hiệu mọi máy đã ghép. Bấm lần nữa để xác nhận."], 12, "m"),
    ("NT_I_NAME",  ["Tên thiết bị"], 12, "m"),
    ("NT_I_ADDR",  ["Địa chỉ"], 12, "m"),
    ("NT_I_RAM",   ["RAM trong còn trống"], 12, "m"),
    ("NT_I_RAMMIN", ["Mức thấp nhất từng gặp"], 12, "m"),
    ("NT_I_PSRAM", ["PSRAM còn trống"], 12, "m"),
    ("NT_I_CLIENTS", ["Máy đang xem"], 12, "m"),
    ("NT_I_UP",    ["Đã chạy"], 12, "m"),
    ("NT_I_FW",    ["Phiên bản"], 12, "m"),
    # ---- bàn phím ----
    ("KB_T_SSID",  ["Nhập tên WiFi"], 17, "s"),
    ("KB_T_PASS",  ["Nhập mật khẩu"], 17, "s"),
    ("KB_SHOW",    ["Hiện"], 12, "m"),
    ("KB_HIDE",    ["Ẩn"], 12, "m"),
    ("KB_SPACE",   ["dấu cách"], 11, "m"),
    # ---- trang Lưu trữ (thẻ SD / flash) ----
    ("ST_TAB",     ["Lưu trữ"], 13, "s"),
    ("ST_WAIT",    ["Đang đọc bộ nhớ…"], 13, "m"),
    ("ST_NONE_HW", ["Bản này chưa có phần lưu trữ."], 13, "m"),
    ("ST_SD",      ["Thẻ SD"], 14, "s"),
    ("ST_FLASH",   ["Bộ nhớ trong chip (chưa có thẻ SD)"], 14, "s"),
    ("ST_FAIL",    ["Lưu phiên lỗi, kiểm tra thẻ"], 11, "m"),
    ("ST_REC",     ["Đang ghi phiên"], 11, "m"),
    ("ST_FMT",     ["Xóa sạch"], 12, "s"),
    ("ST_FREE",    ["còn trống"], 12, "m"),
    ("ST_VEH",     ["xe"], 12, "m"),
    ("ST_SES",     ["phiên"], 12, "m"),
    ("ST_SIM",     ["Lưu cả phiên mô phỏng"], 13, "m"),
    ("ST_VEHS",    ["Xe của tôi"], 12, "m"),
    ("ST_NOVEH",   ["Chưa có xe nào. Nối ECU thật một lần là máy tự lưu."], 12, "m"),
    ("ST_UNM",     ["Chưa ra xe (dò thất bại)"], 13, "s"),
    ("ST_BACK",    ["Danh sách"], 12, "s"),
    ("ST_DELVEH",  ["Xóa xe"], 12, "s"),
    ("ST_NOSES",   ["Chưa có phiên nào."], 12, "m"),
    ("ST_R_END",   ["Đã kết thúc"], 12, "s"),
    ("ST_R_FAIL",  ["Dò thất bại"], 12, "s"),
    ("ST_R_LOST",  ["Mất tín hiệu"], 12, "s"),
    ("ST_R_CANC",  ["Đã hủy"], 12, "s"),
    ("ST_SIMTAG",  ["mô phỏng"], 11, "m"),
    ("ST_REDTAG",  ["rút gọn"], 11, "m"),
    ("ST_PIN",     ["Ghim"], 12, "s"),
    ("ST_UNPIN",   ["Bỏ ghim"], 12, "s"),
    ("ST_DEL",     ["Xóa"], 12, "s"),
    ("ST_NEXT",    ["Tiếp tục"], 13, "s"),
    ("ST_SURE",    ["Chắc chắn xóa? Không khôi phục được."], 13, "s"),
    ("ST_SURE3",   ["Xóa MỌI xe và phiên đã lưu trên máy?"], 13, "s"),
    ("ST_SURE2",   ["Lần cuối: xóa sạch toàn bộ, không khôi phục."], 13, "s"),
]

EXTRA_ICONS = ["bluetooth", "wifi", "usb", "qr", "plug", "moto", "chip", "info", "backspace", "shift", "eye", "check", "chev", "play"]

_S = 80            # ảnh vẽ 80x80 rồi thu về 20x20 (siêu lấy mẫu x4)
_K = _S / 24.0     # lưới 24x24 như bộ icon cũ
_W = max(2, int(round(1.75 * _K)))


def _p(x, y):
    return (x * _K, y * _K)


def _dot(d, x, y, r=None):
    r = (_W / 2.0) if r is None else r * _K
    cx, cy = _p(x, y)
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=255)


def _line(d, pts, closed=False):
    pp = [_p(*q) for q in pts] + ([_p(*pts[0])] if closed else [])
    d.line(pp, fill=255, width=_W, joint="curve")
    for q in pts:
        _dot(d, *q)


def _circle(d, cx, cy, r):
    a = _p(cx - r, cy - r)
    b = _p(cx + r, cy + r)
    d.ellipse([a, b], outline=255, width=_W)


def _rrect(d, x0, y0, x1, y1, r=1.2):
    d.rounded_rectangle([_p(x0, y0), _p(x1, y1)], radius=r * _K, outline=255, width=_W)


def _arc(d, cx, cy, r, a0, a1):
    d.arc([_p(cx - r, cy - r), _p(cx + r, cy + r)], a0, a1, fill=255, width=_W)
    for a in (a0, a1):
        import math
        _dot(d, cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a)))


def _draw(name, d):
    if name == "bluetooth":
        _line(d, [(7, 7.5), (16.5, 16.5), (12, 21), (12, 3), (16.5, 7.5), (7, 16.5)])
    elif name == "wifi":
        for r in (4.8, 8.8, 12.8):
            _arc(d, 12, 19, r, 228, 312)
        _dot(d, 12, 19, 1.5)
    elif name == "usb":
        _line(d, [(12, 20), (12, 4.5)])
        _line(d, [(9, 7.6), (12, 4), (15, 7.6)])
        _line(d, [(12, 15), (7, 11.8), (7, 9.6)])
        _circle(d, 7, 8.2, 1.4)
        _line(d, [(12, 12.8), (17, 10.2), (17, 9.2)])
        _rrect(d, 15.4, 6.2, 18.6, 9.2, 0.3)
        _dot(d, 12, 20.2, 1.7)
    elif name == "qr":
        _rrect(d, 3.5, 3.5, 9.5, 9.5, 0.8)
        _rrect(d, 14.5, 3.5, 20.5, 9.5, 0.8)
        _rrect(d, 3.5, 14.5, 9.5, 20.5, 0.8)
        for q in ((6.5, 6.5), (17.5, 6.5), (6.5, 17.5)):
            _dot(d, *q, 1.0)
        _line(d, [(14.8, 14.8), (16.6, 14.8)])
        _line(d, [(19.4, 14.8), (20.4, 14.8)])
        _line(d, [(14.8, 18), (14.8, 20.4)])
        _line(d, [(17.8, 17.4), (20.4, 17.4)])
        _line(d, [(17.8, 20.4), (20.4, 20.4)])
    elif name == "plug":
        _rrect(d, 6.5, 4.5, 17.5, 13.5, 1.6)
        _line(d, [(10, 7.6), (10, 10.4)])
        _line(d, [(14, 7.6), (14, 10.4)])
        _line(d, [(12, 13.5), (12, 21)])
    elif name == "moto":
        _circle(d, 5.8, 16.6, 3.3)
        _circle(d, 18.2, 16.6, 3.3)
        _line(d, [(5.8, 16.6), (9.2, 10.2), (14.6, 10.2), (18.2, 16.6)])
        _line(d, [(14.6, 10.2), (15.8, 6.4), (18.6, 6.4)])
        _line(d, [(7.6, 8.6), (11.4, 8.6)])
    elif name == "chip":
        _rrect(d, 7, 7, 17, 17, 1.4)
        for t in (9.8, 12, 14.2):
            _line(d, [(t, 3.4), (t, 7)])
            _line(d, [(t, 17), (t, 20.6)])
            _line(d, [(3.4, t), (7, t)])
            _line(d, [(17, t), (20.6, t)])
    elif name == "info":
        _circle(d, 12, 12, 9)
        _line(d, [(12, 11), (12, 16.6)])
        _dot(d, 12, 7.9, 1.2)
    elif name == "backspace":
        _line(d, [(8.4, 6), (20, 6), (20, 18), (8.4, 18), (3.4, 12)], closed=True)
        _line(d, [(11.6, 9.6), (16.2, 14.4)])
        _line(d, [(16.2, 9.6), (11.6, 14.4)])
    elif name == "shift":
        _line(d, [(12, 4), (20, 12), (15, 12), (15, 19), (9, 19), (9, 12), (4, 12)], closed=True)
    elif name == "eye":
        d.ellipse([_p(2.8, 6.8), _p(21.2, 17.2)], outline=255, width=_W)
        _circle(d, 12, 12, 2.7)
    elif name == "check":
        _line(d, [(5, 12.6), (10, 17.6), (19.6, 7)])
    elif name == "chev":
        _line(d, [(9, 5), (16, 12), (9, 19)])
    elif name == "play":
        _line(d, [(8, 5), (19, 12), (8, 19)], closed=True)
    else:
        raise KeyError(name)


def make_extra_icons(size=20):
    out = {}
    for name in EXTRA_ICONS:
        im = Image.new("L", (_S, _S), 0)
        _draw(name, ImageDraw.Draw(im))
        out[name] = im.resize((size, size), Image.LANCZOS)
    return out
