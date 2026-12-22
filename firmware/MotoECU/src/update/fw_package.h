// fw_package.h - đầu gói cập nhật (.ocfw) và số bản. C++ thuần (kiểm thử trên PC: tools/pc_tests).
// Định dạng và cách ký: tools/release/sign_fw.py. Chữ ký ECDSA kiểm ở fw_installer.cpp (chỉ firmware).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace moto {
namespace fwpkg {

static const size_t kHdrLen = 128;
static const size_t kSignedLen = 64;   // chữ ký phủ byte 0..63 của đầu (đã gồm sha256 của ảnh)
static const uint8_t kChipEsp32S3 = 9;
static const char kProduct[] = "MOTOECU";

struct Header {
  uint32_t imageSize;
  uint32_t version;    // major<<16 | minor<<8 | patch
  uint8_t sha[32];     // SHA-256 của ảnh
  uint8_t sig[64];     // r||s
};

enum Err : uint8_t { E_OK = 0, E_MAGIC, E_FORMAT, E_CHIP, E_PRODUCT, E_SIZE };

inline uint32_t le32(const uint8_t* p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

// Đọc đầu 128 byte. maxImage = cỡ khe ứng dụng.
inline Err parse(const uint8_t* b, size_t maxImage, Header& h) {
  if (memcmp(b, "OCFW", 4) != 0) return E_MAGIC;
  if (b[4] != 1) return E_FORMAT;
  if (b[5] != kChipEsp32S3) return E_CHIP;
  char prod[17];
  memcpy(prod, b + 48, 16);
  prod[16] = 0;
  if (strcmp(prod, kProduct) != 0) return E_PRODUCT;
  h.imageSize = le32(b + 8);
  h.version = le32(b + 12);
  if (h.imageSize < 1024 || h.imageSize > maxImage) return E_SIZE;
  memcpy(h.sha, b + 16, 32);
  memcpy(h.sig, b + 64, 64);
  return E_OK;
}

// "fw-1.2.3", "1.2.3", "v1.2.3" -> major<<16|minor<<8|patch; 0 nếu không đọc được.
inline uint32_t parseVersion(const char* s) {
  if (!s) return 0;
  while (*s && (*s < '0' || *s > '9')) s++;
  uint32_t v[3] = {0, 0, 0};
  int i = 0;
  bool any = false;
  for (; *s && i < 3; s++) {
    if (*s >= '0' && *s <= '9') { v[i] = v[i] * 10 + (uint32_t)(*s - '0'); any = true; if (v[i] > 255) return 0; }
    else if (*s == '.') i++;
    else break;
  }
  return any ? (v[0] << 16) | (v[1] << 8) | v[2] : 0;
}

inline void versionStr(uint32_t v, char* out, size_t n) {
  if (!n) return;
  unsigned a = (v >> 16) & 255, b = (v >> 8) & 255, c = v & 255;
  size_t p = 0;
  unsigned parts[3] = {a, b, c};
  for (int i = 0; i < 3; i++) {
    char t[5];
    int k = 0;
    unsigned x = parts[i];
    if (x == 0) t[k++] = '0';
    while (x) { t[k++] = (char)('0' + x % 10); x /= 10; }
    while (k && p + 1 < n) out[p++] = t[--k];
    if (i < 2 && p + 1 < n) out[p++] = '.';
  }
  out[p] = 0;
}

// Lấy giá trị chuỗi/số của một khóa trong latest.json phẳng (không lồng nhau). Trả độ dài chép được, 0 nếu không thấy.
inline size_t jsonGet(const char* json, const char* key, char* out, size_t n) {
  if (!json || !n) return 0;
  char pat[40];
  size_t kl = strlen(key);
  if (kl + 3 > sizeof pat) return 0;
  pat[0] = '"';
  memcpy(pat + 1, key, kl);
  pat[kl + 1] = '"';
  pat[kl + 2] = 0;
  const char* p = strstr(json, pat);
  if (!p) return 0;
  p += kl + 2;
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
  if (*p != ':') return 0;
  p++;
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
  size_t w = 0;
  if (*p == '"') {
    p++;
    while (*p && *p != '"' && w + 1 < n) { if (*p == '\\' && p[1]) p++; out[w++] = *p++; }
  } else {
    while (*p && *p != ',' && *p != '}' && *p != '\r' && *p != '\n' && *p != ' ' && w + 1 < n) out[w++] = *p++;
  }
  out[w] = 0;
  return w;
}

// Tên tệp phải đơn giản: chặn đường dẫn lạ trong latest.json (".." , "/", ":" ...).
inline bool safeFileName(const char* f) {
  size_t n = strlen(f);
  if (n < 5 || n > 48) return false;
  for (size_t i = 0; i < n; i++) {
    char c = f[i];
    bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
    if (!ok) return false;
  }
  return f[0] != '.' && strstr(f, "..") == 0;
}

}  // namespace fwpkg
}  // namespace moto
