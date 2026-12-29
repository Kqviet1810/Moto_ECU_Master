# Moto ECU Master

Đọc `docs/12_ban_giao_viec_dang_do.md` trước khi làm: trạng thái hiện tại, việc kế tiếp, cách dựng môi trường và yêu cầu của người dùng. Rồi đọc `docs/17_ket_qua_xe_that.md`: kết quả đo trên xe thật và việc dở mới nhất.

Cập nhật phần mềm cho máy khách (Cài đặt → Cập nhật, ký ECDSA, GitHub Releases): `docs/19_cap_nhat_phan_mem.md`. DevLink chỉ để phát triển.

Lưu trữ phiên đo (thẻ SD, "Xe của tôi", chat hex): `docs/16_ke_hoach_luu_tru_va_devlink.md` mục 0. Lõi ở `src/storage/` là C++ thuần, kiểm thử bằng `make -C tools/pc_tests test`.

Đọc cuộc trò chuyện thiết bị ↔ ECU không dây để kiểm tra độ chính xác giải mã (mục đích chính của người dùng): `docs/13_devlink.md` mục 6 (`node tools/dev/devlink.mjs trace --ref rpm=...`). Cần số đọc độc lập (đồng hồ / máy chẩn đoán) mới xác nhận được; vết vào `~/.motoecu-traces/`, không đưa vào repo.

Xem giao diện màn hình cảm ứng khi sửa `firmware/MotoECU/src/ui/`: `docs/15_demo_man_hinh.md`.

Luôn giữ:
- Trả lời bằng tiếng Việt.
- Chỉ commit/push khi người dùng yêu cầu; sửa giao diện web thì cho xem trước (`node tools/dev/preview.mjs`), đợi "chốt".
- Chỉ đọc ECU: không thêm lệnh ghi/xóa; mọi đường liên lạc đi qua `EcuService` / `SafetyPolicy`.
- Repo công khai: không đưa mật khẩu, mã bí mật hay dữ liệu cá nhân vào commit.
- Không lách Smart App Control; build/nạp trong WSL (`docs/SETUP.md`) hoặc qua DevLink (`docs/13_devlink.md`).

App điện thoại (Flutter, `app/`) + dẫn đường: bàn giao và cách dựng máy mới ở `docs/23_ban_giao_may_khac.md`; kế hoạch `docs/21_ke_hoach_dan_duong.md`; dàn ý giao diện `docs/22_dan_y_giao_dien_app.md`. Công cụ dựng: `tools/setup/` (`setup_app_tools_wsl.sh`, `app_env.sh`, `app_check.sh`, `emulator_start.sh`).
