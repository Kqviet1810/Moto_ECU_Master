// storage_service.h - ghép lớp lưu trữ (src/storage) vào firmware: chọn thẻ SD hoặc LittleFS, dựng Store / Recorder / StorageApi.
// Mọi truy cập thẻ nhớ chỉ ở luồng loop() (cùng luồng màn hình): xem storage/fs_iface.h.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "../storage/recorder.h"
#include "../storage/storage_api.h"
#include "../storage/store.h"

namespace moto {

struct StorageInit {
  void (*busEnter)();                // mượn bus SPI từ màn hình trước khi chạm thẻ SD (null = không cần)
  void (*busLeave)();                // trả bus lại cho màn hình
  void (*onSimToggle)(bool on);      // người dùng đổi "ghi cả phiên mô phỏng" → lưu cấu hình
  const char* fw;
  const char* decoder;
  bool recSim;
};

// false = không dựng được ở đâu cả (cả thẻ lẫn LittleFS); khi đó firmware vẫn chạy bình thường, chỉ không lưu phiên.
bool storageBegin(const StorageInit& in);
bool storageReady();
bool storageOnSd();
store::Store* storageStore();
store::Recorder* storageRecorder();
store::StorageApi* storageApi();

// Gọi mỗi vòng loop(): xử lý yêu cầu web đã xếp hàng. Gọi storageFrameEnd() sau cùng, trước khi vẽ: trả bus SPI cho màn hình.
void storageLoopTick();
void storageFrameEnd();

// Cho NetHooks (luồng link).
bool storageSubmit(int client, const char* line);
int storagePoll(int* client, char* out, size_t cap);
// Cho DevLink (công cụ phát triển, luồng riêng): cùng hàng đợi nhưng vòng trả lời riêng.
bool storageDevSubmit(const char* line);
int storageDevPoll(char* out, size_t cap);

}  // namespace moto
