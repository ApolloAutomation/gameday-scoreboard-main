// Start-up and setup screens, as boot.yaml shows them
#pragma once

#include <cstdio>
#include <string>
#include <vector>

#include "boot_render.h"
#include "gif_write.h"
#include "png_write.h"
#include "setup_qr.h"

namespace espn {

// A sample panel: its name, network and address
constexpr const char *kBootApp = "gameday-2f6a70";
constexpr const char *kBootSsid = "HomeWiFi";
constexpr const char *kBootIp = "192.168.1.50";
constexpr const char *kBootIpLong = "255.255.255.255";

// One boot_set_lines and boot_view call
struct BootCase {
  std::string name;
  std::string lines[4];
  bool busy{true};
  int dog{1};
  int card{-1};    // boot_view's card; -1 the code alone
  std::string ip;  // what the code opens; empty none
};

// Each state's lines at this size, as boot_refresh picks them
inline std::vector<BootCase> boot_cases(int w, int h) {
  using namespace esphome::gameday;
  const bool wide = w >= 128;
  const std::string suffix = hotspot_suffix(kBootApp);
  std::vector<BootCase> v;
  auto add = [&](const char *name, std::vector<std::string> l, bool busy, int dog, int card, const std::string &ip) {
    BootCase c;
    c.name = name;
    for (size_t i = 0; i < 4 && i < l.size(); i++)
      c.lines[i] = l[i];
    c.busy = busy;
    c.dog = dog;
    c.card = card;
    c.ip = ip;
    v.push_back(c);
  };
  // boot_card: the lines beside the code, none on one 64x64
  auto card = [&](const char *name, CardKind k, const std::string &ip) {
    std::vector<std::string> l;
    if (wide) {
      const int cw = boot_boxes(w, h, true, boot_dog_wanted(w, h, 2, true, 1, 1)).cw;
      const CardWide c = card_wide(k, suffix, ip, kBootApp, (cw - 4) / 5);
      l.assign(c.l, c.l + 4);
    }
    add(name, l, false, 2, (int) k, ip);
  };
  add("startup", {"Starting"}, true, 1, -1, "");
  add("connecting", {boot_words_wide(w, h) ? "Connecting to" : "Connecting", kBootSsid}, true, 1, -1, "");
  if (boot_words_wide(w, h))
    add("looking", {"", "Looking up scores"}, true, 1, -1, "");
  else
    add("looking", {"", "Looking up", "scores"}, true, 1, -1, "");
  add("joining", {"JOINING", kBootSsid}, true, 1, -1, "");
  add("setup_starting", {"SETUP", "Starting", "hotspot"}, true, 1, -1, "");
  card("setup", CardKind::SETUP, kHotspotIp);
  // After Reset Wi-Fi: wider panels keep the code
  add("unplug", {"Unplug it to", "rejoin", "saved Wi-Fi"}, true, 2, -1, kHotspotIp);
  card("cant_join", CardKind::CANT_JOIN, kHotspotIp);
  add("cant_join_retry", {"Can't join", kBootSsid, "retrying"}, true, 1, -1, "");
  add("wifi_lost", {"Wi-Fi", "lost", "reconnecting"}, true, 1, -1, "");
  card("wifi_lost_fix", CardKind::LOST, kHotspotIp);
  card("connected", CardKind::CONTROL, kBootIp);
  card("connected_new", CardKind::SET_UP, kBootIp);
  card("connected_longest", CardKind::CONTROL, kBootIpLong);
  // The boot button: the same card
  card("address", CardKind::CONTROL, kBootIp);
  card("signin", CardKind::SIGN_IN, kBootIp);
  if (boot_words_wide(w, h, 3))
    add("updating", {"Updating", "Keep it plugged in", "Back in a minute"}, false, 3, -1, "");
  else
    add("updating", {"Updating", "Keep it", "plugged in"}, false, 3, -1, "");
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
  s.card = c.card;
  s.ip = c.ip;
  s.app = kBootApp;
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
      if (w < 128 && c.busy && c.dog == 1 && c.card < 0) {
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
  // One 64x64 after Reset Wi-Fi: the card, then unplug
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
  const BootCase turns[2] = {find("setup"), find("unplug")};
  const uint32_t lengths[2] = {13000, 5000};
  uint32_t at = 0;
  for (int k = 0; k < 2; k++)
    for (uint32_t ms = 0; ms < lengths[k]; ms += 120, at += 120) {
      const Canvas cv = boot_case_render(turns[k], 64, 64, boot_bar_pct(at), 1 + at, fonts);
      g.add(cv.px.data(), 64, 12);
    }
  if (g.save(dir + "/boot_unplug_turns_64x64.gif")) {
    printf("%s/boot_unplug_turns_64x64.gif\n", dir.c_str());
    n++;
  }
  return n;
}

}  // namespace espn
