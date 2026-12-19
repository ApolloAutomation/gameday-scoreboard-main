// LogoCache's decode on the host, through pngle itself
#pragma once

#include <cstdint>
#include <vector>

#include <pngle.h>

#include "logo_decode.h"
#include "logo_icon.h"

namespace espn {

struct HostPng {
  LogoCanvas canvas;
  std::vector<uint8_t> px;
};

inline void host_png_init(pngle_t *p, uint32_t w, uint32_t h) {
  auto *j = static_cast<HostPng *>(pngle_get_user_data(p));
  if (!logo_size_ok(w, h))
    return;
  int fw = 0, fh = 0;
  logo_fit(w, h, 32, fw, fh);
  j->px.assign(logo_icon_bytes(fw, fh), 0);
  j->canvas = LogoCanvas{j->px.data(), w, h, fw, fh};
}

inline void host_png_draw(pngle_t *p, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t rgba[4]) {
  static_cast<HostPng *>(pngle_get_user_data(p))->canvas.paint(x, y, w, h, rgba);
}

// LogoCache::decode_ without mark; bold as for F1 marks
inline bool host_logo(const std::vector<uint8_t> &body, int icon, std::vector<uint8_t> &out, int &w, int &h,
                      bool bold = false) {
  pngle_t *p = pngle_new();
  HostPng j;
  pngle_set_user_data(p, &j);
  pngle_set_init_callback(p, host_png_init);
  pngle_set_draw_callback(p, host_png_draw);
  const bool ok = pngle_feed(p, body.data(), body.size()) == (int) body.size();
  pngle_destroy(p);
  if (!ok || j.canvas.px == nullptr)
    return false;
  w = j.canvas.fw;
  h = j.canvas.fh;
  if (icon <= 0) {
    out = j.px;
    return true;
  }
  const int side = w > h ? w : h;
  std::vector<uint8_t> square(logo_icon_bytes(side, side));
  logo_icon_square(j.px.data(), w, h, square.data());
  out = logo_icon_shrink(square.data(), side, side, icon);
  logo_icon_lift(out.data(), icon, icon, false);
  if (bold)
    logo_icon_bold(out.data(), icon);
  w = h = icon;
  return true;
}

}  // namespace espn
