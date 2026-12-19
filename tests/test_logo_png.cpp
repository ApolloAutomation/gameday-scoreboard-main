// Palette PNGs through pngle: make -C tests png
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "logo_png.h"

using namespace espn;

static int fails = 0;
#define CHECK(c, ...)                              \
  do {                                             \
    if (!(c)) {                                    \
      fails++;                                     \
      printf("FAIL %s:%d: ", __FILE__, __LINE__);  \
      printf(__VA_ARGS__);                         \
      printf("\n");                                \
    }                                              \
  } while (0)

namespace {

uint32_t crc32(const uint8_t *p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; i++) {
    c ^= p[i];
    for (int k = 0; k < 8; k++)
      c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
  }
  return ~c;
}

void be32(std::vector<uint8_t> &o, uint32_t v) {
  for (int s = 24; s >= 0; s -= 8)
    o.push_back((uint8_t) (v >> s));
}

void chunk(std::vector<uint8_t> &o, const char *type, const std::vector<uint8_t> &data) {
  be32(o, (uint32_t) data.size());
  std::vector<uint8_t> body(type, type + 4);
  body.insert(body.end(), data.begin(), data.end());
  o.insert(o.end(), body.begin(), body.end());
  be32(o, crc32(body.data(), body.size()));
}

// A zlib stream of one stored block
std::vector<uint8_t> stored(const std::vector<uint8_t> &raw) {
  std::vector<uint8_t> z = {0x78, 0x01, 0x01};
  const uint16_t n = (uint16_t) raw.size();
  z.push_back((uint8_t) n);
  z.push_back((uint8_t) (n >> 8));
  z.push_back((uint8_t) ~n);
  z.push_back((uint8_t) (~n >> 8));
  z.insert(z.end(), raw.begin(), raw.end());
  uint32_t a = 1, b = 0;
  for (uint8_t v : raw) {
    a = (a + v) % 65521;
    b = (b + a) % 65521;
  }
  be32(z, b << 16 | a);
  return z;
}

// A 4-bit palette PNG: white square, red bottom row
std::vector<uint8_t> palette_png(int side) {
  std::vector<uint8_t> o = {137, 80, 78, 71, 13, 10, 26, 10};
  std::vector<uint8_t> ihdr;
  be32(ihdr, (uint32_t) side);
  be32(ihdr, (uint32_t) side);
  for (uint8_t v : {4, 3, 0, 0, 0})
    ihdr.push_back(v);
  chunk(o, "IHDR", ihdr);
  chunk(o, "PLTE", {0, 0, 0, 255, 255, 255, 220, 0, 0});
  chunk(o, "tRNS", {0, 255, 255});
  std::vector<uint8_t> raw;
  for (int y = 0; y < side; y++) {
    raw.push_back(0);
    for (int x = 0; x < side; x += 2) {
      auto at = [&](int xx) -> uint8_t {
        if (y == side - 1)
          return 2;
        return xx >= side / 4 && xx < side * 3 / 4 && y >= side / 4 && y < side * 3 / 4 ? 1 : 0;
      };
      raw.push_back((uint8_t) (at(x) << 4 | at(x + 1)));
    }
  }
  chunk(o, "IDAT", stored(raw));
  chunk(o, "IEND", {});
  return o;
}

void px_at(const std::vector<uint8_t> &img, int w, int h, int x, int y, int &r, int &g, int &b, int &a) {
  logo_px_get(img.data(), w * h, y * w + x, r, g, b, a);
}

}  // namespace

int main() {
  const std::vector<uint8_t> png = palette_png(64);
  uint32_t sw = 0, sh = 0;
  CHECK(png_size(png.data(), png.size(), sw, sh) && sw == 64 && sh == 64, "its size: %ux%u", sw, sh);
  std::vector<uint8_t> img;
  int w = 0, h = 0;
  CHECK(host_logo(png, 0, img, w, h) && w == 32 && h == 32, "decoded to 32: %dx%d", w, h);
  int r, g, b, a;
  px_at(img, w, h, 16, 16, r, g, b, a);
  CHECK(r > 240 && g > 240 && b > 240 && a == 255, "white kept: %d %d %d %d", r, g, b, a);
  px_at(img, w, h, 2, 2, r, g, b, a);
  CHECK(a == 0, "tRNS's clear stays clear: %d", a);
  px_at(img, w, h, 5, 31, r, g, b, a);
  CHECK(r > 200 && g < 20 && a == 255, "the palette's red: %d %d %d", r, g, b);
  // The chip's 12 px icon: white stays white, edges clear
  CHECK(host_logo(png, 12, img, w, h) && w == 12, "a 12 px icon");
  px_at(img, w, h, 6, 6, r, g, b, a);
  CHECK(r > 240 && g > 240 && b > 240 && a == 255, "the mark still white: %d %d %d %d", r, g, b, a);
  px_at(img, w, h, 0, 0, r, g, b, a);
  CHECK(a == 0, "its corner clear: %d", a);
  // Real marks, when a folder of them is named
  if (const char *dir = getenv("LOGO_DIR")) {
    for (const char *f : {"2026_mclaren.png", "2026_ferrari.png", "2026_redbullracing.png", "nas_24.png"}) {
      FILE *fp = fopen((std::string(dir) + "/" + f).c_str(), "rb");
      if (fp == nullptr)
        continue;
      std::vector<uint8_t> body;
      int c;
      while ((c = fgetc(fp)) != EOF)
        body.push_back((uint8_t) c);
      fclose(fp);
      long lit = 0;
      CHECK(host_logo(body, 12, img, w, h), "%s decodes", f);
      for (int i = 0; i < w * h; i++)
        lit += img[2 * w * h + i] > 128;
      CHECK(lit > 10, "%s has ink: %ld", f, lit);
      printf("%s: %ld of %d px drawn at 12\n", f, lit, w * h);
    }
  }
  printf(fails == 0 ? "palette PNGs: ok\n" : "palette PNGs: %d failed\n", fails);
  return fails == 0 ? 0 : 1;
}
