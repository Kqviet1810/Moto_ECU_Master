// ui_bridge.h - nối trang "Lưu trữ" của màn hình cảm ứng (ui::StoreView / ui::StoreReq) với Store. C++ thuần, kiểm thử được trên PC.
// Chạy ở luồng loop() như mọi truy cập thẻ nhớ khác.
#pragma once
#include "../ui/ecu_data.h"
#include "recorder.h"
#include "store.h"

namespace moto {
namespace store {

// Dựng bản chụp theo vị trí người dùng đang xem (req.vehSkip / openVid / sesSkip). onSd chỉ để hiển thị.
void buildStoreView(Store& st, Recorder* rec, bool onSd, const ui::StoreReq& req, ui::StoreView& out);
// Thực hiện thao tác người dùng yêu cầu (ghim / xóa / xóa sạch / bật ghi phiên mô phỏng). Bị từ chối khi đang ghi phiên (trừ ghim và công tắc).
// simHook (nếu có) được gọi khi công tắc đổi, để lưu cấu hình. Trả true nếu đã làm.
bool applyStoreReq(Store& st, Recorder* rec, const ui::StoreReq& req, void (*simHook)(bool on));
// Chuỗi hiển thị: chỉ giữ ASCII (ký tự nhiều byte → '?') vì phông dữ liệu người dùng của màn hình chỉ có ASCII.
void asciiOnly(const char* in, char* out, size_t cap);

}  // namespace store
}  // namespace moto
