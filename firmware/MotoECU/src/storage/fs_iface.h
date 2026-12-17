// fs_iface.h - giao diện hệ thống tệp tối thiểu cho lớp lưu trữ (thẻ SD hoặc LittleFS trong chip). C++ thuần để kiểm thử trên PC.
// Mọi hàm chạy trên MỘT luồng (luồng loop(), cùng luồng với màn hình, để không tranh bus SPI với LCD).
// Tên tệp / thư mục luôn theo dạng 8.3 (≤ 8 ký tự + đuôi ≤ 3) để chạy cả khi thư viện FAT không bật tên dài.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace moto {
namespace store {

struct DirEntry {
  char name[24];
  bool dir;
  uint32_t size;
};

class IFs {
 public:
  virtual ~IFs() {}
  virtual bool exists(const char* path) = 0;
  virtual bool isDir(const char* path) = 0;
  virtual bool mkdir(const char* path) = 0;                                      // một cấp; true nếu đã có
  virtual bool writeFile(const char* path, const uint8_t* d, size_t n) = 0;      // tạo / ghi đè cả tệp
  virtual bool appendFile(const char* path, const uint8_t* d, size_t n) = 0;     // tạo nếu chưa có; mở - ghi - đóng mỗi lần
  virtual int readFile(const char* path, size_t offset, uint8_t* out, size_t cap) = 0;   // số byte đọc được, -1 nếu lỗi
  virtual int64_t fileSize(const char* path) = 0;                                // -1 nếu không có
  virtual bool remove(const char* path) = 0;                                     // tệp
  virtual bool removeDir(const char* path) = 0;                                  // thư mục rỗng
  virtual bool rename(const char* from, const char* to) = 0;                     // đích đã có: KHÔNG ghi đè (giống FAT)
  // Gọi fn cho từng mục (không theo thứ tự). fn trả false = dừng. Trả số mục đã duyệt, -1 nếu lỗi / không phải thư mục.
  typedef bool (*ListFn)(void* user, const DirEntry& e);
  virtual int list(const char* dir, ListFn fn, void* user) = 0;
  virtual uint64_t totalBytes() = 0;
  virtual uint64_t freeBytes() = 0;
};

}  // namespace store
}  // namespace moto
