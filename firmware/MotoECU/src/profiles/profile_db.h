// profile_db.h - cơ sở dữ liệu profile + bố cục giải mã dựng sẵn (nằm trong flash).
// Override từ thẻ SD (JSON) sẽ thêm ở bước sau; lõi chỉ làm việc với các struct trong profile_types.h.
#pragma once
#include "profile_types.h"
#include "../protocol/honda/honda_codec.h"

namespace moto {

extern const WakeTiming kWakeTimings[];   // bộ timing thử (chuẩn 300/70/120 đứng đầu)
extern const uint8_t kWakeTimingCount;

uint8_t layoutCount();
const DecodeLayout* layoutAt(uint8_t i);
const DecodeLayout* layoutById(const char* id);

uint8_t profileCount();
const EcuProfile* profileAt(uint8_t i);
const EcuProfile* profileById(const char* id);
const EcuProfile* genericHondaProfile();
// Gợi ý theo năm đời xe người dùng chọn (0 = không biết).
const EcuProfile* profileForYear(int year);
// Tra ECM ID (đọc từ bảng 0x00). Không có trong DB → nullptr.
const EcmIdEntry* findEcmId(const uint8_t* id5);

}  // namespace moto
