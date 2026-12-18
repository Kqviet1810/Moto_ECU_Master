# 18. Bản thương mại: yêu cầu người dùng đã ghi nhận (2026-12-18)

**Đây là ghi chú yêu cầu, chưa phải thiết kế và chưa có mã.** Người dùng nói: "đây là phần hiển thị đã có cấu tạo, sẽ đi sâu hơn ở phần sau".
Mã hiện tại là **bản thử nghiệm**; bản thương mại khác ở hai điểm dưới đây. Đừng làm trước khi người dùng bảo.

## 0. Đã làm trên màn hình thiết bị (bản demo hiển thị, 2026-12-18; chưa thử trên board, chưa commit khi viết dòng này)
Chỉ phần **hiển thị và lưu cờ**; chưa có máy chủ và chưa có mã gửi dữ liệu. Mã: `ui.h` (Config: `termsVer`, `consent`, `consentVer`, `termsMin`, `consentMin`; `Config::VERSION` = 7),
`home_net_body.h` (`drawTerms`, `drawNudge`, `drawConsent`, `drawResetConfirm`), nhãn trong `tools/ui_preview/ui_extra.py`, kiểm tra trong `tools/ui_preview/sim_shot.cpp`.
- **Mở máy:** màn chào ("Xin chào!", chạm để bỏ qua, khoảng 1,8 giây) → màn hình mở đầu. Chưa đồng ý điều khoản thì **hộp nhắc nổi lên** sau chừng 0,7 giây (nền mờ đi, người dùng nói điều khoản đầy màn hình ngay lúc mở máy là quá nặng nề). Bấm "Đọc điều khoản" mới mở 9 điều (3 trang); nút "Tôi đã đọc và đồng ý" chỉ bấm được sau khi xem tới trang cuối; Quay lại về hộp nhắc. Lưu phiên bản điều khoản + đồng hồ máy (thiết bị chưa có ngày thật).
- **Thanh nhắc WiFi** trên màn hình mở đầu: hiện sau 3 giây nhàn rỗi, chỉ khi chưa vào WiFi, đã đồng ý điều khoản, không đang dò/nối ECU; đã hiện thì giữ nguyên tới khi bấm [Để sau] (bỏ qua tới lần khởi động sau) hoặc [Kết nối].
- **Màn hình cam kết:** chỉ MỘT câu: "Chỉ thu thập dữ liệu về ECU của xe khi bạn quét ECU thành công." Dưới đó là dòng "Xem chi tiết dữ liệu được gửi", bấm mới mở danh sách 5 loại (xem dưới). Ô tick mặc định không tick; [Kết nối & đóng góp] chỉ bấm được khi đã tick; [Chỉ kết nối để cập nhật] không đóng góp; lưu phiên bản cam kết + đồng hồ máy; xong thì sang tab WiFi.
- **5 loại dữ liệu (người dùng chốt 2026-12-18):** (1) mã ECM / mã phụ tùng ECU; (2) phiên bản firmware và phiên bản dữ liệu; (3) thống kê mã lỗi đọc được trong lần quét đó; (4) nhật ký K-line ẩn danh của lần quét đó; (5) một mã thiết bị ngẫu nhiên, để tránh gửi trùng và để xóa dữ liệu khi người dùng yêu cầu. Muốn thu thêm thì phải hỏi lại người dùng. **Khi làm phần gửi: allow-list ở firmware đúng 5 loại này, máy chủ từ chối trường lạ, test chứng minh cả hai lớp; "mã thiết bị ngẫu nhiên" phải có đường xóa dữ liệu theo mã khi người dùng yêu cầu thì lời cam kết mới thật.** Chưa có máy chủ nên chưa gửi gì.
- **Giao diện:** bo góc tròn hơn ở toàn bộ thẻ, nút, ô chọn (khoảng 70 chỗ, `ui.h`, `home_net_body.h`, `link_page_body.h`).
- **Đặt về cài đặt gốc** (tab Thông tin, có hộp xác nhận): xóa cấu hình giao diện (kể cả điều khoản và cam kết đã đồng ý) + WiFi, mã ghép nối, mã DevLink, chế độ USB (`moto::netFactoryReset()`), rồi khởi động lại; điều khoản hiện lại. **Không xóa thẻ SD và không xóa hiệu chuẩn cảm ứng.** Sau khi đặt lại, mã DevLink cũ trên máy tính không còn dùng được (phải `devlink.mjs config` lại).
- Phần xóa NVS trên board thật (`MotoECU.ino`, `net_service.cpp`) **mới biên dịch, chưa chạy trên board**.

## 0b. Đổi cấu hình mạng không khởi động lại (2026-12-18, người dùng hỏi "sao lại bắt khởi động lại"; **mới biên dịch + mô phỏng, chưa thử trên board**)
- **Đã làm:** WiFi (tắt / tự phát / WiFi nhà), bật-tắt DevLink, tên + mật khẩu WiFi nhà, đổi mã ghép nối (kèm mật khẩu WiFi phát + mã DevLink; ngắt máy đang nối bằng mã cũ). **Bluetooth** cũng đã live (cập nhật cùng ngày). Nút ở màn hình ghi "Áp dụng"; chỉ khi đổi cổng USB mới ghi "Áp dụng và khởi động lại".
- **Cách làm:** `netApply()` trả `NA_LIVE` / `NA_REBOOT` / `NA_INVALID`; việc thật chạy trong luồng link (`servicePending()` sau `wifiPoll()`): `wifiApply` (dừng hẳn rồi bật lại theo cấu hình mới, mDNS có `MDNS.end()`), `ensureWeb()` (mở/đóng máy chủ web theo việc có đường mạng), `devlinkApply()` (cổng TCP 3333 mở/đóng lúc chạy). Phiên ECU không bị đụng tới.
- **Lưu ý khi thử:** đổi AP → WiFi nhà làm điện thoại đang nối vào AP bị rớt (đúng bản chất, không phải lỗi); DevLink trên máy tính phải nối lại sau khi đổi IP.
- **Bluetooth (đã làm):** `bleStop()` ngừng quảng bá + ngắt máy đang nối, giữ ngăn xếp BLE; `bleStart()` lần đầu dựng ngăn xếp (nếu máy khởi động với BLE tắt thì lần bật đầu tiên dựng ngăn xếp ngay lúc chạy, trong luồng link: chưa thử trên board, cần xem heap còn bao nhiêu sau bước này); đổi mã ghép nối cũng ngắt máy BLE đang nối; WiFi tự chỉnh chế độ ngủ theo BLE bật/tắt (`wifiSetBleActive`).
- **Chưa làm (còn khởi động lại):** cổng USB (kế hoạch: khai báo sẵn cả 3 lớp CDC+NCM+MIDI lúc khởi động, "chế độ" chỉ là chọn định tuyến; **5/5 điểm cuối, chưa thử**; lần nạp đầu tiên sau đó phải bằng cáp), đặt về cài đặt gốc.

## 1. Nhắc kết nối WiFi để góp dữ liệu (kho dữ liệu chung)
- Mỗi lần khởi động, nếu thiết bị chưa vào WiFi thì hiện **thanh nhắc nhẹ**, có nút bỏ qua cho lượt khởi động này.
  Mục tiêu: không gây khó chịu, hài hòa với giao diện.
- Giọng nhắc kiểu dự án thử nghiệm, ví dụ: "Đây là dự án thử nghiệm. Nếu tiện, hãy kết nối Wi-Fi để góp một chút dữ liệu về ECU
  mới giúp chúng tôi hoàn thiện sản phẩm." Hai nút: **[Kết nối]**, **[Để sau]**.
- **Cam kết dữ liệu** (mục A8 trong tài liệu kế hoạch của người dùng): bấm [Kết nối] thì hiện màn hình cam kết:
  - một **ô tick, mặc định không tick**, "Tôi đồng ý đóng góp dữ liệu ẩn danh"; ô tick là bằng chứng đồng ý, máy lưu **phiên bản cam kết và thời điểm tick**;
  - ba lựa chọn: **[Kết nối & đóng góp]**, **[Chỉ kết nối để cập nhật]** (không gửi gì lên), **[Để sau]**;
  - chỉ thu **5 loại dữ liệu đã liệt kê** (danh sách này **chưa có trong ghi chú, phải hỏi lại người dùng**), không thu gì khác, mục đích duy nhất là cải thiện sản phẩm; muốn thu thêm thì phải hỏi lại người dùng.
- Cam kết phải là thật, không chỉ là chữ: **allow-list trong firmware** (trường ngoài danh sách không bao giờ được gửi), **máy chủ cũng từ chối trường lạ**, và **test tự động chứng minh cả hai lớp**.
- Lưu ý pháp lý của người dùng: chỉ ghi vào cam kết những gì làm được. "Không bán dữ liệu" chỉ giữ nếu đúng sự thật. **Luật sư cần duyệt.**
- Cấm khi đang kết nối ECU: thanh nhắc **không hiện cho tới khi đã ngắt kết nối ECU, rồi chờ nhàn rỗi ít nhất 3 giây** mới hiện; mục nghiệm thu A7 có thêm test cho việc này.

## 2. Điều khoản miễn trừ trách nhiệm (9 điều)
Bản chất sản phẩm (chỉ đọc) · không thay thế thợ hoặc đại lý chính hãng · không bảo đảm tương thích hay độ chính xác · không dùng khi đang lái xe ·
rủi ro điện và pin Li-Po · có thể ảnh hưởng bảo hành của hãng xe · giới hạn trách nhiệm · dữ liệu cá nhân (văn bản riêng) ·
luật áp dụng và giải quyết tranh chấp.
- **Cách chấp nhận:** lần bật đầu tiên hiện bản rút gọn 8 dòng; người dùng phải **cuộn hết** rồi bấm "Tôi đã đọc và đồng ý"; máy ghi **phiên bản điều khoản và thời điểm đồng ý**.
- Điều khoản chỉ hợp lệ khi sự thật khớp với nó. Nếu sau này thêm chức năng **ghi hoặc xóa ECU** thì rủi ro tăng rất nhiều và phải **viết lại hoàn toàn**.

## 3. Chỗ mã hiện tại đang mâu thuẫn hoặc phải cân nhắc khi làm
- Hiện **chưa có máy chủ và chưa có mã gửi dữ liệu ra mạng** (firmware chỉ có địa chỉ trang web để tạo QR). Vết DevLink và phiên đo thẻ SD ở lại trên máy.
- Trang "Thiết bị và kết nối" đang ghi "Cấu hình lưu trong chip, không gửi đi đâu". Câu đó **sẽ sai** khi có chức năng gửi; phải sửa cùng lúc.
- Nhật ký K-line (mục 4 trong 5 loại) có thể chứa mã định danh xe hoặc thông tin gián tiếp nếu không lọc kỹ; "ẩn danh" phải được định nghĩa bằng mã (những byte nào được giữ) và kiểm thử trước khi hứa với người dùng.
- Điều khoản "không dùng khi đang lái" mâu thuẫn với trang số liệu thiết kế như đồng hồ trên xe; cần người dùng quyết cách nói.
- Điều khoản "chỉ đọc" đúng vì `FEATURE_ECU_WRITE=0` và `SafetyPolicy`; nên có test tự động khẳng định (đã đề xuất, chưa làm).
- Flash còn khoảng 196 KB: màn cam kết, thanh nhắc và điều khoản tốn flash. Nên để bản đầy đủ ở trang web/QR, trên máy chỉ giữ bản rút gọn.
- Bản thử nghiệm và bản thương mại nên tách bằng **cờ build**, không tách bằng hai nhánh mã.
- Repo công khai: văn bản điều khoản và cam kết sau khi luật sư duyệt mới đưa vào; không đưa dữ liệu thu thập thật vào repo.

## 0c. Thương hiệu MOTRIX + diện mạo mới (2026-12-18; người dùng chốt; mới mô phỏng + biên dịch, chưa thử trên board, chưa commit)
- **Tên thương hiệu: MOTRIX** ("Motorcycle ECU Diagnostics", nhà phát hành "MOTRIX TECH", phiên bản hiển thị "FW V1.0.0"). Bản thiết kế gốc do người dùng đưa: `tools/ui_preview/brand/motrix_splash_ref.png` (logo chữ M + bóng xe mờ, chữ MOTRIX, khẩu hiệu, thanh tiến trình, chân trang). Mã tên thiết bị (`MotoECU-xxxx`, bộ lọc Bluetooth, tên WiFi phát) **chưa đổi** để không làm hỏng ghép nối; đổi tên đó là việc riêng.
- **Màn chào** = đúng bản thiết kế: nền đen cố định (cả hai giao diện), logo, tên, khẩu hiệu, "Khởi tạo hệ thống...", biểu tượng xe + FW + MOTRIX TECH in sẵn trong `brand::SPLASH` (vẽ một lần); **chỉ thanh tiến trình chạy** (~2,3 giây, mỗi khung đẩy ra panel vùng ~7000 điểm ảnh nên mượt dù SPI 40 MHz). Chạm để bỏ qua. Chữ phiên bản "FW V1.0.0" đã in sẵn: `kFwVersion` trong `MotoECU.ino` đổi thành `fw-1.0.0` cho khớp; đổi phiên bản phải chạy lại `gen_brand_assets.py` (sửa `FW_TEXT`).
- **Tài nguyên logo:** `tools/ui_preview/gen_brand_assets.py` sinh `firmware/MotoECU/src/ui/brand_assets.h` (mặt nạ 4 lớp màu, chia dải, nén; khoảng 13 KB). Logo trong ứng dụng (thanh trên: chữ M + chữ MOTRIX; màn hình mở đầu: M + bóng xe + MOTRIX) tô màu theo giao diện sáng/tối. **Bỏ hết hình xe kiểu hoạt hình và chữ "HONDA".**
- **Bảng màu hệ thống** lấy từ logo: đen, trắng F4F6F8, xanh lơ 00C9FD (ACCENT, màu thương hiệu), bóng xe 414B57. Tối: nền 07090D, thẻ 131A24. Sáng: nền EEF2F6, thẻ trắng, ACCENT đậm hơn 0089C9 để chữ trắng trên nút còn đọc rõ. Định nghĩa ở `namespace col` trong `ui.h` (`col::apply`); web dùng cùng bảng màu ở `web/css/app.css`.
- **Giao diện sáng / tối:** Cài đặt → Chung → Giao diện; đổi ngay không khởi động lại; lưu trong `Config::light` (`Config::VERSION` = 8, nên cấu hình giao diện cũ bị đặt lại một lần). **Đừng khai báo `static const` chứa `col::...`** vì nó chỉ khởi tạo một lần và giữ màu cũ.
- **Trang web:** đã đổi tên + logo (hai lớp mặt nạ PNG tô màu theo giao diện, `tools/ui_preview/gen_web_brand.py`), biểu tượng ứng dụng, `manifest`, `sw.js` (`moto-web-v7`), bảng màu sáng/tối. Giao thức và tên thiết bị giữ nguyên.
