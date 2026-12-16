// json_min.h - đọc trường ở cấp ngoài cùng của MỘT đối tượng JSON, và ghép JSON vào bộ đệm cố định.
// Không cấp phát động: giao thức chỉ có vài thông điệp phẳng nên không cần thư viện JSON.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace moto {
namespace link {

bool jsonStr(const char* json, const char* key, char* out, size_t cap);   // false nếu thiếu, sai kiểu hoặc dài quá cap-1
bool jsonInt(const char* json, const char* key, long* out);
bool jsonBool(const char* json, const char* key, bool* out);              // true/false/1/0

class JsonBuf {
 public:
  JsonBuf(char* p, size_t cap) : p_(p), cap_(cap), n_(0), ok_(cap > 0) { if (cap) p[0] = 0; }
  void raw(const char* s);
  void str(const char* s);                 // chuỗi có ngoặc kép, đã thoát ký tự
  void fmt(const char* f, ...) __attribute__((format(printf, 2, 3)));
  size_t len() const { return n_; }
  bool ok() const { return ok_; }          // false = tràn, không được gửi
  const char* c_str() const { return p_; }

 private:
  void put(char c);
  char* p_;
  size_t cap_, n_;
  bool ok_;
};

}  // namespace link
}  // namespace moto
