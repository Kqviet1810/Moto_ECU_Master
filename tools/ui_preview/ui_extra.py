"""Nhãn và icon bổ sung cho màn hình mở đầu, chọn xe, trang "Thiết bị và kết nối" và bàn phím (dùng bởi gen_ui_assets.py).

Chữ chỉ có ASCII (Bluetooth, WiFi, USB-C, Serial, MIDI, tên xe, SSID, IP...) KHÔNG cần nhãn: ui.h vẽ bằng phông ASCII dựng sẵn.
Ở đây chỉ có chữ tiếng Việt. Icon vẽ bằng Pillow (nét 1,75/24 giống bộ icon cũ) để không phụ thuộc cairosvg.
"""
from PIL import Image, ImageDraw

# (id, các dòng, cỡ chữ px, kiểu)  – cùng quy ước với LABELS trong gen_ui_assets.py
EXTRA_LABELS = [
    ("DT_EST", ["~  giá trị ước lượng, chưa kiểm chứng trên xe"], 12, "m"),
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
    # ---- điều khoản sử dụng (bản rút gọn, NHÁP: chưa luật sư duyệt; xem docs/18) ----
    ("TM_BTN",     ["Điều khoản sử dụng"], 13, "s"),
    ("TM_TITLE",   ["Điều khoản sử dụng"], 17, "s"),
    ("TM_DRAFT",   ["Bản nháp 0.1 – chưa được luật sư duyệt"], 11, "m"),
    ("NT_APPLY_NOW", ["Áp dụng"], 13, "s"),
    ("SET_THEME", ["Giao diện"], 14, "m"),
    ("THEME_DARK", ["Tối"], 13, "s"),
    ("THEME_LIGHT", ["Sáng"], 13, "s"),   # đổi WiFi / DevLink áp dụng ngay, không khởi động lại
    ("TM_ACCEPT", ["Tôi đã đọc và đồng ý"], 13, "s"),
    ("TM_SCROLL", ["Xem hết 3 trang để đồng ý"], 11, "m"),
    ("TM_RESET",  ["Đặt về cài đặt gốc"], 13, "s"),
    ("RS_TITLE",  ["Đặt về cài đặt gốc?"], 15, "s"),
    ("RS_B1",     ["Xóa cấu hình, WiFi, mã ghép nối và các lựa chọn đã đồng ý."], 12, "m"),
    ("RS_B2",     ["Không xóa dữ liệu phiên đo trên thẻ SD."], 12, "m"),
    ("RS_B3",     ["Điều khoản sẽ hiện lại khi thiết bị khởi động lại."], 12, "m"),
    ("RS_YES",    ["Đặt lại"], 13, "s"),
    # ---- nhắc kết nối WiFi (thanh nhắc nhẹ ở màn hình mở đầu) và màn hình cam kết dữ liệu ----
    ("NG_TEXT",   ["Đây là dự án thử nghiệm. Nếu tiện, hãy kết nối Wi-Fi để góp", "một chút dữ liệu về ECU mới, giúp chúng tôi hoàn thiện sản phẩm."], 12, "m"),
    ("NG_CONNECT", ["Kết nối"], 13, "s"),
    ("NG_LATER",  ["Để sau"], 13, "s"),
    ("CS_TITLE",  ["Đóng góp dữ liệu"], 17, "s"),
    ("CS_ONE",    ["Chỉ thu thập dữ liệu về ECU của xe", "khi bạn quét ECU thành công."], 17, "s"),
    ("CS_MORE",   ["Xem chi tiết dữ liệu được gửi"], 13, "m"),
    ("CS_D_TITLE", ["Dữ liệu được thu thập"], 15, "s"),
    # nhãn nhiều dòng giải nén ra rất lớn và quyết định cỡ bộ đệm giải nén tĩnh trong RAM (LABEL_MAX_BYTES): tách thành từng dòng
    ("CS_D1", ["•  Mã ECM / mã phụ tùng ECU."], 12, "m"),
    ("CS_D2", ["•  Phiên bản firmware và phiên bản dữ liệu."], 12, "m"),
    ("CS_D3", ["•  Thống kê mã lỗi đọc được trong lần quét đó."], 12, "m"),
    ("CS_D4", ["•  Nhật ký K-line ẩn danh của lần quét đó."], 12, "m"),
    ("CS_D5", ["•  Một mã thiết bị ngẫu nhiên, để tránh gửi trùng và để xóa", "    dữ liệu khi bạn yêu cầu."], 12, "m"),
    ("CS_D_OK",   ["Đã hiểu"], 13, "s"),
    # ---- màn chào khi mở máy và hộp nhắc điều khoản (nổi sau khi vào màn hình mở đầu) ----
    ("CH_NAME",   ["ECU MONITOR"], 22, "s+2"),
    ("CH_HELLO",  ["Xin chào!"], 24, "s"),
    ("FR_TITLE",  ["Trước khi bắt đầu"], 16, "s"),
    ("FR_TEXT",   ["Mời bạn đọc qua điều khoản sử dụng của thiết bị.", "Việc này chỉ cần làm một lần."], 12, "m"),
    ("FR_READ",   ["Đọc điều khoản"], 14, "s"),
    ("CS_TICK",   ["Tôi đồng ý đóng góp dữ liệu ẩn danh"], 13, "m"),
    ("CS_GO1",    ["Kết nối & đóng góp"], 13, "s"),
    ("CS_GO2",    ["Chỉ kết nối để cập nhật"], 13, "s"),
    ("CS_NOTE",   ["Bản nháp – chưa duyệt pháp lý, chưa có máy chủ nhận dữ liệu"], 11, "m"),
    ("TM_T1", ["Bản chất sản phẩm"], 14, "s"),
    ("TM_B1", ["Thiết bị chỉ đọc dữ liệu từ ECU, không ghi, không xóa", "và không thay đổi cài đặt nào của ECU."], 12, "m"),
    ("TM_T2", ["Không thay thế thợ hoặc đại lý chính hãng"], 14, "s"),
    ("TM_B2", ["Hãy mang xe đến thợ hoặc đại lý khi xe có dấu hiệu lỗi.", "Số liệu ở đây không dùng để tự quyết định sửa chữa."], 12, "m"),
    ("TM_T3", ["Không bảo đảm tương thích và độ chính xác"], 14, "s"),
    ("TM_B3", ["Chưa bảo đảm dùng được cho mọi đời xe; số đọc chỉ để", "tham khảo và có thể sai lệch so với thực tế."], 12, "m"),
    ("TM_T4", ["Không dùng khi đang lái xe"], 14, "s"),
    ("TM_B4", ["Không thao tác và không nhìn màn hình khi xe đang chạy.", "Hãy dừng xe ở nơi an toàn rồi mới sử dụng."], 12, "m"),
    ("TM_T5", ["Rủi ro điện và pin Li-Po"], 14, "s"),
    ("TM_B5", ["Chỉ cấp nguồn đúng thông số. Pin Li-Po có thể cháy nổ", "nếu bị chập, va đập mạnh hoặc sạc sai cách."], 12, "m"),
    ("TM_T6", ["Có thể ảnh hưởng bảo hành của hãng xe"], 14, "s"),
    ("TM_B6", ["Việc cắm thiết bị vào giắc chẩn đoán có thể ảnh hưởng", "đến chính sách bảo hành của hãng xe."], 12, "m"),
    ("TM_T7", ["Giới hạn trách nhiệm"], 14, "s"),
    ("TM_B7", ["Trong phạm vi pháp luật cho phép, nhà phát triển không", "chịu trách nhiệm về thiệt hại phát sinh khi sử dụng."], 12, "m"),
    ("TM_T8", ["Dữ liệu cá nhân"], 14, "s"),
    ("TM_B8", ["Được quy định ở văn bản riêng. Bản thử nghiệm này", "chưa gửi dữ liệu nào lên máy chủ."], 12, "m"),
    ("TM_T9", ["Luật áp dụng và giải quyết tranh chấp"], 14, "s"),
    ("TM_B9", ["Áp dụng pháp luật Việt Nam. Tranh chấp giải quyết bằng", "thương lượng, nếu không được thì tại tòa án có thẩm quyền."], 12, "m"),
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
    # ---- tab Màn hình: xoay màn hình ----
    # ---- Cài đặt dạng lưới: tên nhóm (to) và mô tả một dòng (nhỏ) ----
    ("CAT_SCREEN",  ["Màn hình"], 16, "s"),
    ("CAT_GENERAL", ["Chung"], 16, "s"),
    ("CAT_SLOTS",   ["Ô hiển thị"], 16, "s"),
    ("CAT_ALARM",   ["Cảnh báo"], 16, "s"),
    ("CAT_GAUGE",   ["Vòng tua"], 16, "s"),
    ("CAT_SENSOR",  ["Cảm biến"], 16, "s"),
    ("CAT_NET",     ["Kết nối"], 16, "s"),
    ("CAT_INFO",    ["Thông tin"], 16, "s"),
    ("CAT_SCREEN_S",  ["Độ sáng, hướng, xoay"], 12, "m"),
    ("CAT_GENERAL_S", ["Đơn vị, giờ, chế độ DEMO"], 12, "m"),
    ("CAT_SLOTS_S",   ["Thông số trên màn chính"], 12, "m"),
    ("CAT_ALARM_S",   ["Ngưỡng báo động"], 12, "m"),
    ("CAT_GAUGE_S",   ["Vòng tua tối đa, vạch đỏ"], 12, "m"),
    ("CAT_SENSOR_S",  ["Hiệu chuẩn bướm ga (TPS)"], 12, "m"),
    ("CAT_NET_S",     ["Bluetooth, WiFi, USB"], 12, "m"),
    ("CAT_INFO_S",    ["Tên xe, địa chỉ, phiên bản"], 12, "m"),
    # ---- hiển thị giờ (giờ lấy từ mạng, cần WiFi nhà) ----
    ("SET_SHOWCLK", ["Hiển thị giờ"], 14, "m"),
    ("CK_HINT",    ["Giờ lấy từ mạng, cần nối WiFi nhà"], 12, "m"),
    ("CK_OK",      ["Đã cập nhật giờ từ mạng"], 12, "m"),
    ("CK_WAIT",    ["Đang lấy giờ từ mạng..."], 12, "m"),
    ("CK_NEED",    ["Cần bật WiFi nhà để lấy giờ"], 12, "m"),
    ("CK_GO",      ["Bật WiFi"], 13, "s"),
    # ---- bản màn hình dọc (320 px ngang): nhãn nhiều dòng ngắn hơn ----
    ("SET_ROTNOTE_P", ["Lật 180° khi lắp màn hình ngược.", "Cảm ứng tự theo chiều mới."], 11, "m"),
    ("SET_ORIENT", ["Hướng màn hình"], 14, "m"),
    ("ORI_LAND",   ["Ngang"], 13, "s"),
    ("ORI_PORT",   ["Dọc"], 13, "s"),
    ("SET_ORINOTE", ["Trang kỹ thuật (kết nối, bàn phím, điều khoản)", "tự chuyển sang chiều ngang rồi quay lại."], 11, "m"),
    ("SN_TPS_NOTE_P", ["Công thức % TPS khác nhau giữa các ECU,", "nên cần lấy điểm 0% và 100% tại xe"], 11, "m"),
    ("GA_NOTE_P",  ["Đặt theo thông số của xe bạn", "(chưa có số liệu xác nhận)"], 11, "m"),
    ("SET_ROT",    ["Xoay màn hình"], 14, "m"),
    ("ROT_0",      ["Thường"], 13, "s"),
    ("ROT_180",    ["Lật 180°"], 13, "s"),
    ("SET_ROTNOTE", ["Lật 180° khi lắp màn hình ngược. Cảm ứng tự theo chiều mới."], 11, "m"),
    # ---- Cập nhật phần mềm ----
    ("CAT_UPD",    ["Cập nhật"], 16, "s"),
    ("UPD_TITLE",  ["Cập nhật phần mềm"], 14, "s"),
    ("UPD_CUR",    ["Bản đang dùng"], 12, "m"),
    ("UPD_NEW",    ["Bản mới"], 12, "m"),
    ("UPD_B_WIFI", ["Kiểm tra bản mới qua WiFi"], 14, "s"),
    ("UPD_B_SD",   ["Cập nhật từ thẻ SD"], 14, "s"),
    ("UPD_H_SD",   ["Chép tệp .ocfw vào thẻ SD rồi cắm vào máy"], 11, "m"),
    ("UPD_H_WIFI", ["Cần nối WiFi nhà có Internet"], 11, "m"),
    ("UPD_CHECKING", ["Đang kiểm tra..."], 14, "s"),
    ("UPD_UPTODATE", ["Bạn đang dùng bản mới nhất"], 14, "s"),
    ("UPD_AVAIL",  ["Có bản mới"], 14, "s"),
    ("UPD_GO",     ["Cập nhật ngay"], 14, "s"),
    ("UPD_CANCEL", ["Hủy"], 13, "s"),
    ("UPD_CLOSE",  ["Đóng"], 13, "s"),
    ("UPD_INSTALLING", ["Đang cập nhật"], 15, "s"),
    ("UPD_KEEP",   ["Đừng tắt nguồn hoặc rút thẻ"], 12, "m"),
    ("UPD_DONE",   ["Xong, đang khởi động lại"], 14, "s"),
    ("UPD_E_NOWIFI", ["Chưa nối WiFi nhà"], 13, "s"),
    ("UPD_E_NET",  ["Không tải được, kiểm tra mạng"], 13, "s"),
    ("UPD_E_NOSD", ["Không thấy thẻ SD"], 13, "s"),
    ("UPD_E_NOFILE", ["Thẻ không có tệp cập nhật"], 13, "s"),
    ("UPD_E_FORMAT", ["Không phải tệp cập nhật của máy"], 13, "s"),
    ("UPD_E_SIG",  ["Sai chữ ký, không dùng tệp này"], 13, "s"),
    ("UPD_E_OLD",  ["Không mới hơn bản đang dùng"], 13, "s"),
    ("UPD_E_SIZE", ["Tệp hỏng hoặc thẻ bị rút"], 13, "s"),
    ("UPD_E_FLASH", ["Lỗi ghi bộ nhớ máy"], 13, "s"),
    ("UPD_E_HASH", ["Tệp bị hỏng, thử tải lại"], 13, "s"),
    ("UPD_E_MEM",  ["Thiếu bộ nhớ, khởi động lại rồi thử"], 13, "s"),
    # tự kiểm tra và tải ngầm
    ("SET_TINT",   ["Màu giao diện"], 14, "m"),
    ("TINT_A",     ["Ngọc"], 13, "s"),
    ("TINT_B",     ["Xanh"], 13, "s"),
    ("UPD_AUTO",   ["Tự kiểm tra bản mới"], 14, "s"),
    ("UPD_AUTO_H", ["Tải ngầm khi có WiFi, hỏi bạn trước khi cài"], 11, "m"),
    ("UPD_READY",  ["Đã tải xong, sẵn sàng cập nhật"], 14, "s"),
    ("UPD_READY_H", ["Đã kiểm tra chữ ký. Cập nhật mất khoảng 10 giây."], 11, "m"),
    ("UPD_BG",     ["Đang tải ngầm bản mới"], 13, "s"),
    ("NTC_TEXT",   ["Đã tải xong bản cập nhật mới.", "Bạn muốn cập nhật ngay không?"], 13, "m"),
    ("NTC_GO",     ["Cập nhật"], 13, "s"),
    # trang Kết nối ECU (bản có ảnh nền): tiêu đề lớn theo trạng thái + nhãn ba cột
    ("LK_H_IDLE",  ["Chưa kết nối"], 17, "s"),
    ("LK_H_PROBE", ["Đang kết nối ECU…"], 17, "s"),
    ("LK_H_OK",    ["Đã kết nối thành công"], 17, "s"),
    ("LK_H_LOST",  ["Mất kết nối, đang nối lại"], 17, "s"),
    ("LK_H_FAIL",  ["Không kết nối được ECU"], 17, "s"),
    ("LK_C_PROTO", ["Giao tiếp"], 11, "m"),
    ("LK_C_SPEED", ["Tốc độ"], 11, "m"),
    ("LK_C_TIME",  ["Thời gian"], 11, "m"),
    ("LK_BACKOV",  ["Tổng quan"], 13, "s"),
]

EXTRA_ICONS = ["bluetooth", "wifi", "usb", "qr", "plug", "moto", "chip", "info", "backspace", "shift", "eye", "check", "chev", "play", "update", "sdcard",
               "monitor", "grid", "car", "timer", "link", "sun", "rotate", "target"]
BIG_ICONS = {"monitor", "grid", "car", "timer", "link", "sun", "rotate", "target"}   # vẽ 24x24 (các icon còn lại 20x20)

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
    elif name == "update":
        _line(d, [(12, 3.6), (12, 15)])
        _line(d, [(7.4, 10.6), (12, 15.2), (16.6, 10.6)])
        _line(d, [(4.4, 16.4), (4.4, 20.2), (19.6, 20.2), (19.6, 16.4)])
    elif name == "sdcard":
        _line(d, [(6.4, 21), (6.4, 6.2), (10.2, 2.8), (17.6, 2.8), (17.6, 21)], closed=True)
        for t in (10.2, 13, 15.8):
            _line(d, [(t, 6.2), (t, 9.4)])
    elif name == "play":
        _line(d, [(8, 5), (19, 12), (8, 19)], closed=True)
    elif name == "monitor":
        _rrect(d, 2.8, 4, 21.2, 16.4, 1.8)
        _line(d, [(8.6, 20.2), (15.4, 20.2)])
        _line(d, [(12, 16.6), (12, 20.2)])
    elif name == "grid":
        for (x0, y0) in ((3.6, 3.6), (13.4, 3.6), (3.6, 13.4), (13.4, 13.4)):
            d.rounded_rectangle([_p(x0, y0), _p(x0 + 7, y0 + 7)], radius=1.6 * _K, fill=255)
    elif name == "car":
        _line(d, [(3, 15.4), (3, 12), (5.6, 6.8), (18.4, 6.8), (21, 12), (21, 15.4)], closed=True)
        _line(d, [(4.2, 11.8), (19.8, 11.8)])
        _dot(d, 7.2, 15.4, 2.1)
        _dot(d, 16.8, 15.4, 2.1)
        _line(d, [(3.2, 18.6), (20.8, 18.6)])
    elif name == "timer":
        _circle(d, 12, 13.4, 7.6)
        _line(d, [(12, 13.4), (12, 9.4)])
        _line(d, [(9.4, 3.4), (14.6, 3.4)])
        _line(d, [(12, 3.4), (12, 5.8)])
        _line(d, [(18.4, 6.6), (19.8, 5.2)])
    elif name == "sun":
        import math
        _circle(d, 12, 12, 4.4)
        for k in range(8):
            a = math.radians(k * 45)
            _line(d, [(12 + 7.4 * math.cos(a), 12 + 7.4 * math.sin(a)), (12 + 10 * math.cos(a), 12 + 10 * math.sin(a))])
    elif name == "rotate":
        _arc(d, 12, 12, 7.6, 190, 330)
        _line(d, [(18.8, 4.6), (18.6, 8.4), (14.8, 8.6)])
        _arc(d, 12, 12, 7.6, 10, 150)
        _line(d, [(5.2, 19.4), (5.4, 15.6), (9.2, 15.4)])
    elif name == "target":
        _circle(d, 12, 12, 7.6)
        _dot(d, 12, 12, 1.9)
        _line(d, [(12, 2.4), (12, 6.2)])
        _line(d, [(12, 17.8), (12, 21.6)])
        _line(d, [(2.4, 12), (6.2, 12)])
        _line(d, [(17.8, 12), (21.6, 12)])
    else:
        raise KeyError(name)


def _link_icon():
    """Hai mắt xích: vẽ hai hình viên thuốc nằm ngang rồi xoay 45°."""
    from PIL import ImageChops
    im = Image.new("L", (_S, _S), 0)
    for dx in (-3.6, 3.6):
        t = Image.new("L", (_S, _S), 0)
        td = ImageDraw.Draw(t)
        cx, cy = 12 + dx * 0.0, 12
        td.rounded_rectangle([_p(cx - 6.2, cy - 3.3), _p(cx + 6.2, cy + 3.3)], radius=3.3 * _K, outline=255, width=_W)
        t = t.rotate(45, resample=Image.BICUBIC, center=_p(12, 12))
        # dịch dọc theo trục mắt xích (hướng lên-phải)
        import math
        sx, sy = dx * math.cos(math.radians(45)) * _K, -dx * math.sin(math.radians(45)) * _K
        t = ImageChops.offset(t, int(round(sx)), int(round(sy)))
        im = ImageChops.lighter(im, t)
    return im


def make_extra_icons(size=20):
    out = {}
    for name in EXTRA_ICONS:
        if name == "link":
            im = _link_icon()
        else:
            im = Image.new("L", (_S, _S), 0)
            _draw(name, ImageDraw.Draw(im))
        s = 24 if name in BIG_ICONS else size
        out[name] = im.resize((s, s), Image.LANCZOS)
    return out
