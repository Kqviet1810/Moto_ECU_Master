#include "json_min.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace moto {
namespace link {

static const char* ws(const char* p) {
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
  return p;
}

static int hexv(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

struct Out {
  char* p;
  size_t cap, n;
  bool fit;
  void put(unsigned c) {
    if (p && n + 1 < cap) p[n++] = (char)c;
    else fit = false;
  }
};

// p trỏ vào dấu " mở. Trả con trỏ sau dấu " đóng, hoặc null nếu hỏng. *fit = false nếu out không đủ chỗ.
static const char* readString(const char* p, char* out, size_t cap, bool* fit) {
  Out o = {out, cap, 0, true};
  for (p++; *p && *p != '"'; p++) {
    if (*p != '\\') { o.put((unsigned char)*p); continue; }
    p++;
    switch (*p) {
      case '"': o.put('"'); break;
      case '\\': o.put('\\'); break;
      case '/': o.put('/'); break;
      case 'b': o.put('\b'); break;
      case 'f': o.put('\f'); break;
      case 'n': o.put('\n'); break;
      case 'r': o.put('\r'); break;
      case 't': o.put('\t'); break;
      case 'u': {
        unsigned v = 0;
        for (int i = 0; i < 4; i++) {
          int h = hexv(p[1]);
          if (h < 0) return 0;
          v = v * 16 + (unsigned)h;
          p++;
        }
        if (v == 0 || (v >= 0xD800 && v <= 0xDFFF)) return 0;
        if (v < 0x80) o.put(v);
        else if (v < 0x800) { o.put(0xC0 | (v >> 6)); o.put(0x80 | (v & 0x3F)); }
        else { o.put(0xE0 | (v >> 12)); o.put(0x80 | ((v >> 6) & 0x3F)); o.put(0x80 | (v & 0x3F)); }
        break;
      }
      default: return 0;
    }
  }
  if (*p != '"') return 0;
  if (out && cap) out[o.n] = 0;
  if (fit) *fit = o.fit;
  return p + 1;
}

static const char* skipValue(const char* p) {
  int depth = 0;
  for (;;) {
    p = ws(p);
    if (*p == '"') {
      p = readString(p, 0, 0, 0);
      if (!p) return 0;
    } else if (*p == '{' || *p == '[') {
      depth++;
      p++;
      continue;
    } else if (*p == '}' || *p == ']') {
      if (!depth) return 0;
      depth--;
      p++;
    } else {
      const char* s = p;
      while (*p && !strchr(",:}] \t\r\n", *p)) p++;
      if (p == s) return 0;
    }
    if (!depth) return p;
    p = ws(p);
    if (*p == ',' || *p == ':') p++;
  }
}

static const char* findValue(const char* json, const char* key) {
  const char* p = ws(json);
  if (*p != '{') return 0;
  p++;
  for (;;) {
    p = ws(p);
    if (*p != '"') return 0;
    char k[16];
    bool fit = false;
    p = readString(p, k, sizeof k, &fit);
    if (!p) return 0;
    p = ws(p);
    if (*p != ':') return 0;
    p = ws(p + 1);
    if (fit && !strcmp(k, key)) return p;
    p = skipValue(p);
    if (!p) return 0;
    p = ws(p);
    if (*p != ',') return 0;
    p++;
  }
}

bool jsonStr(const char* json, const char* key, char* out, size_t cap) {
  if (cap) out[0] = 0;
  const char* v = findValue(json, key);
  if (!v || *v != '"') return false;
  bool fit = false;
  if (!readString(v, out, cap, &fit) || !fit) {
    if (cap) out[0] = 0;
    return false;
  }
  return true;
}

bool jsonInt(const char* json, const char* key, long* out) {
  const char* v = findValue(json, key);
  if (!v) return false;
  bool neg = *v == '-';
  if (neg) v++;
  if (*v < '0' || *v > '9') return false;
  long x = 0;
  for (; *v >= '0' && *v <= '9'; v++) {
    if (x > 100000000L) return false;
    x = x * 10 + (*v - '0');
  }
  *out = neg ? -x : x;
  return true;
}

bool jsonBool(const char* json, const char* key, bool* out) {
  const char* v = findValue(json, key);
  if (!v) return false;
  if (!strncmp(v, "true", 4) || *v == '1') { *out = true; return true; }
  if (!strncmp(v, "false", 5) || *v == '0') { *out = false; return true; }
  return false;
}

void JsonBuf::put(char c) {
  if (n_ + 1 >= cap_) { ok_ = false; return; }
  p_[n_++] = c;
  p_[n_] = 0;
}

void JsonBuf::raw(const char* s) {
  while (*s) put(*s++);
}

void JsonBuf::str(const char* s) {
  put('"');
  for (; s && *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') { put('\\'); put((char)c); }
    else if (c < 0x20) fmt("\\u%04x", c);
    else put((char)c);
  }
  put('"');
}

void JsonBuf::fmt(const char* f, ...) {
  if (n_ >= cap_) { ok_ = false; return; }
  va_list a;
  va_start(a, f);
  int w = vsnprintf(p_ + n_, cap_ - n_, f, a);
  va_end(a);
  if (w < 0 || (size_t)w >= cap_ - n_) { ok_ = false; return; }
  n_ += (size_t)w;
}

}  // namespace link
}  // namespace moto
