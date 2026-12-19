// Animated GIF writer for the review images
#pragma once
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

struct GifWriter {
  FILE *f{nullptr};
  int w{0}, h{0}, scale{1};
  std::vector<uint16_t> pal;  // RGB565 entries, global table
  std::vector<std::vector<uint8_t>> frames;
  std::vector<int> delays_cs;

  std::vector<int16_t> memo;  // a colour's index, -1 unseen
  int index_of(uint16_t c) {
    if (memo.empty())
      memo.assign(65536, -1);
    if (memo[c] >= 0)
      return memo[c];
    memo[c] = (int16_t) find(c);
    return memo[c];
  }
  int find(uint16_t c) {
    for (size_t i = 0; i < pal.size(); i++)
      if (pal[i] == c) return (int) i;
    if (pal.size() >= 256) {
      // Table full: the nearest entry
      int best = 0, bd = 1 << 30;
      for (size_t i = 0; i < pal.size(); i++) {
        const int dr = (pal[i] >> 11) - (c >> 11), dg = ((pal[i] >> 5) & 63) - ((c >> 5) & 63), db = (pal[i] & 31) - (c & 31);
        const int d = 4 * dr * dr + dg * dg + 4 * db * db;
        if (d < bd) bd = d, best = (int) i;
      }
      return best;
    }
    pal.push_back(c);
    return (int) pal.size() - 1;
  }
  void add(const uint16_t *px, int stride_px, int delay_cs) {
    std::vector<uint8_t> idx((size_t) w * scale * h * scale);
    for (int y = 0; y < h * scale; y++)
      for (int x = 0; x < w * scale; x++) {
        // LED look: a dark gap between dots
        const bool gap = scale >= 3 && (x % scale == scale - 1 || y % scale == scale - 1);
        idx[(size_t) y * w * scale + x] = (uint8_t) index_of(gap ? 0 : px[(y / scale) * stride_px + x / scale]);
      }
    frames.push_back(std::move(idx));
    delays_cs.push_back(delay_cs);
  }
  static void put16(std::vector<uint8_t> &o, int v) { o.push_back(v & 255); o.push_back(v >> 8); }
  // Plain LZW, codes up to 12 bits
  static void lzw(std::vector<uint8_t> &o, const std::vector<uint8_t> &in, int min_bits) {
    const int clear = 1 << min_bits, eoi = clear + 1;
    std::map<std::pair<int, int>, int> dict;
    int next = eoi + 1, bits = min_bits + 1;
    uint32_t acc = 0; int nacc = 0;
    std::vector<uint8_t> bytes;
    auto emit = [&](int code) {
      acc |= (uint32_t) code << nacc; nacc += bits;
      while (nacc >= 8) { bytes.push_back(acc & 255); acc >>= 8; nacc -= 8; }
    };
    emit(clear);
    int cur = in.empty() ? -1 : in[0];
    for (size_t i = 1; i < in.size(); i++) {
      auto key = std::make_pair(cur, (int) in[i]);
      auto it = dict.find(key);
      if (it != dict.end()) { cur = it->second; continue; }
      emit(cur);
      if (next < 4096) { dict[key] = next++; if (next > (1 << bits) && bits < 12) bits++; }
      else { emit(clear); dict.clear(); next = eoi + 1; bits = min_bits + 1; }
      cur = in[i];
    }
    if (cur >= 0) emit(cur);
    emit(eoi);
    if (nacc) bytes.push_back(acc & 255);
    o.push_back((uint8_t) min_bits);
    for (size_t i = 0; i < bytes.size(); i += 255) {
      size_t n = std::min<size_t>(255, bytes.size() - i);
      o.push_back((uint8_t) n);
      o.insert(o.end(), bytes.begin() + i, bytes.begin() + i + n);
    }
    o.push_back(0);
  }
  // A still frame's time goes to the one before
  void merge_repeats() {
    size_t keep = 0;
    for (size_t k = 1; k < frames.size(); k++) {
      if (frames[k] == frames[keep]) {
        delays_cs[keep] += delays_cs[k];
        continue;
      }
      keep++;
      if (keep != k) {
        frames[keep] = std::move(frames[k]);
        delays_cs[keep] = delays_cs[k];
      }
    }
    if (!frames.empty()) {
      frames.resize(keep + 1);
      delays_cs.resize(keep + 1);
    }
  }
  bool save(const std::string &path) {
    merge_repeats();
    std::vector<uint8_t> o = {'G', 'I', 'F', '8', '9', 'a'};
    const int W = w * scale, H = h * scale;
    put16(o, W); put16(o, H);
    // One spare entry marks unchanged pixels
    const int clear_ix = pal.size() < 256 ? (int) pal.size() : -1;
    const int entries = (int) pal.size() + (clear_ix >= 0 ? 1 : 0);
    int bits = 1; while ((1 << bits) < entries) bits++;
    o.push_back(0xF0 | (bits - 1)); o.push_back(0); o.push_back(0);
    for (int i = 0; i < (1 << bits); i++) {
      uint16_t c = i < (int) pal.size() ? pal[i] : 0;
      o.push_back((uint8_t) (((c >> 11) & 31) * 255 / 31));
      o.push_back((uint8_t) (((c >> 5) & 63) * 255 / 63));
      o.push_back((uint8_t) ((c & 31) * 255 / 31));
    }
    const uint8_t loop[] = {0x21, 0xFF, 11, 'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E', '2', '.', '0', 3, 1, 0, 0, 0};
    o.insert(o.end(), loop, loop + sizeof(loop));
    for (size_t k = 0; k < frames.size(); k++) {
      // Only the box that changed, kept pixels see-through
      int x0 = 0, y0 = 0, x1 = W, y1 = H;
      const std::vector<uint8_t> *prev = k > 0 ? &frames[k - 1] : nullptr;
      if (prev != nullptr) {
        x0 = W, y0 = H, x1 = 0, y1 = 0;
        for (int y = 0; y < H; y++)
          for (int x = 0; x < W; x++)
            if (frames[k][(size_t) y * W + x] != (*prev)[(size_t) y * W + x]) {
              x0 = std::min(x0, x); x1 = std::max(x1, x + 1);
              y0 = std::min(y0, y); y1 = std::max(y1, y + 1);
            }
      }
      const bool see = prev != nullptr && clear_ix >= 0;
      const uint8_t gce[] = {0x21, 0xF9, 4, (uint8_t) (0x04 | (see ? 1 : 0)), (uint8_t) (delays_cs[k] & 255),
                             (uint8_t) (delays_cs[k] >> 8), (uint8_t) (see ? clear_ix : 0), 0};
      o.insert(o.end(), gce, gce + sizeof(gce));
      o.push_back(0x2C); put16(o, x0); put16(o, y0); put16(o, x1 - x0); put16(o, y1 - y0); o.push_back(0);
      std::vector<uint8_t> box;
      box.reserve((size_t) (x1 - x0) * (y1 - y0));
      for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
          const uint8_t v = frames[k][(size_t) y * W + x];
          box.push_back(see && v == (*prev)[(size_t) y * W + x] ? (uint8_t) clear_ix : v);
        }
      lzw(o, box, std::max(2, bits));
    }
    o.push_back(0x3B);
    FILE *fp = fopen(path.c_str(), "wb");
    if (!fp) return false;
    fwrite(o.data(), 1, o.size(), fp);
    fclose(fp);
    return true;
  }
};
