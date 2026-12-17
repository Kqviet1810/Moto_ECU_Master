// inflate_test.cpp - kiểm bộ giải nén nhãn: mọi nhãn trong assets.h sau khi giải nén phải GIỐNG TỪNG BYTE bản chưa nén
// (gen_ui_assets.py --dump-raw ra tệp). Chạy: ./inflate_test <tệp raw>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "../../firmware/MotoECU/src/ui/assets.h"
#include "../../firmware/MotoECU/src/ui/inflate.h"

int main(int argc, char** argv) {
  if (argc < 2) { fprintf(stderr, "dung: inflate_test <labels.raw>\n"); return 2; }
  FILE* f = fopen(argv[1], "rb");
  if (!f) { fprintf(stderr, "khong mo duoc %s\n", argv[1]); return 2; }
  int n = 0, bad = 0, packed = 0;
  size_t zsum = 0, rawsum = 0;
  uint16_t w, h; uint32_t len;
  std::vector<uint8_t> raw, out(assets::LABEL_MAX_BYTES);
  while (fread(&w, 2, 1, f) == 1 && fread(&h, 2, 1, f) == 1 && fread(&len, 4, 1, f) == 1) {
    raw.resize(len);
    if (fread(raw.data(), 1, len, f) != len) { fprintf(stderr, "tep cut\n"); return 2; }
    if (n >= assets::L_COUNT) { printf("FAIL: tep co nhieu nhan hon assets.h\n"); return 1; }
    const assets::Mask& m = assets::LABELS[n];
    rawsum += len;
    if (m.w != w || m.h != h) { printf("FAIL nhan %d: kich thuoc %dx%d != %dx%d\n", n, m.w, m.h, w, h); bad++; }
    else if (m.z) {
      packed++; zsum += m.z;
      int r = ui::inf::inflateRaw(m.a, m.z, out.data(), out.size());
      if (r != (int)len || memcmp(out.data(), raw.data(), len) != 0) { printf("FAIL nhan %d: giai nen sai (tra ve %d, can %u)\n", n, r, len); bad++; }
    } else {
      zsum += len;
      if (memcmp(m.a, raw.data(), len) != 0) { printf("FAIL nhan %d (de tho): khac\n", n); bad++; }
    }
    n++;
  }
  fclose(f);
  if (n != assets::L_COUNT) { printf("FAIL: tep co %d nhan, assets.h co %d\n", n, (int)assets::L_COUNT); bad++; }
  // hỏng dữ liệu phải bị từ chối chứ không được ghi tràn
  uint8_t junk[16] = {0xFF, 0x13, 0x77, 0x00, 0xAB, 0xCD, 0xEF, 0x01, 0x23, 0x45, 0x67, 0x89, 0x10, 0x20, 0x30, 0x40};
  int rj = ui::inf::inflateRaw(junk, sizeof junk, out.data(), 8);
  if (rj > 8) { printf("FAIL: du lieu rac ghi tran (%d)\n", rj); bad++; }
  printf("%d nhan (%d nen), %zu -> %zu byte, %d loi\n", n, packed, rawsum, zsum, bad);
  printf(bad ? "INFLATE TEST FAIL\n" : "INFLATE TEST OK\n");
  return bad ? 1 : 0;
}
