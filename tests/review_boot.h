// Start-up and setup screens, as boot.yaml shows them
#pragma once

#include <cstdio>
#include <string>
#include <vector>

#include "boot_render.h"
#include "gif_write.h"
#include "png_write.h"
#include "setup_qr.h"

#ifdef REVIEW_QR
#include "qrcodegen.h"
#endif

namespace espn {

// lv_qrcode_update's code: byte mode, M, boosted
inline std::vector<std::vector<bool>> review_qr(const std::string &text) {
  std::vector<std::vector<bool>> out;
#ifdef REVIEW_QR
  const int v = qrcodegen_getMinFitVersion(qrcodegen_Ecc_MEDIUM, text.size());
  if (v <= 0)
    return out;
  std::vector<uint8_t> qr(qrcodegen_BUFFER_LEN_FOR_VERSION(v)), tmp(qrcodegen_BUFFER_LEN_FOR_VERSION(v));
  std::copy(text.begin(), text.end(), tmp.begin());
  if (!qrcodegen_encodeBinary(tmp.data(), text.size(), qr.data(), qrcodegen_Ecc_MEDIUM, v, v, qrcodegen_Mask_AUTO,
                              true))
    return out;
  const int n = qrcodegen_getSize(qr.data());
  // The 33 px canvas: 1 px a module
  if (n > 33)
    return out;
  out.assign(n, std::vector<bool>(n));
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++)
      out[y][x] = qrcodegen_getModule(qr.data(), x, y);
#else
  (void) text;
#endif
  return out;
}

inline bool review_qr_real() {
#ifdef REVIEW_QR
  return true;
#else
  return false;
#endif
}

// A sample panel: its name, network and address
constexpr const char *kBootApp = "gameday-2f6a70";
constexpr const char *kBootSsid = "HomeWiFi";
constexpr const char *kBootIp = "192.168.1.50";

// One boot_set_lines and boot_view call
struct BootCase {
  std::string name;
  std::string lines[4];
  bool busy{true};
  int dog{1};
  std::string qr;  // the code's text; empty none
};

// Each state's lines at this size, as boot_refresh picks them
inline std::vector<BootCase> boot_cases(int w, int h) {
  using namespace esphome::gameday;
  const bool wide = w >= 128;
  const std::string hotspot = wifi_join_qr(hotspot_ssid(kBootApp));
  const std::string page = device_page_qr(kBootIp);
  const std::string host = std::string(kBootApp) + ".local";
  const std::string h1 = host.substr(0, host.rfind('-') + 1), h2 = host.substr(host.rfind('-') + 1);
  const std::string suffix = hotspot_suffix(kBootApp);
  std::vector<BootCase> v;
  auto add = [&](const char *name, std::vector<std::string> l, bool busy, int dog, const std::string &qr) {
    BootCase c;
    c.name = name;
    for (size_t i = 0; i < 4 && i < l.size(); i++)
      c.lines[i] = l[i];
    c.busy = busy;
    c.dog = dog;
    c.qr = qr;
    v.push_back(c);
  };
  add("startup", {"Starting"}, true, 1, "");
  add("connecting", {boot_words_wide(w, h) ? "Connecting to" : "Connecting", kBootSsid}, true, 1, "");
  if (boot_words_wide(w, h))
    add("looking", {"", "Looking up scores"}, true, 1, "");
  else
    add("looking", {"", "Looking up", "scores"}, true, 1, "");
  add("joining", {"JOINING", kBootSsid}, true, 1, "");
  add("setup_starting", {"SETUP", "Starting", "hotspot"}, true, 1, "");
  // 64 px: words, then the code alone
  add("setup", {"SETUP", "Scan to", "join Wi-Fi"}, true, 2, wide ? hotspot : "");
  if (!wide)
    add("setup_qr", {"SETUP", "Scan to", "join Wi-Fi"}, true, 2, hotspot);
  add("join_wifi", {"Join Wi-Fi", kHotspotName, suffix}, true, 2, wide ? hotspot : "");
  add("unplug", {"Unplug it to", "rejoin", "saved Wi-Fi"}, true, 2, wide ? hotspot : "");
  add("cant_join", {"Can't join", kBootSsid, "scan to fix"}, true, 2, wide ? hotspot : "");
  add("wifi_lost", {"Wi-Fi", "lost", "reconnecting"}, true, 1, "");
  add("wifi_lost_fix", {"Wi-Fi", "lost", "scan to fix"}, true, 2, wide ? hotspot : "");
  // Connected: the device page's code
  if (wide)
    add("page", {"Scan to", "pick your", "team"}, false, 2, page);
  else
    add("page", {"", "", ""}, false, 2, page);
  add("page_address", {"Open", h1, h2}, false, 2, "");
  if (wide)
    add("address", {"On your phone, open", host, std::string("or ") + kBootIp, "then pick your team"}, false, 3, "");
  else
    add("address", {h1, h2, kBootIp, "pick a team"}, false, 3, "");
  add("signin", {"Wi-Fi needs", "sign-in", "use home or", "a hotspot"}, false, 3, wide ? page : "");
  if (boot_words_wide(w, h, 3))
    add("updating", {"Updating", "Keep it plugged in", "Back in a minute"}, false, 3, "");
  else
    add("updating", {"Updating", "Keep it", "plugged in"}, false, 3, "");
  return v;
}

inline Canvas boot_case_render(const BootCase &c, int w, int h, int pct, uint32_t now_ms,
                               const ReviewFonts &fonts) {
  BootShot s;
  s.w = w;
  s.h = h;
  for (int i = 0; i < 4; i++)
    s.lines[i] = c.lines[i].c_str();
  s.busy = c.busy;
  s.pct = pct;
  s.dog = c.dog;
  s.code = review_qr(c.qr);
  s.qr = !c.qr.empty();
  s.since_ms = 1;
  s.now_ms = now_ms;
  return boot_render(s, fonts);
}

// boot_anim: +3 every 60 ms, held full past 100
inline int boot_bar_pct(uint32_t ms) {
  const int v = (int) ((ms / 60) * 3 % 130);
  return v > 100 ? 100 : v;
}

// Each state at each size; 64 px turns as GIFs
inline int render_boot_views(const std::string &dir, const ReviewFonts &fonts) {
  if (!review_qr_real())
    printf("QR codes: a stand-in pattern (build with QRCODEGEN=<LVGL's qrcodegen.c> for real ones)\n");
  int n = 0;
  static const int kSizes[][2] = {{64, 64}, {128, 64}, {192, 64}, {256, 64}, {128, 128}};
  for (const auto &sz : kSizes) {
    const int w = sz[0], h = sz[1];
    for (const BootCase &c : boot_cases(w, h)) {
      // Still: the bar part way, Apollo's turn
      const Canvas cv = boot_case_render(c, w, h, 60, 1, fonts);
      char name[96];
      snprintf(name, sizeof name, "/boot_%s_%dx%d.png", c.name.c_str(), w, h);
      if (png_save(dir + name, cv.px.data(), w, h, 4)) {
        printf("%s%s\n", dir.c_str(), name);
        n++;
      }
      // One 64x64: the words' turn too
      if (w < 128 && c.busy && c.dog == 1 && c.qr.empty()) {
        const Canvas words = boot_case_render(c, w, h, 60, 1 + esphome::gameday::kDogTurnMs, fonts);
        snprintf(name, sizeof name, "/boot_%s_words_%dx%d.png", c.name.c_str(), w, h);
        if (png_save(dir + name, words.px.data(), w, h, 4)) {
          printf("%s%s\n", dir.c_str(), name);
          n++;
        }
      }
    }
    // Busy screens move: the bar, and Apollo's turns on 64
    for (const BootCase &c : boot_cases(w, h)) {
      if (!c.busy || (c.name != "startup" && c.name != "looking" && c.name != "connecting"))
        continue;
      GifWriter g;
      g.w = w;
      g.h = h;
      g.scale = 4;
      const uint32_t total = w < 128 ? 2 * esphome::gameday::kDogTurnMs : 130 / 3 * 60;
      for (uint32_t ms = 0; ms < total; ms += 60) {
        const Canvas cv = boot_case_render(c, w, h, boot_bar_pct(ms), 1 + ms, fonts);
        g.add(cv.px.data(), w, 6);
      }
      char name[96];
      snprintf(name, sizeof name, "/boot_%s_%dx%d.gif", c.name.c_str(), w, h);
      if (g.save(dir + name)) {
        printf("%s%s\n", dir.c_str(), name);
        n++;
      }
    }
  }
  // One 64x64's setup turns: words, code, name
  GifWriter g;
  g.w = g.h = 64;
  g.scale = 4;
  const std::vector<BootCase> cs = boot_cases(64, 64);
  auto find = [&cs](const char *name) {
    for (const BootCase &c : cs)
      if (c.name == name)
        return c;
    return cs[0];
  };
  const BootCase turns[3] = {find("setup"), find("setup_qr"), find("join_wifi")};
  const uint32_t lengths[3] = {5000, 8000, 5000};
  uint32_t at = 0;
  for (int k = 0; k < 3; k++)
    for (uint32_t ms = 0; ms < lengths[k]; ms += 120, at += 120) {
      const Canvas cv = boot_case_render(turns[k], 64, 64, boot_bar_pct(at), 1 + at, fonts);
      g.add(cv.px.data(), 64, 12);
    }
  if (g.save(dir + "/boot_setup_turns_64x64.gif")) {
    printf("%s/boot_setup_turns_64x64.gif\n", dir.c_str());
    n++;
  }
  return n;
}

}  // namespace espn
