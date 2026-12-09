// Still PNGs for review images, any number of colors
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

inline uint32_t png_crc(const uint8_t *p, size_t n, uint32_t c = 0xFFFFFFFFu) {
  for (size_t i = 0; i < n; i++) {
    c ^= p[i];
    for (int k = 0; k < 8; k++)
      c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
  }
  return c;
}

// Each row after the first less the one above
inline std::vector<uint8_t> png_up_filter(const std::vector<uint8_t> &raw, size_t stride) {
  std::vector<uint8_t> out(raw);
  for (size_t at = stride; at + stride <= out.size(); at += stride) {
    out[at] = 2;
    for (size_t i = 1; i < stride; i++)
      out[at + i] = (uint8_t) (raw[at + i] - raw[at - stride + i]);
  }
  return out;
}

// One fixed-Huffman block, greedy LZ77 matches
inline void png_deflate(const std::vector<uint8_t> &in, std::vector<uint8_t> &z) {
  static const uint16_t kLen[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                    31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
  static const uint8_t kLenX[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const uint16_t kDist[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                     193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
  static const uint8_t kDistX[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
  uint32_t acc = 0;
  int nb = 0;
  auto bits = [&](uint32_t v, int n) {
    acc |= v << nb;
    nb += n;
    while (nb >= 8) {
      z.push_back((uint8_t) acc);
      acc >>= 8;
      nb -= 8;
    }
  };
  // Huffman codes go most significant bit first
  auto huff = [&](uint32_t code, int len) {
    uint32_t r = 0;
    for (int i = 0; i < len; i++)
      r |= ((code >> i) & 1) << (len - 1 - i);
    bits(r, len);
  };
  auto lit = [&](int v) {
    if (v < 144)
      huff(0x30 + v, 8);
    else if (v < 256)
      huff(0x190 + v - 144, 9);
    else if (v < 280)
      huff(v - 256, 7);
    else
      huff(0xC0 + v - 280, 8);
  };
  bits(1, 1);
  bits(1, 2);
  const size_t n = in.size();
  std::vector<int> head(1 << 15, -1), prev(n, -1);
  auto hash = [&in](size_t i) { return ((in[i] << 10) ^ (in[i + 1] << 5) ^ in[i + 2]) & 0x7FFF; };
  auto insert = [&](size_t i) {
    const int h = hash(i);
    prev[i] = head[h];
    head[h] = (int) i;
  };
  size_t i = 0;
  while (i < n) {
    int best = 0, dist = 0;
    if (i + 2 < n) {
      // The 32 latest places these three bytes were
      int cand = head[hash(i)];
      for (int tries = 0; tries < 32 && cand >= 0 && (int) i - cand <= 32768 && best < 258; tries++) {
        int m = 0;
        while (m < 258 && i + m < n && in[cand + m] == in[i + m])
          m++;
        if (m > best) {
          best = m;
          dist = (int) i - cand;
        }
        cand = prev[cand];
      }
      insert(i);
    }
    if (best < 3) {
      lit(in[i++]);
      continue;
    }
    int c = 0;
    while (c < 28 && kLen[c + 1] <= best)
      c++;
    lit(257 + c);
    bits((uint32_t) (best - kLen[c]), kLenX[c]);
    int d = 0;
    while (d < 29 && kDist[d + 1] <= dist)
      d++;
    huff((uint32_t) d, 5);
    bits((uint32_t) (dist - kDist[d]), kDistX[d]);
    for (int k = 1; k < best && i + k + 2 < n; k++)
      insert(i + k);
    i += best;
  }
  lit(256);
  if (nb > 0)
    z.push_back((uint8_t) acc);
}

// Scaled RGB565, with LED gaps from scale 3
inline bool png_save(const std::string &path, const uint16_t *px, int w, int h, int scale) {
  const int W = w * scale, H = h * scale;
  std::vector<uint8_t> raw;
  raw.reserve((size_t) H * (W * 3 + 1));
  for (int y = 0; y < H; y++) {
    raw.push_back(0);
    for (int x = 0; x < W; x++) {
      const bool gap = scale >= 3 && (x % scale == scale - 1 || y % scale == scale - 1);
      const uint16_t c = gap ? 0 : px[(y / scale) * w + x / scale];
      const uint8_t r = (uint8_t) ((c >> 11) << 3), g = (uint8_t) (((c >> 5) & 63) << 2), b = (uint8_t) ((c & 31) << 3);
      raw.push_back((uint8_t) (r | r >> 5));
      raw.push_back((uint8_t) (g | g >> 6));
      raw.push_back((uint8_t) (b | b >> 5));
    }
  }
  std::vector<uint8_t> z = {0x78, 0x01};
  const std::vector<uint8_t> rows = png_up_filter(raw, (size_t) W * 3 + 1);
  png_deflate(rows, z);
  uint32_t a = 1, b = 0;
  for (uint8_t v : rows) {
    a = (a + v) % 65521;
    b = (b + a) % 65521;
  }
  const uint32_t adler = (b << 16) | a;
  for (int s = 24; s >= 0; s -= 8)
    z.push_back((uint8_t) (adler >> s));
  FILE *f = fopen(path.c_str(), "wb");
  if (f == nullptr)
    return false;
  auto be32 = [](std::vector<uint8_t> &o, uint32_t v) {
    for (int s = 24; s >= 0; s -= 8)
      o.push_back((uint8_t) (v >> s));
  };
  auto chunk = [&](const char *type, const std::vector<uint8_t> &data) {
    std::vector<uint8_t> o;
    be32(o, (uint32_t) data.size());
    std::vector<uint8_t> body(type, type + 4);
    body.insert(body.end(), data.begin(), data.end());
    o.insert(o.end(), body.begin(), body.end());
    be32(o, png_crc(body.data(), body.size()) ^ 0xFFFFFFFFu);
    fwrite(o.data(), 1, o.size(), f);
  };
  static const uint8_t kSig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
  fwrite(kSig, 1, 8, f);
  std::vector<uint8_t> ihdr;
  be32(ihdr, (uint32_t) W);
  be32(ihdr, (uint32_t) H);
  ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});
  chunk("IHDR", ihdr);
  chunk("IDAT", z);
  chunk("IEND", {});
  return fclose(f) == 0;
}
