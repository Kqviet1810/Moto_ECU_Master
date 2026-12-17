// mem_fs.h - hệ tệp trong bộ nhớ cho kiểm thử lớp lưu trữ: giống FAT (đổi tên không ghi đè), có giới hạn dung lượng và
// "cắt điện": failAfter = N → sau N thao tác ghi thì mọi thao tác ghi đều thất bại và không đổi gì.
#pragma once
#include <string.h>
#include <algorithm>
#include <vector>
#include <map>
#include <set>
#include <string>
#include "storage/fs_iface.h"

class MemFs : public moto::store::IFs {
 public:
  std::map<std::string, std::string> files;
  std::set<std::string> dirs;
  long ops = 0, failAfter = -1;
  uint64_t capacity = 8ull << 30;

  MemFs() { dirs.insert("/"); }
  static std::string parent(const std::string& p) { size_t i = p.rfind('/'); return i == 0 ? "/" : p.substr(0, i); }
  bool dead() { ops++; return failAfter >= 0 && ops > failAfter; }
  uint64_t used() const { uint64_t u = 0; for (auto& f : files) u += f.second.size() + 512; return u; }

  bool exists(const char* p) override { return files.count(p) || dirs.count(p); }
  bool exists(const std::string& p) { return exists(p.c_str()); }
  bool isDir(const std::string& p) { return isDir(p.c_str()); }
  bool isDir(const char* p) override { return dirs.count(p) > 0; }
  bool mkdir(const char* p) override {
    if (dirs.count(p)) return true;
    if (dead() || files.count(p) || !dirs.count(parent(p))) return false;
    dirs.insert(p);
    return true;
  }
  bool writeFile(const char* p, const uint8_t* d, size_t n) override {
    if (dead() || dirs.count(p) || !dirs.count(parent(p))) return false;
    if (used() + n > capacity) return false;
    files[p].assign(reinterpret_cast<const char*>(d), n);
    return true;
  }
  bool appendFile(const char* p, const uint8_t* d, size_t n) override {
    if (dead() || dirs.count(p) || !dirs.count(parent(p))) return false;
    if (used() + n > capacity) return false;
    files[p].append(reinterpret_cast<const char*>(d), n);
    return true;
  }
  int readFile(const char* p, size_t off, uint8_t* out, size_t cap) override {
    auto it = files.find(p);
    if (it == files.end()) return -1;
    if (off >= it->second.size()) return 0;
    size_t n = std::min(cap, it->second.size() - off);
    memcpy(out, it->second.data() + off, n);
    return (int)n;
  }
  int64_t fileSize(const char* p) override { auto it = files.find(p); return it == files.end() ? -1 : (int64_t)it->second.size(); }
  bool remove(const char* p) override { if (dead()) return false; return files.erase(p) > 0; }
  bool removeDir(const char* p) override {
    if (dead() || !dirs.count(p) || std::string(p) == "/") return false;
    std::string pre = std::string(p) + "/";
    for (auto& f : files) if (f.first.compare(0, pre.size(), pre) == 0) return false;
    for (auto& d : dirs) if (d.compare(0, pre.size(), pre) == 0) return false;
    dirs.erase(p);
    return true;
  }
  bool rename(const char* from, const char* to) override {
    if (dead() || exists(to) || !dirs.count(parent(to))) return false;
    if (files.count(from)) { files[to] = files[from]; files.erase(from); return true; }
    if (!dirs.count(from)) return false;
    std::string pre = std::string(from) + "/", np = std::string(to) + "/";
    std::map<std::string, std::string> nf;
    for (auto& f : files) nf[f.first.compare(0, pre.size(), pre) == 0 ? np + f.first.substr(pre.size()) : f.first] = f.second;
    std::set<std::string> nd;
    for (auto& d : dirs) nd.insert(d == from ? std::string(to) : (d.compare(0, pre.size(), pre) == 0 ? np + d.substr(pre.size()) : d));
    files.swap(nf);
    dirs.swap(nd);
    return true;
  }
  int list(const char* dir, ListFn fn, void* user) override {
    if (!dirs.count(dir)) return -1;
    std::string pre = std::string(dir) == "/" ? "/" : std::string(dir) + "/";
    std::vector<moto::store::DirEntry> es;
    for (auto& f : files) if (f.first.compare(0, pre.size(), pre) == 0 && f.first.find('/', pre.size()) == std::string::npos) {
      moto::store::DirEntry e; memset(&e, 0, sizeof e);
      snprintf(e.name, sizeof e.name, "%s", f.first.c_str() + pre.size()); e.size = (uint32_t)f.second.size(); es.push_back(e);
    }
    for (auto& d : dirs) if (d.size() > pre.size() && d.compare(0, pre.size(), pre) == 0 && d.find('/', pre.size()) == std::string::npos) {
      moto::store::DirEntry e; memset(&e, 0, sizeof e);
      snprintf(e.name, sizeof e.name, "%s", d.c_str() + pre.size()); e.dir = true; es.push_back(e);
    }
    int n = 0;
    for (auto& e : es) { n++; if (!fn(user, e)) break; }
    return n;
  }
  uint64_t totalBytes() override { return capacity; }
  uint64_t freeBytes() override { uint64_t u = used(); return u >= capacity ? 0 : capacity - u; }
  std::string text(const std::string& p) const { auto it = files.find(p); return it == files.end() ? std::string() : it->second; }
};
