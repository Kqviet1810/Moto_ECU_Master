// bin_frame.h - khung nhị phân cho số liệu trực tiếp (nhỏ hơn JSON khoảng 4 lần).
// Khung: FF | loại | len | payload[len] | CRC16-CCITT (LE) trên loại+len+payload.
// Byte FF không bao giờ xuất hiện trong văn bản UTF-8 nên khung nằm lẫn được với các dòng JSON và log.
//
// payload loại 1 (live), little-endian:  ts u32 | n u16 | q u16 | ok u32 | cand u32 | int16 cho mỗi bit bật trong ok
// Giá trị thật = int16 / scale[i] (scale gửi trong hello).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "../ui/ecu_data.h"

namespace moto {
namespace link {

static const uint8_t kBinMagic = 0xFF;
static const uint8_t kBinLive = 1;
static const size_t kBinLiveMax = 3 + 16 + 2 * ui::M_COUNT + 2;

// Thứ tự trùng ui::Metric.
extern const uint16_t kMetricScale[ui::M_COUNT];
extern const char* const kMetricId[ui::M_COUNT];

uint16_t crc16(const uint8_t* p, size_t n);
// Trả số byte đã ghi (0 nếu cap không đủ).
size_t encodeLive(uint8_t* out, size_t cap, uint32_t ts, uint16_t seq, uint16_t queueMs, const ui::Data& d);

}  // namespace link
}  // namespace moto
