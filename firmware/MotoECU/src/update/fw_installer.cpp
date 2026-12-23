// fw_installer.cpp - xem fw_installer.h
#include "fw_installer.h"
#include <Arduino.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <mbedtls/ecdsa.h>
#include <mbedtls/ecp.h>
#include <mbedtls/sha256.h>
#include <new>
#include "../net/devlink_service.h"
#include "update_pubkey.h"

namespace moto {

static_assert(sizeof(mbedtls_sha256_context) <= 128, "tăng shaCtx_ trong fw_installer.h");

static mbedtls_sha256_context* sha(uint8_t* raw) { return reinterpret_cast<mbedtls_sha256_context*>(raw); }

// ECDSA P-256 trên SHA-256 của `msg`; sig = r||s (64 byte). Khóa công khai nạp sẵn trong firmware.
static bool verifySig(const uint8_t* msg, size_t n, const uint8_t* sig) {
  uint8_t h[32];
  if (mbedtls_sha256_ret(msg, n, h, 0) != 0) return false;
  mbedtls_ecp_group grp;
  mbedtls_ecp_point Q;
  mbedtls_mpi r, s;
  mbedtls_ecp_group_init(&grp);
  mbedtls_ecp_point_init(&Q);
  mbedtls_mpi_init(&r);
  mbedtls_mpi_init(&s);
  bool ok = mbedtls_ecp_group_load(&grp, MBEDTLS_ECP_DP_SECP256R1) == 0 &&
            mbedtls_ecp_point_read_binary(&grp, &Q, kUpdatePubKey, sizeof kUpdatePubKey) == 0 &&
            mbedtls_ecp_check_pubkey(&grp, &Q) == 0 &&
            mbedtls_mpi_read_binary(&r, sig, 32) == 0 && mbedtls_mpi_read_binary(&s, sig + 32, 32) == 0 &&
            mbedtls_ecdsa_verify(&grp, h, sizeof h, &Q, &r, &s) == 0;
  mbedtls_mpi_free(&s);
  mbedtls_mpi_free(&r);
  mbedtls_ecp_point_free(&Q);
  mbedtls_ecp_group_free(&grp);
  return ok;
}

FwInstaller::Err FwInstaller::inspect(const uint8_t* hdr, uint32_t curVersion, bool allowSame, fwpkg::Header& out) {
  const esp_partition_t* slot = esp_ota_get_next_update_partition(nullptr);
  if (!slot) return IE_SIZE;
  const fwpkg::Err pe = fwpkg::parse(hdr, slot->size, out);
  if (pe == fwpkg::E_SIZE) return IE_SIZE;
  if (pe != fwpkg::E_OK) return IE_FORMAT;
  if (!verifySig(hdr, fwpkg::kSignedLen, out.sig)) return IE_SIG;   // chữ ký TRƯỚC khi tin bất cứ trường nào
  if (out.version < curVersion || (out.version == curVersion && !allowSame)) return IE_OLD;
  return IE_NONE;
}

void FwInstaller::begin(uint32_t curVersion, bool allowSame) {
  abort();
  cur_ = curVersion;
  allowSame_ = allowSame;
  hdrGot_ = 0;
  hdrOk_ = false;
  written_ = 0;
  err_ = IE_NONE;
  memset(&hdr_, 0, sizeof hdr_);
}

bool FwInstaller::fail(Err e) {
  if (open_) { Update.abort(); mbedtls_sha256_free(sha(shaCtx_)); open_ = false; }
  err_ = e;
  return false;
}

bool FwInstaller::feed(const uint8_t* d, size_t n) {
  if (err_ != IE_NONE) return false;
  while (n && !hdrOk_) {   // gom đủ 128 byte đầu rồi kiểm
    size_t k = fwpkg::kHdrLen - hdrGot_;
    if (k > n) k = n;
    memcpy(hdrBuf_ + hdrGot_, d, k);
    hdrGot_ += k;
    d += k;
    n -= k;
    if (hdrGot_ < fwpkg::kHdrLen) return true;
    const Err ie = inspect(hdrBuf_, cur_, allowSame_, hdr_);
    if (ie != IE_NONE) return fail(ie);
    if (!Update.begin(hdr_.imageSize, U_FLASH)) return fail(IE_FLASH);
    mbedtls_sha256_init(sha(shaCtx_));
    mbedtls_sha256_starts_ret(sha(shaCtx_), 0);
    open_ = true;
    hdrOk_ = true;
  }
  if (!n) return true;
  if (written_ + n > hdr_.imageSize) return fail(IE_SIZE);   // thừa dữ liệu
  mbedtls_sha256_update_ret(sha(shaCtx_), d, n);
  if (Update.write(const_cast<uint8_t*>(d), n) != n) return fail(IE_FLASH);
  written_ += (uint32_t)n;
  return true;
}

bool FwInstaller::finish(bool activate) {
  if (err_ != IE_NONE) return false;
  if (!hdrOk_ || !open_ || written_ != hdr_.imageSize) return fail(IE_SIZE);   // thiếu dữ liệu
  uint8_t dig[32];
  mbedtls_sha256_finish_ret(sha(shaCtx_), dig);
  mbedtls_sha256_free(sha(shaCtx_));
  uint8_t diff = 0;
  for (int i = 0; i < 32; i++) diff |= (uint8_t)(dig[i] ^ hdr_.sha[i]);
  if (diff) { open_ = true; return fail(IE_HASH); }   // open_ để fail() hủy lượt ghi
  const esp_partition_t* target = esp_ota_get_next_update_partition(nullptr);   // khe vừa ghi (trước khi Update.end đổi khe khởi động)
  const esp_partition_t* running = esp_ota_get_running_partition();
  if (!Update.end(true)) { open_ = false; err_ = IE_FLASH; return false; }
  open_ = false;
  if (target) strlcpy(stagedLabel_, target->label, sizeof stagedLabel_);
  if (!activate) {
    // Update.end đã đặt khe mới làm khe khởi động: đặt lại khe đang chạy. Mất điện đúng lúc này thì máy lên bản mới (đã kiểm đủ chữ ký + SHA-256).
    if (running) esp_ota_set_boot_partition(running);
    return true;
  }
  devMarkUpdatePending();   // bản mới phải chạy ổn 30 s, nếu không máy tự quay về bản cũ
  return true;
}

bool FwInstaller::stagedLooksValid(const char* label) {
  if (!label || !label[0]) return false;
  const esp_partition_t* p = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, label);
  const esp_partition_t* run = esp_ota_get_running_partition();
  if (!p || (run && p->address == run->address)) return false;
  uint8_t b = 0;
  return esp_partition_read(p, 0, &b, 1) == ESP_OK && b == 0xE9;   // ảnh ESP32 bắt đầu bằng 0xE9
}

bool FwInstaller::activateStaged(const char* label) {
  if (!stagedLooksValid(label)) return false;
  const esp_partition_t* p = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, label);
  if (esp_ota_set_boot_partition(p) != ESP_OK) return false;
  devMarkUpdatePending();
  return true;
}

void FwInstaller::abort() {
  if (open_) { Update.abort(); mbedtls_sha256_free(sha(shaCtx_)); open_ = false; }
}

const char* FwInstaller::errText(Err e) {
  switch (e) {
    case IE_NONE: return "ok";
    case IE_FORMAT: return "format";
    case IE_SIG: return "signature";
    case IE_OLD: return "not-newer";
    case IE_SIZE: return "size";
    case IE_FLASH: return "flash";
    case IE_HASH: return "hash";
  }
  return "?";
}

}  // namespace moto
