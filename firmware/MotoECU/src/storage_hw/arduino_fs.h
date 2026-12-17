// arduino_fs.h - IFs trên fs::FS của Arduino-ESP32 (dùng chung cho SD và LittleFS). Chỉ dành cho firmware.
// Mọi hàm chạy ở luồng loop(). enter_ (nếu có) được gọi trước MỖI thao tác để mượn bus SPI từ màn hình; việc trả bus do
// storageFrameEnd() làm một lần cuối khung hình, nên một chuỗi thao tác liên tiếp chỉ tốn một lần mượn / trả.
#pragma once
#include <Arduino.h>
#include <FS.h>
#include <string.h>
#include "../storage/fs_iface.h"

namespace moto {
namespace store {

class ArduinoFs : public IFs {
 public:
  ArduinoFs(fs::FS& f, uint64_t (*total)(), uint64_t (*used)(), void (*enter)() = 0) : f_(f), total_(total), used_(used), enter_(enter) {}

  bool exists(const char* p) override { in(); return f_.exists(p); }
  bool isDir(const char* p) override {
    in();
    File f = f_.open(p, FILE_READ);
    bool d = f && f.isDirectory();
    f.close();
    return d;
  }
  bool mkdir(const char* p) override { in(); return isDirNoIn(p) || f_.mkdir(p); }
  bool writeFile(const char* p, const uint8_t* d, size_t n) override {
    in();
    File f = f_.open(p, FILE_WRITE);
    if (!f) return false;
    size_t w = n ? f.write(d, n) : 0;
    f.close();
    return w == n;
  }
  bool appendFile(const char* p, const uint8_t* d, size_t n) override {
    in();
    File f = f_.open(p, FILE_APPEND);
    if (!f) return false;
    size_t w = n ? f.write(d, n) : 0;
    f.close();
    return w == n;
  }
  int readFile(const char* p, size_t off, uint8_t* out, size_t cap) override {
    in();
    File f = f_.open(p, FILE_READ);
    if (!f || f.isDirectory()) { f.close(); return -1; }
    if (off && !f.seek(off)) { f.close(); return off >= f.size() ? 0 : -1; }
    size_t n = cap ? f.read(out, cap) : 0;
    f.close();
    return (int)n;
  }
  int64_t fileSize(const char* p) override {
    in();
    File f = f_.open(p, FILE_READ);
    if (!f || f.isDirectory()) { f.close(); return -1; }
    int64_t s = (int64_t)f.size();
    f.close();
    return s;
  }
  bool remove(const char* p) override { in(); return f_.remove(p); }
  bool removeDir(const char* p) override { in(); return f_.rmdir(p); }
  bool rename(const char* a, const char* b) override {
    in();
    if (f_.exists(b)) return false;   // giống FAT: không ghi đè (LittleFS thì ghi đè được, nhưng Store không dựa vào đó)
    return f_.rename(a, b);
  }
  int list(const char* dir, ListFn fn, void* user) override {
    in();
    File d = f_.open(dir, FILE_READ);
    if (!d || !d.isDirectory()) { d.close(); return -1; }
    int n = 0;
    for (File e = d.openNextFile(); e; e = d.openNextFile()) {
      DirEntry de;
      const char* nm = e.name();
      const char* sl = strrchr(nm, '/');
      if (sl) nm = sl + 1;
      strlcpy(de.name, nm, sizeof de.name);
      de.dir = e.isDirectory();
      de.size = de.dir ? 0 : (uint32_t)e.size();
      e.close();
      n++;
      if (!fn(user, de)) break;
    }
    d.close();
    return n;
  }
  uint64_t totalBytes() override { in(); return total_ ? total_() : 0; }
  uint64_t freeBytes() override {
    in();
    uint64_t t = total_ ? total_() : 0, u = used_ ? used_() : 0;
    return u < t ? t - u : 0;
  }

 private:
  void in() { if (enter_) enter_(); }
  bool isDirNoIn(const char* p) {
    File f = f_.open(p, FILE_READ);
    bool d = f && f.isDirectory();
    f.close();
    return d;
  }
  fs::FS& f_;
  uint64_t (*total_)();
  uint64_t (*used_)();
  void (*enter_)();
};

}  // namespace store
}  // namespace moto
