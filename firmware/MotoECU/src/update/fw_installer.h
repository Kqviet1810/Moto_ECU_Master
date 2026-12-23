// fw_installer.h - nhận gói cập nhật (.ocfw) theo từng đoạn byte (từ thẻ SD hoặc từ mạng): kiểm đầu gói, chữ ký ECDSA P-256,
// số bản mới hơn, rồi ghi sang khe ứng dụng còn lại, băm SHA-256 trong lúc ghi và chỉ chuyển khe khởi động khi khớp.
// Chỉ dành cho firmware (Update, mbedtls). Phần định dạng thuần: fw_package.h.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "fw_package.h"

namespace moto {

class FwInstaller {
 public:
  enum Err : uint8_t {
    IE_NONE = 0,
    IE_FORMAT,   // không phải gói cập nhật của máy này (sai đầu, chip, sản phẩm)
    IE_SIG,      // chữ ký sai: gói không phải do nhà sản xuất ký
    IE_OLD,      // số bản không mới hơn bản đang chạy
    IE_SIZE,     // cỡ ảnh không hợp lệ / không đủ chỗ / dữ liệu thừa hoặc thiếu
    IE_FLASH,    // lỗi ghi flash
    IE_HASH      // ảnh không khớp SHA-256 trong đầu gói (hỏng khi tải/chép)
  };

  // curVersion: số bản đang chạy (fwpkg::parseVersion(kFwVersion)). allowSame = cho cài lại đúng bản đang chạy.
  // Kiểm đầu gói 128 byte (định dạng, chữ ký, số bản) mà KHÔNG ghi gì: dùng để hỏi trước khi cài.
  static Err inspect(const uint8_t* hdr128, uint32_t curVersion, bool allowSame, fwpkg::Header& out);
  void begin(uint32_t curVersion, bool allowSame = false);
  bool feed(const uint8_t* d, size_t n);   // false = lỗi, xem err(); đã tự hủy lượt ghi
  // true = đã ghi xong và kiểm đủ. activate=true: chuyển khe khởi động (gọi esp_restart() sau đó).
  // activate=false (tải ngầm): ghi và kiểm xong nhưng KHÔNG chuyển khe; bản đang chạy vẫn là bản khởi động. Nhãn khe: stagedLabel().
  bool finish(bool activate = true);
  const char* stagedLabel() const { return stagedLabel_; }
  // Chuyển khe khởi động sang khe đã tải sẵn (người dùng bấm Cập nhật). false = khe không hợp lệ.
  static bool activateStaged(const char* label);
  static bool stagedLooksValid(const char* label);
  void abort();

  Err err() const { return err_; }
  bool headerOk() const { return hdrOk_; }
  uint32_t newVersion() const { return hdr_.version; }
  uint32_t imageSize() const { return hdr_.imageSize; }
  uint32_t written() const { return written_; }
  size_t total() const { return fwpkg::kHdrLen + hdr_.imageSize; }   // chỉ đúng sau headerOk()
  static const char* errText(Err e);   // ASCII, cho log

 private:
  bool fail(Err e);
  uint8_t hdrBuf_[fwpkg::kHdrLen];
  size_t hdrGot_ = 0;
  fwpkg::Header hdr_ = {};
  bool hdrOk_ = false, open_ = false, allowSame_ = false;
  uint32_t cur_ = 0, written_ = 0;
  Err err_ = IE_NONE;
  char stagedLabel_[17] = {0};
  alignas(8) uint8_t shaCtx_[128];   // mbedtls_sha256_context (không lộ header mbedtls ra ngoài)
};

}  // namespace moto
