// F1's and NASCAR's shared look (racing_view.h).
#include "racing_view.h"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "sky.h"

namespace espn {

using esphome::gameday::BoardFont;

namespace {

void text(AppFrame &out, int x, int y, int w, AppAlign al, uint32_t color, const std::string &s) {
  if (s.empty() || w <= 0)
    return;
  AppText t;
  t.x = (int16_t) x;
  t.y = (int16_t) y;
  t.w = (int16_t) w;
  t.font = BoardFont::S8;
  t.align = al;
  t.color = color;
  t.text = s;
  out.texts.push_back(std::move(t));
}

void fill(AppFrame &out, int x, int y, int w, int h, uint32_t color) {
  if (w > 0 && h > 0)
    out.fills.push_back(AppFill{(int16_t) x, (int16_t) y, (int16_t) w, (int16_t) h, color});
}

std::string cut(const std::string &s, int px) {
  const size_t n = px > 0 ? (size_t) px / 5 : 0;
  return s.size() <= n ? s : s.substr(0, n);
}

// The band's fill fifths of the way toward the accent
uint32_t mix_band(uint32_t fill, uint32_t accent, int fifths) {
  uint32_t out = 0;
  for (int sh = 0; sh <= 16; sh += 8) {
    const int a = (int) ((fill >> sh) & 255), b = (int) ((accent >> sh) & 255);
    out |= (uint32_t) (a + (b - a) * fifths / 5) << sh;
  }
  return out;
}

// A chequer of 2 px squares, 8 by 8
const uint8_t kFlag[] = {0x99, 0x66, 0x99, 0x66};

}  // namespace

RaceBandLook race_band_look(uint8_t state, bool race) {
  if (!race)
    return RaceBandLook{0x808080, 0x181818, 0xFFFFFF, 0xFFFFFF};
  switch (state & kTrackState) {
    case kTrackYellow:
      return RaceBandLook{0xFFD000, 0x4A3800, 0xFFD000, 0xFFD000};
    case kTrackRed:
      return RaceBandLook{0xFF3030, 0x600000, 0xFFFFFF, 0xFFFFFF};
    case kTrackDone:
      return RaceBandLook{0xFFFFFF, 0x181818, 0xFFFFFF, 0xA0A0A0};
    default:
      return RaceBandLook{0x30E050, 0x06280E, 0xFFFFFF, 0x30E050};
  }
}

void race_band(AppFrame &out, int w, const std::string &title, const std::string &status, uint8_t state, bool race,
               int lap, int laps) {
  const RaceBandLook look = race_band_look(state, race);
  const int st = state & kTrackState;
  const bool done = race && st == kTrackDone, flag = race && (st == kTrackYellow || st == kTrackRed);
  const int aw = done ? 8 : flag ? 6 : 2;
  fill(out, 0, 0, w, 8, look.fill);
  // The laps run: the band lit that far; green brighter
  if (race && !done && laps > 0 && lap > 0)
    fill(out, aw, 0, (w - aw) * (lap < laps ? lap : laps) / laps, 8,
         mix_band(look.fill, look.accent, st == kTrackGreen ? 2 : 1));
  if (done) {
    AppArt a;
    a.w = 4;
    a.h = 4;
    a.scale = 2;
    a.bits = kFlag;
    a.ink[0] = 0xFFFFFF;
    a.ink[1] = 0x202020;
    out.art.push_back(a);
  } else {
    fill(out, 0, 0, aw, 8, look.accent);
  }
  const int left = aw + 2;
  const std::string s = cut(status, w - 1 - left);
  const int sw = (int) s.size() * 5;
  text(out, w - 1 - sw, 0, sw, AppAlign::LEFT, look.status, s);
  if (w >= 128) {
    const int room = w - 1 - sw - 5 - left;
    text(out, left, 0, room, AppAlign::LEFT, look.title, cut(title, room));
  }
}

void race_rows(AppFrame &out, const std::vector<RaceLine> &rows, int x, int y0, int pitch, int w, bool narrow) {
  for (size_t i = 0; i < rows.size(); i++) {
    const RaceLine &r = rows[i];
    const int y = y0 + pitch * (int) i;
    if (narrow) {
      if (r.bar != 0)
        fill(out, x, y + 1, 2, 7, r.bar);
      // The place 2 px clear of the name
      text(out, x + 2, y, 10, AppAlign::RIGHT, 0xA0A0A0, r.pos);
      std::string v = cut(r.value, w - 19);
      // A whole name before the value beside it
      if ((int) r.name.size() * 5 > w - 19 - (int) v.size() * 5 && (int) r.name.size() * 5 <= w - 15)
        v.clear();
      const int vw = (int) v.size() * 5;
      text(out, x + w - 1 - vw, y, vw, AppAlign::LEFT, r.value_color, v);
      const int nw = w - 15 - (vw > 0 ? vw + 4 : 0);
      text(out, x + 14, y, nw, AppAlign::LEFT, r.name_color, cut(r.name, nw));
      continue;
    }
    if (r.bar != 0)
      fill(out, x + 1, y + 1, 2, 7, r.bar);
    text(out, x + 4, y, 10, AppAlign::RIGHT, 0xA0A0A0, r.pos);
    text(out, x + 17, y, 55, AppAlign::LEFT, r.name_color, cut(r.name, 55));
    text(out, x + 74, y, 15, AppAlign::RIGHT, r.value_color, cut(r.value, 15));
    text(out, x + 94, y, 32, AppAlign::RIGHT, r.detail_color, cut(r.detail, 32));
  }
}

RaceLayout race_layout(int w, int h, bool scene, bool /*f1*/) {
  RaceLayout l;
  const bool tall = esphome::gameday::tall_board(w, h);
  if (w < 128)
    return l;
  l.narrow = false;
  l.rows_w = 128;
  if (tall) {
    if (scene) {
      l.scene = AppBox{0, 10, 128, 48};
      l.rows_y = 59;
      l.rows = 7;
    } else {
      l.rows_y = 11;
      l.pitch = 10;
      l.rows = 10;
    }
    return l;
  }
  if (w < 192) {
    if (scene) {
      l.scene = AppBox{0, 10, 58, 45};
      l.rows_x = 61;
      l.rows_w = (int16_t) (w - 61);
      l.narrow = true;
    }
    return l;
  }
  if (!scene)
    return l;
  // 256 wide: the track inside the last panel
  if (w >= 256) {
    l.scene = AppBox{(int16_t) (w - 64), 10, 64, 45};
    l.bars_x = 131;
  } else {
    l.scene = AppBox{130, 10, (int16_t) std::min(w - 130, 128), 45};
  }
  return l;
}

void race_gap_bars(AppFrame &out, const RaceLayout &L, const int32_t *cs, const uint32_t *colors, size_t n) {
  int32_t worst = 0;
  for (size_t i = 0; i < n; i++)
    worst = std::max(worst, cs[i]);
  if (L.bars_x <= 0 || worst <= 0)
    return;
  for (size_t i = 0; i < n; i++) {
    const int y = L.rows_y + L.pitch * (int) i + 2;
    fill(out, L.bars_x, y, 58, 5, 0x141418);
    if (cs[i] > 0)
      fill(out, L.bars_x, y, (int) std::max<int64_t>(1, (int64_t) cs[i] * 58 / worst), 5, colors[i]);
  }
}

size_t nascar_badge_url(const char *key, uint8_t, uint8_t k, char *out, size_t n) {
  if (key == nullptr || key[0] == '\0' || k > 0)
    return 0;
  for (const char *c = key; *c; c++)
    if (*c < '0' || *c > '9')
      return 0;
  const int len = snprintf(out, n, "https://cf.nascar.com/data/images/carbadges/1/%s.png", key);
  return len > 0 && (size_t) len < n ? (size_t) len : 0;
}

void race_logo(AppFrame &out, int x, int y, int px, AppIconUrl url, const char *key, uint8_t kind, BoardFont f,
               uint32_t color, const std::string &alt) {
  if (url == nullptr || key == nullptr || key[0] == '\0' || px < 8 || px > 32)
    return;
  AppIcon ic;
  ic.x = (int16_t) x;
  ic.y = (int16_t) y;
  ic.px = (uint8_t) px;
  ic.kind = kind;
  strncpy(ic.key, key, sizeof ic.key - 1);
  ic.url = url;
  if (!alt.empty()) {
    const int rows = esphome::gameday::font_rows(f);
    const int tw = std::max(px, (int) alt.size() * esphome::gameday::font_px(f));
    AppText t;
    t.x = (int16_t) (x + (px - tw) / 2);
    t.y = (int16_t) (y + (px - rows + 1) / 2);
    t.w = (int16_t) tw;
    t.font = f;
    t.align = AppAlign::CENTER;
    t.color = color;
    t.text = alt;
    ic.alt = (int8_t) out.texts.size();
    out.texts.push_back(std::move(t));
  }
  out.icons.push_back(ic);
}

bool race_track_turn(int64_t now) { return (now < 0 ? 0 : now) % 20 >= 14; }

uint32_t race_turn_left(int64_t now) {
  const int t = (int) ((now < 0 ? 0 : now) % 20);
  return (uint32_t) (t < 14 ? 14 - t : 20 - t);
}

void race_sky(AppSky &k, AppBox box, uint8_t track, uint8_t race, const uint32_t *colors, const uint8_t *gaps, int cars,
              uint16_t follow, const char *seed, int64_t now) {
  k = AppSky{};
  if (box.w <= 0 || box.h <= 0)
    return;
  k.x = box.x;
  k.y = box.y;
  k.w = (uint8_t) box.w;
  k.h = (uint8_t) box.h;
  int32_t lat = INT32_MIN, lon = 0;
  if (!app_home(app_slots(), lat, lon))
    lat = INT32_MIN;
  sky_fill(k, seed, lat, lon, now);
  k.scene = kSkyTrack;
  k.track = track;
  k.race = race;
  k.cars = (uint8_t) (cars < kTrackCars ? (cars < 0 ? 0 : cars) : kTrackCars);
  for (int i = 0; i < k.cars; i++) {
    k.car[i] = rgb565(colors[i]);
    k.gap[i] = gaps != nullptr ? gaps[i] : 0;
  }
  k.follow = follow;
}

int32_t race_gap_cs(const char *gap) {
  if (gap == nullptr || gap[0] != '+')
    return -1;
  const char *p = gap + 1;
  // Six digits a part at most: no overflow
  int32_t a = 0, b = -1;
  int digits = 0;
  for (; *p >= '0' && *p <= '9'; p++, digits++)
    if (digits < 6)
      a = a * 10 + (*p - '0');
  if (*p == ':') {
    b = 0;
    for (int k = 0; *++p >= '0' && *p <= '9'; k++)
      if (k < 6)
        b = b * 10 + (*p - '0');
  }
  if (digits == 0)
    return -1;
  const int64_t sec = b >= 0 ? (int64_t) a * 60 + b : a;
  int32_t cs = 0;
  if (*p == '.') {
    int k = 0;
    for (p++; *p >= '0' && *p <= '9' && k < 2; p++, k++)
      cs = cs * 10 + (*p - '0');
    if (k == 1)
      cs *= 10;
  }
  const int64_t v = sec * 100 + cs;
  return v > INT32_MAX / 2 ? INT32_MAX / 2 : (int32_t) v;
}

uint32_t nascar_make_color(uint8_t make) {
  static const uint32_t kMake[4] = {0xA0A0A0, 0xE8B020, 0x3A8CFF, 0xF03030};
  return kMake[make < 4 ? make : 0];
}

uint8_t nascar_make_of(const std::string &m) {
  if (m.compare(0, 5, "Chevr") == 0)
    return 1;
  if (m.compare(0, 4, "Ford") == 0)
    return 2;
  if (m.compare(0, 6, "Toyota") == 0)
    return 3;
  return 0;
}

}  // namespace espn
