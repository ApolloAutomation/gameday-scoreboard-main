// Golf's and NASCAR's displays: reads, picks, rotation and cards.
// One file: shared template copies stay single.
#include "app_board.h"
#include "app_golf.h"
#include "app_nascar.h"

#include <climits>
#include <cstdio>
#include <cstring>

#include "app_f1.h"
#include "board_layout.h"
#include "play_anim.h"
#include "racing_view.h"
#include "sky.h"

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("Os")
#endif

namespace espn {

using esphome::gameday::BoardFont;
using esphome::gameday::font_desc_bottom;
using esphome::gameday::font_px;
using esphome::gameday::font_rows;
using esphome::gameday::tall_board;

static const uint32_t kWhite = 0xFFFFFF;
static const uint32_t kGray = 0xA0A0A0;
static const uint32_t kGold = 0xFFD000;
static const int64_t kHour = 3600;
static const int64_t kNever = INT64_MAX;
static const int64_t kDay = 24 * 3600;

const char *lb_card_key(LbCard c) {
  static const char *const kKeys[] = {"live", "follow", "next", "final", "last"};
  return kKeys[(int) c];
}

const char *lb_phase_key(GolfPhase p) {
  static const char *const kKeys[] = {"pre", "live", "break", "final", "off"};
  return kKeys[(int) p];
}

static size_t glyphs(const std::string &s) {
  size_t n = 0;
  for (char c : s)
    if (((unsigned char) c & 0xC0) != 0x80)
      n++;
  return n;
}

// ---- picks -------------------------------------------------------------------

static bool read_id(const std::string &s, uint32_t &id) {
  if (s.empty() || s.size() > 10 || s[0] == '0' || s.find_first_not_of("0123456789") != std::string::npos)
    return false;
  const unsigned long long n = strtoull(s.c_str(), nullptr, 10);
  if (n > 0xFFFFFFFFull)
    return false;
  id = (uint32_t) n;
  return true;
}

// Folded to plain characters, the edges' spaces dropped.
static std::string clean_name(const std::string &s) {
  std::string out;
  for (char c : ascii_fold(s))
    if ((unsigned char) c >= 0x20 && (unsigned char) c < 0x7F)
      out += c;
  const size_t a = out.find_first_not_of(' ');
  if (a == std::string::npos)
    return "";
  out = out.substr(a, out.find_last_not_of(' ') - a + 1);
  return out.substr(0, sizeof(FollowPick::name) - 1);
}

bool board_prefs_clean(BoardPrefs &p) {
  if (p.ver != 1) {
    p = BoardPrefs{};
    return false;
  }
  if (p.tour > 1)
    p.tour = 0;
  if (p.anim_off > 1)
    p.anim_off = 0;
  FollowPick keep[kFollowMax]{};
  size_t n = 0;
  for (FollowPick &f : p.follow) {
    f.num[sizeof(f.num) - 1] = '\0';
    f.name[sizeof(f.name) - 1] = '\0';
    bool dup = false;
    for (size_t i = 0; i < n; i++)
      dup = dup || keep[i].id == f.id;
    if (f.id != 0 && !dup)
      keep[n++] = f;
  }
  for (size_t i = 0; i < kFollowMax; i++)
    p.follow[i] = keep[i];
  return true;
}

size_t board_follow_count(const BoardPrefs &p) {
  size_t n = 0;
  for (const FollowPick &f : p.follow)
    n += f.id != 0 ? 1 : 0;
  return n;
}

AppSet board_follow(BoardPrefs &p, const std::string &value, const FieldName *field, size_t n) {
  const size_t colon = value.find(':');
  uint32_t id = 0;
  if (!read_id(value.substr(0, colon), id))
    return AppSet::REFUSED;
  std::string name = colon == std::string::npos ? std::string() : clean_name(value.substr(colon + 1));
  const FieldName *known = nullptr;
  for (size_t i = 0; i < n; i++)
    if (field[i].id == id)
      known = &field[i];
  FollowPick *slot = nullptr;
  for (FollowPick &f : p.follow)
    if (f.id == id)
      slot = &f;
  if (name.empty())
    name = known != nullptr ? std::string(known->name) : slot != nullptr ? std::string(slot->name) : "";
  if (name.empty())
    return AppSet::REFUSED;  // nothing to call them
  for (FollowPick &f : p.follow)
    if (slot == nullptr && f.id == 0)
      slot = &f;
  if (slot == nullptr)
    return AppSet::REFUSED;  // four followed already
  FollowPick f{};
  f.id = id;
  GolfRow::put(f.name, sizeof(f.name), name);
  GolfRow::put(f.num, sizeof(f.num), known != nullptr ? std::string(known->num) : std::string(slot->num));
  if (slot->id == id && memcmp(&f, slot, sizeof(f)) == 0)
    return AppSet::SAME;
  *slot = f;
  return AppSet::CHANGED;
}

AppSet board_unfollow(BoardPrefs &p, const std::string &value) {
  uint32_t id = 0;
  if (!read_id(value, id))
    return AppSet::REFUSED;
  for (size_t i = 0; i < kFollowMax; i++) {
    if (p.follow[i].id != id)
      continue;
    for (size_t j = i; j + 1 < kFollowMax; j++)
      p.follow[j] = p.follow[j + 1];
    p.follow[kFollowMax - 1] = FollowPick{};
    return AppSet::CHANGED;
  }
  return AppSet::SAME;
}

// ---- cards -------------------------------------------------------------------

__attribute__((noinline)) static void put_text(AppFrame &out, int x, int y, int w, BoardFont f, AppAlign al,
                                               uint32_t color, const std::string &s) {
  if (s.empty() || w <= 0)
    return;
  AppText t;
  t.x = (int16_t) x;
  t.y = (int16_t) y;
  t.w = (int16_t) w;
  t.font = f;
  t.align = al;
  t.color = color;
  t.text = s;
  out.texts.push_back(std::move(t));
}

// Whole words over two lines of chars.
static void two_lines(const std::string &s, size_t chars, std::string &a, std::string &b) {
  a = detail::whole_words(s, chars);
  size_t at = a.size();
  while (at < s.size() && s[at] == ' ')
    at++;
  b = at < s.size() ? detail::whole_words(s.substr(at), chars) : std::string();
}

static int bottom_limit(int h) { return (h >= 128 ? 128 : 64) - 8; }

void lb_next_frame(const LbNext &n, int w, int h, AppFrame &out) {
  const bool tall = tall_board(w, h), wide = w >= 128;
  const int limit = bottom_limit(h);
  put_text(out, 2, 0, 24, BoardFont::S8, AppAlign::LEFT, kGray, "NEXT");
  if (!tall) {
    const std::string count = f1_fit(n.count, (size_t) (w - 24) / 5);
    const int cw = (int) glyphs(count) * 5;
    put_text(out, w - 2 - cw, 0, cw, BoardFont::S8, AppAlign::LEFT, n.count_color, count);
  }
  const BoardFont nf = tall ? BoardFont::S16 : wide ? BoardFont::S12 : BoardFont::S8;
  std::string a, b;
  two_lines(n.name, (size_t) (w - 4) / font_px(nf), a, b);
  int y = tall ? 12 : 9;
  for (const std::string *s : {&a, &b})
    if (!s->empty()) {
      put_text(out, 2, y, w - 4, nf, AppAlign::LEFT, kWhite, *s);
      y += font_rows(nf);
    }
  y += 1;
  const BoardFont sf = tall ? BoardFont::S12 : BoardFont::S8;
  if (!n.when.empty()) {
    put_text(out, 2, y, w - 4, sf, AppAlign::LEFT, kWhite, f1_fit(n.when, (size_t) (w - 4) / font_px(sf)));
    y += font_rows(sf);
  }
  if (tall && !n.count.empty()) {
    put_text(out, 2, y + 2, w - 4, BoardFont::S16, AppAlign::LEFT, n.count_color, f1_fit(n.count, (size_t) (w - 4) / 8));
    y += 20;
  }
  // The course, then its town
  std::string v1 = n.venue, v2;
  const size_t dash = n.venue.find(" - ");
  if (dash != std::string::npos) {
    v1 = n.venue.substr(0, dash);
    v2 = n.venue.substr(dash + 3);
  }
  for (const std::string *v : {&v1, &v2}) {
    if (v->empty() || y + font_desc_bottom(BoardFont::S8) >= limit)
      continue;
    put_text(out, 2, y, w - 4, BoardFont::S8, AppAlign::LEFT, kGray, detail::whole_words(*v, (size_t) (w - 4) / 5));
    y += 8;
  }
}

// A checkered strip: 8 by 2 squares, 4 px each.
static const uint8_t kChecker[] = {0x99, 0x99, 0x66, 0x66};

// NASCAR's winner: the number's badge, then places with makers
static void race_win_frame(const LbWin &x, const char *head, bool checker, int w, int h, AppFrame &out) {
  const bool tall = tall_board(w, h), wide = w >= 128, split = wide && !tall && w >= 192;
  const int hw = (int) strlen(head) * 5;
  put_text(out, 2, 0, hw, BoardFont::S8, AppAlign::LEFT, kGold, head);
  if (wide) {
    const int ew = w - hw - 8;
    put_text(out, hw + 6, 0, ew, BoardFont::S8, AppAlign::RIGHT, kGray, detail::whole_words(x.event, (size_t) ew / 5));
  }
  const uint32_t make = nascar_make_color(x.make);
  const int side = tall ? 32 : wide ? 26 : 18, by = tall ? 12 : wide ? 10 : 9;
  race_logo(out, 1, by, side, nascar_badge_url, x.num, 0, side >= 26 ? BoardFont::S12 : BoardFont::S8, make,
            "#" + std::string(x.num));
  // The maker's color under the badge, where there's room
  if (tall)
    out.fills.push_back(AppFill{1, (int16_t) (by + side + 1), (int16_t) side, 1, make});
  std::string winner = x.winner;
  for (char &c : winner)
    c = (char) toupper((unsigned char) c);
  const int nx = side + (wide ? 5 : 3), lw = (split ? w / 2 : w) - nx - 1;
  const BoardFont big = !wide ? BoardFont::S8 : (int) glyphs(winner) * 8 <= lw ? BoardFont::S16 : BoardFont::S12;
  put_text(out, nx, by, lw, big, AppAlign::LEFT, kGold, f1_fit(winner, (size_t) lw / font_px(big)));
  // The line without its number: the badge shows it
  std::string line = x.line;
  const std::string tag = "#" + std::string(x.num);
  if (line.compare(0, tag.size(), tag) == 0) {
    line.erase(0, tag.size());
    while (!line.empty() && (line[0] == ',' || line[0] == ' '))
      line.erase(0, 1);
    if (!line.empty())
      line[0] = (char) toupper((unsigned char) line[0]);
  }
  const int ly = tall ? 30 : wide ? 26 : 18;
  put_text(out, nx, ly, lw, BoardFont::S8, AppAlign::LEFT, kGray, f1_fit(line, (size_t) lw / 5));
  // Places after: beside on wide panels, else under
  const int tx = split ? w / 2 + 2 : 2, tw = (split ? w / 2 : w) - 4;
  const int y0 = split ? 10 : tall ? 48 : wide ? 38 : 29, pitch = tall ? 12 : 9;
  const int rows = split ? 4 : tall ? 4 : wide ? 2 : 3;
  const BoardFont tf = tall ? BoardFont::S12 : BoardFont::S8;
  const size_t chars = (size_t) (tw - 4) / font_px(tf);
  for (int i = 0; i < x.n_top && i < rows; i++) {
    const int y = y0 + pitch * i;
    out.fills.push_back(AppFill{(int16_t) tx, (int16_t) (y + 1), 2, (int16_t) (font_rows(tf) - 1),
                                nascar_make_color(x.top_make[i])});
    // The whole name before the number
    const bool both = glyphs(x.top_l[i]) + 1 + glyphs(x.top_r[i]) <= chars;
    put_text(out, tx + 4, y, tw - 4, tf, AppAlign::LEFT, kWhite, f1_cell(x.top_l[i], both ? x.top_r[i] : "", chars));
  }
  if (checker && (split || tall)) {
    AppArt a;
    a.x = 2;
    a.y = (int16_t) (tall ? 100 : 44);
    a.w = 8;
    a.h = 2;
    a.scale = 4;
    a.bits = kChecker;
    a.ink[0] = kWhite;
    a.ink[1] = 0x202020;
    out.art.push_back(a);
  }
}

void lb_win_frame(const LbWin &x, const char *head, bool checker, int w, int h, AppFrame &out) {
  if (x.num[0] != '\0') {
    race_win_frame(x, head, checker, w, h, out);
    return;
  }
  const bool tall = tall_board(w, h), wide = w >= 128;
  const int hw = (int) strlen(head) * 5;
  put_text(out, 2, 0, hw, BoardFont::S8, AppAlign::LEFT, kGold, head);
  if (wide) {
    const int ew = w - hw - 8;
    put_text(out, hw + 6, 0, ew, BoardFont::S8, AppAlign::RIGHT, kGray, detail::whole_words(x.event, (size_t) ew / 5));
  }
  std::string winner = x.winner;
  for (char &c : winner)
    c = (char) toupper((unsigned char) c);
  auto art = [&out](int ax, int ay) {
    AppArt a;
    a.x = (int16_t) ax;
    a.y = (int16_t) ay;
    a.w = 8;
    a.h = 2;
    a.scale = 4;
    a.bits = kChecker;
    a.ink[0] = kWhite;
    a.ink[1] = 0x202020;
    out.art.push_back(a);
  };
  auto tops = [&](int x0, int y0, int pitch, int tw, BoardFont f) {
    const size_t chars = (size_t) tw / font_px(f);
    for (uint8_t i = 0; i < x.n_top && i < 4; i++)
      put_text(out, x0, y0 + pitch * i, tw, f, AppAlign::LEFT, kWhite, f1_cell(x.top_l[i], x.top_r[i], chars));
  };
  if (tall) {
    put_text(out, 2, 12, w - 4, BoardFont::S16, AppAlign::LEFT, kGold, f1_fit(winner, (size_t) (w - 4) / 8));
    put_text(out, 2, 30, w - 4, BoardFont::S12, AppAlign::LEFT, kWhite, f1_fit(x.line, (size_t) (w - 4) / 6));
    tops(2, 46, 12, w - 4, BoardFont::S12);
    if (checker)
      art(2, 96);
  } else if (wide) {
    const int half = w / 2, lw = half - 4;
    const bool big = (int) glyphs(winner) * 6 <= lw;
    put_text(out, 2, 10, lw, big ? BoardFont::S12 : BoardFont::S8, AppAlign::LEFT, kGold,
             f1_fit(winner, (size_t) lw / (big ? 6 : 5)));
    std::string a, b;
    two_lines(x.line, (size_t) lw / 5, a, b);
    put_text(out, 2, 24, lw, BoardFont::S8, AppAlign::LEFT, kWhite, a);
    put_text(out, 2, 32, lw, BoardFont::S8, AppAlign::LEFT, kWhite, b);
    tops(half + 2, 10, 8, w - half - 4, BoardFont::S8);
    if (checker)
      art(2, 44);
  } else {
    put_text(out, 2, 7, w - 4, BoardFont::S12, AppAlign::LEFT, kGold, f1_fit(winner, (size_t) (w - 4) / 6));
    put_text(out, 2, 19, w - 4, BoardFont::S8, AppAlign::LEFT, kWhite, f1_fit(x.line, (size_t) (w - 4) / 5));
    tops(2, 27, 7, w - 4, BoardFont::S8);
  }
}

// ---- the scene box and cues ----------------------------------------------------

AppBox lb_free_box(const AppFrame &f, int w, int h, int max_h) {
  const int top = 8, bottom = bottom_limit(h) - 1, rows = bottom - top;
  if (w < kLbSceneMinW || w > 256 || rows < kLbSceneMinH)
    return AppBox{};
  // Taken boxes, a pixel round each
  struct R {
    int x0, y0, x1, y1;
  };
  std::vector<R> taken;
  taken.reserve(f.texts.size() + 4 * f.rows.name.size() + kAppArt + 4);
  auto take = [&taken](int x, int y, int bw, int bh) {
    if (bw > 0 && bh > 0)
      taken.push_back(R{x - 2, y - 2, x + bw + 2, y + bh + 2});
  };
  for (const AppText &t : f.texts) {
    // A table row's labels: whole cells, gaps too
    bool row = false;
    for (const AppText &u : f.texts)
      row = row || (&u != &t && u.y == t.y);
    if (row) {
      take(t.x, t.y, t.w, font_rows(t.font));
      continue;
    }
    const int iw = std::min<int>(t.w, (int) glyphs(t.text) * font_px(t.font));
    const int x = t.align == AppAlign::LEFT ? t.x : t.align == AppAlign::RIGHT ? t.x + t.w - iw : t.x + (t.w - iw) / 2;
    take(x, t.y, iw, font_rows(t.font));
  }
  const esphome::gameday::RowsCells cells = esphome::gameday::rows_cells(w, f.rows.value_narrow, f.rows.cols);
  for (size_t i = 0; i < f.rows.name.size(); i++)
    for (const esphome::gameday::Spot &c : cells.cell)
      take(c.x, esphome::gameday::rows_y((int) i), c.w, esphome::gameday::kRowsCellPx);
  for (const AppIcon &ic : f.icons)
    take(ic.x, ic.y, ic.px, ic.px);
  for (const AppArt &a : f.art)
    take(a.x, a.y, a.w * a.scale, a.h * a.scale);
  take(f.bar.x, f.bar.y, f.bar.w, f.bar.h);
  take(f.photo.x, f.photo.y, f.photo.w, f.photo.h);
  take(f.map.x, f.map.y, f.map.w, f.map.h);
  // Each row's free run up, then the histogram's best
  int16_t up[256] = {};
  uint8_t busy[256];
  AppBox best{};
  int best_area = 0;
  for (int y = top; y < bottom; y++) {
    memset(busy, 0, (size_t) w);
    for (const R &r : taken)
      if (y >= r.y0 && y < r.y1)
        for (int x = std::max(r.x0, 0); x < std::min(r.x1, w); x++)
          busy[x] = 1;
    for (int x = 0; x < w; x++)
      up[x] = busy[x] ? 0 : (int16_t) std::min(up[x] + 1, std::min(max_h, kAppSkyMaxH));
    int16_t stack[257];
    int n = 0;
    for (int x = 0; x <= w; x++) {
      const int hx = x < w ? up[x] : 0;
      while (n > 0 && up[stack[n - 1]] >= hx) {
        const int bh = up[stack[--n]], left = n > 0 ? stack[n - 1] + 1 : 0, run = x - left;
        const int bw = std::min(run, kAppSkyMaxW);
        if (bh >= kLbSceneMinH && bw >= kLbSceneMinW && bw * bh > best_area) {
          best_area = bw * bh;
          best = AppBox{(int16_t) (left + (run - bw) / 2), (int16_t) (y - bh + 1), (int16_t) bw, (int16_t) bh};
        }
      }
      stack[n++] = (int16_t) x;
    }
  }
  return best;
}

static void cue_name(char *dst, size_t cap, const char *name) {
  std::string n = detail::say_clean(name);
  if (n.size() > 10)
    n = detail::say_clean(n.substr(0, 10));
  GolfRow::put(dst, cap, n);
}

static void put_cue(AppCue *out, AnimKind k, const char *say, const CueRow &who, bool score) {
  if (out == nullptr)
    return;
  out->args = AnimArgs{};
  out->args.kind = k;
  out->say = say;
  char n[16];
  cue_name(n, sizeof n, who.name);
  out->score = n;
  if (score && who.score[0] != '\0')
    out->score += (out->score.empty() ? "" : " ") + std::string(who.score);
}

// The winner just known, the final's first read or later
static bool won(const CueView &prev, const CueView &cur) {
  return cur.phase == 2 && cur.winner.id != 0 &&
         !(prev.phase == 2 && prev.winner.id != 0 && prev.start == cur.start);
}

AnimKind golf_cue(const CueView &prev, const CueView &cur, uint32_t lead, AppCue *out) {
  if (!prev.valid || !cur.valid)
    return AnimKind::NONE;
  if (won(prev, cur)) {
    put_cue(out, AnimKind::GOLF_WIN, "WINNER!", cur.winner, true);
    return AnimKind::GOLF_WIN;
  }
  if (cur.phase != 1)
    return AnimKind::NONE;
  // One hole played and at least a stroke gained
  for (const CueRow &c : cur.follow)
    for (const CueRow &p : prev.follow) {
      if (c.id == 0 || c.id != p.id || !c.known || !p.known || c.thru != p.thru + 1 || p.to_par - c.to_par < 1)
        continue;
      const int gain = p.to_par - c.to_par;
      put_cue(out, AnimKind::GOLF_BIRDIE, gain >= 3 ? "ALBATROSS!|EAGLE!" : gain == 2 ? "EAGLE!" : "BIRDIE!", c, true);
      return AnimKind::GOLF_BIRDIE;
    }
  if (cur.lead.id != 0 && lead != 0 && cur.lead.id != lead) {
    put_cue(out, AnimKind::GOLF_LEAD, "NEW LEADER", cur.lead, true);
    return AnimKind::GOLF_LEAD;
  }
  return AnimKind::NONE;
}

AnimKind race_cue(const CueView &prev, const CueView &cur, uint32_t lead, AppCue *out, bool open) {
  if (!prev.valid || !cur.valid)
    return AnimKind::NONE;
  AnimKind k = AnimKind::NONE;
  const CueRow *who = &cur.lead;
  const char *say = "";
  int16_t wave = kWaveGreen;
  uint32_t other = 0;
  const bool same = prev.start == cur.start, on = prev.phase == 1 && cur.phase == 1 && same;
  // A race session newly on, or let go before its first lap
  const bool go = cur.phase == 1 && !cur.held && (!same || (on && prev.held && cur.lap <= 1));
  bool start = false;
  if (won(prev, cur)) {
    k = AnimKind::RACE_WIN;
    who = &cur.winner;
    say = "WINNER!";
  } else if (go) {
    k = open ? AnimKind::RACE_START : AnimKind::RACE_FLAG;
    say = open ? "LIGHTS OUT" : "GREEN FLAG";
    start = true;
  } else if (on && prev.flag != cur.flag) {
    k = AnimKind::RACE_FLAG;
    wave = cur.flag == 'Y' ? kWaveYellow : cur.flag == 'R' ? kWaveRed : kWaveGreen;
    say = cur.flag == 'Y' ? "CAUTION" : cur.flag == 'R' ? "RED FLAG" : "GREEN FLAG";
  } else if (cur.phase == 1 && cur.lead.id != 0 && lead != 0 && cur.lead.id != lead) {
    k = AnimKind::RACE_PASS;
    say = "NEW LEADER";
    other = prev.lead.id == lead ? prev.lead.rgb : 0;
  }
  if (k == AnimKind::NONE || out == nullptr)
    return k;
  put_cue(out, k, say, *who, false);
  out->args.flags = open ? kAnimOpen : 0;
  if (k == AnimKind::RACE_FLAG) {
    out->args.dist = wave;
    // The start keeps the leader's name
    if (!start)
      out->score = cur.lap > 0 ? "LAP " + std::to_string(cur.lap) : std::string();
  }
  out->color = who->rgb;
  out->other = other;
  return k;
}

uint8_t race_cue_phase(RacePhase p) {
  // BREAK: a finished session not the last
  return p == RacePhase::LIVE ? 1 : p == RacePhase::FINAL || p == RacePhase::BREAK ? 2 : 0;
}

bool race_held(GolfStatus s) { return s == GolfStatus::SUSPENDED || s == GolfStatus::DELAYED; }

AnimKind nascar_cue(const CueView &prev, const CueView &cur, uint32_t lead, AppCue *out) {
  return race_cue(prev, cur, lead, out, false);
}

// ---- cues between reads -------------------------------------------------------

// Wins, starts and flags play whatever came before
static bool cue_big(AnimKind k) {
  return k == AnimKind::GOLF_WIN || k == AnimKind::RACE_WIN || k == AnimKind::RACE_START || k == AnimKind::RACE_FLAG;
}

void CueTrack::offer(AnimKind k, AppCue &&c, int64_t now) {
  if (k == AnimKind::NONE || (!cue_big(k) && this->last != 0 && now - this->last < 90))
    return;
  // Yellow and green flags: one each 90 s
  if (k == AnimKind::RACE_FLAG && c.args.dist != kWaveRed) {
    if (this->waved != 0 && now - (int64_t) this->waved < 90)
      return;
    this->waved = (uint32_t) now;
  }
  this->cue = std::move(c);
  this->pending = true;
}

void CueTrack::after(const CueView &cur, const std::string &ev, int64_t now) {
  if (cur.lead.id != 0)
    this->lead = cur.lead.id;
  this->was = cur;
  this->event = ev;
  this->read = now;
  this->armed = true;
}

bool CueTrack::take(AppCue &out) {
  if (!this->pending)
    return false;
  this->pending = false;
  out = std::move(this->cue);
  return true;
}

// The 90 s count from a cue that played
void CueTrack::played(AnimKind k) {
  if (!cue_big(k))
    this->last = this->read;
}

// ---- the display ---------------------------------------------------------------

BoardApp::BoardApp() = default;
BoardApp::~BoardApp() = default;

const char *const *BoardApp::hosts() const {
  static const char *const kNone[] = {nullptr};
  return kNone;
}

void BoardApp::setup() { board_prefs_clean(this->prefs_); }

void BoardApp::reset_reads_() {
  this->snap_.clear();
  this->next_ = GolfNext{};
  this->won_ = LbWin{};
  for (int i = 0; i < kReads; i++)
    this->last_[i] = this->ok_[i] = 0;
  this->inflight_ = Read::NONE;
  this->cal_for_.clear();
  this->cal_pass_ = this->stale_reads_ = this->fails_ = 0;
  this->refresh_ = true;
  this->disarm_();
}

AppContent BoardApp::content(int64_t now) const {
  LbCard c[5];
  if (this->rotation(now, c, 5) > 0)
    return AppContent::READY;
  if (this->fails_ >= 3)
    return AppContent::NONE;
  // The calendar's next event, before calling it empty
  const bool cal = this->ok_[(int) Read::HEADER] != 0 && this->needs_calendar_() &&
                   (this->ok_[(int) Read::CALENDAR] == 0 ||
                    (this->cal_pass_ == 1 && this->ok_[(int) Read::CALENDAR] >= this->last_[(int) Read::CALENDAR]));
  return this->ok_[(int) Read::HEADER] == 0 || cal ? AppContent::UNREAD : AppContent::NONE;
}

void BoardApp::shown(bool on) {
  if (!on)
    this->disarm_();
}

bool BoardApp::cue(AppCue &out) { return this->cues_.take(out); }

void BoardApp::cue_played(AnimKind k) { this->cues_.played(k); }

AppSet BoardApp::anim_key_(const std::string &value) {
  if (value != "0" && value != "1")
    return AppSet::REFUSED;
  const uint8_t off = value == "0" ? 1 : 0;
  if (off == this->prefs_.anim_off)
    return AppSet::SAME;
  this->prefs_.anim_off = off;
  this->disarm_();
  return AppSet::CHANGED;
}

void BoardApp::cue_check_(int64_t now) { this->cue_step(this->cue_view_(), this->snap_.event_id, now); }

void BoardApp::cue_step(const CueView &cur, const std::string &event, int64_t now) {
  this->cues_.step(cur, event, now, this->anim_on(),
                   [this](const CueView &p, const CueView &c, AppCue *o) { return this->cue_of_(p, c, o); });
}

void BoardApp::scene_box_(LbCard c, int w, int h, int64_t now, AppFrame &out) const {
  const AppBox b = lb_free_box(out, w, h, this->scene_() == kSkyTrack ? kAppSkyMaxH : kLbSceneMaxH);
  if (b.w == 0)
    return;
  AppSky &k = out.sky;
  k = AppSky{};
  k.x = b.x;
  k.y = b.y;
  k.w = (uint8_t) b.w;
  k.h = (uint8_t) b.h;
  int32_t lat = INT32_MIN, lon = 0;
  if (!app_home(app_slots(), lat, lon))
    lat = INT32_MIN;
  sky_fill(k, this->name_(), lat, lon, now);
  k.scene = this->scene_();
  this->scene_fill_(c, k);
  if (k.scene != kSkyTrack || out.icons.empty())
    return;
  // Badges right of the track move in beside it
  int lo = INT_MAX, top = INT_MAX;
  for (const AppIcon &ic : out.icons) {
    lo = std::min<int>(lo, ic.x);
    top = std::min<int>(top, ic.y);
  }
  const int dx = b.x + b.w + 3 - lo;
  if (lo < b.x + b.w || dx >= 0)
    return;
  for (AppIcon &ic : out.icons) {
    ic.x = (int16_t) (ic.x + dx);
    if (ic.alt >= 0 && (size_t) ic.alt < out.texts.size())
      out.texts[ic.alt].x = (int16_t) (out.texts[ic.alt].x + dx);
  }
  for (AppFill &f : out.fills)
    if (f.x >= lo && f.y >= top)
      f.x = (int16_t) (f.x + dx);
}

bool BoardApp::followed_(uint32_t id) const {
  for (const FollowPick &f : this->prefs_.follow)
    if (id != 0 && f.id == id)
      return true;
  return false;
}

AppSet BoardApp::follow_key_(bool add, const std::string &value) {
  size_t n = 0;
  const FieldName *field = this->field_(n);
  const AppSet r = add ? board_follow(this->prefs_, value, field, n) : board_unfollow(this->prefs_, value);
  if (r == AppSet::CHANGED) {
    this->refresh_ = true;  // their row comes with the next read
    this->disarm_();
  }
  return r;
}

uint32_t BoardApp::card_s(LbCard c, bool live) {
  switch (c) {
    case LbCard::LIVE:
      return live ? 20 : 10;
    case LbCard::FOLLOW:
      return 8;
    case LbCard::LAST:
      return 10;
    default:
      return 15;
  }
}

size_t BoardApp::rotation(int64_t now, LbCard *out, size_t cap) const {
  size_t n = 0;
  auto add = [&](LbCard c) {
    if (n < cap)
      out[n++] = c;
  };
  const bool board = this->has_board_();
  if (board && this->live_()) {
    add(LbCard::LIVE);
    if (this->following_() > 0)
      add(LbCard::FOLLOW);
    return n;
  }
  if (board && this->final_recent_(now)) {
    if (this->won_.valid)
      add(LbCard::FINAL);
    add(LbCard::LIVE);
    if (this->following_() > 0)
      add(LbCard::FOLLOW);
    return n;
  }
  if (this->next_card_(now, 128).valid)
    add(LbCard::NEXT);
  if (this->won_.valid)
    add(LbCard::LAST);
  return n;
}

LbCard BoardApp::card(int64_t now, uint32_t *left) const {
  LbCard list[5];
  const size_t n = this->rotation(now, list, 5);
  if (left != nullptr)
    *left = 0;
  if (n <= 1)
    return n == 1 ? list[0] : LbCard::NEXT;
  const bool live = this->live_();
  uint32_t total = 0;
  for (size_t i = 0; i < n; i++)
    total += card_s(list[i], live);
  uint32_t t = (uint32_t) ((uint64_t) (now < 0 ? 0 : now) % total);
  for (size_t i = 0; i < n; i++) {
    const uint32_t s = card_s(list[i], live);
    if (t < s) {
      if (left != nullptr)
        *left = s - t;
      return list[i];
    }
    t -= s;
  }
  return list[0];
}

BoardApp::Read BoardApp::next_read(int64_t now, int64_t &at) const {
  // After Game Day's read, its next one comes first
  const uint32_t poll = this->header_poll_ms_(now);
  const int64_t wait = (int64_t) (this->shared_ ? poll / 2 * 3 : poll) / 1000;
  const int64_t h = this->refresh_ || this->ok_[(int) Read::HEADER] == 0 ? 0 : this->ok_[(int) Read::HEADER] + wait;
  int64_t c = kNever;
  if (this->ok_[(int) Read::HEADER] != 0 && this->needs_calendar_()) {
    const int64_t tried = this->last_[(int) Read::CALENDAR];
    // New event or failure: soon; else every 6 hours
    const bool second = this->cal_pass_ == 1 && this->ok_[(int) Read::CALENDAR] >= tried;
    c = second || tried == 0                     ? 0
        : this->cal_for_ != this->snap_.event_id ? tried + 15 * 60
                                                : tried + 6 * kHour;
  }
  if (h <= now || h <= c) {
    at = h;
    return Read::HEADER;
  }
  at = c;
  return c == kNever ? Read::NONE : Read::CALENDAR;
}

uint32_t BoardApp::poll_ms(int64_t now) const {
  int64_t at;
  if (this->next_read(now, at) == Read::NONE)
    return 6 * 3600 * 1000;
  if (at <= now || at <= this->last_any_)
    return 0;
  const int64_t s = at - this->last_any_;
  return s > 24 * kHour ? 24 * 3600 * 1000 : (uint32_t) (s * 1000);
}

bool BoardApp::request(int64_t now, AppRequest &out) {
  // A read given up on counts as failed.
  if (this->inflight_ != Read::NONE) {
    this->inflight_ = Read::NONE;
    if (this->fails_ < 255)
      this->fails_++;
  }
  int64_t at;
  const Read r = this->next_read(now, at);
  if (r == Read::NONE || at > now)
    return false;
  out = AppRequest{};
  if (r == Read::HEADER) {
    out.url = header_url(this->league_());
    this->refresh_ = this->shared_ = false;
  } else {
    out.url = golf_calendar_url(this->league_(), now, this->cal_pass_ == 1);
    this->cal_after_ = this->snap_.event_id;
    this->cal_after_start_ = this->snap_.kickoff_epoch;
  }
  this->inflight_ = r;
  this->last_[(int) r] = now;
  this->last_any_ = now;
  return true;
}

bool BoardApp::share(League league) {
  if (league != this->league_() || this->inflight_ != Read::NONE)
    return false;
  this->inflight_ = Read::HEADER;
  this->shared_ = true;
  return true;
}

bool BoardApp::filter(JsonDocument &f) {
  if (this->inflight_ == Read::HEADER)
    this->header_filter_(f);
  else if (this->inflight_ == Read::CALENDAR)
    this->calendar_filter_(f);
  else
    return false;
  return true;
}

bool BoardApp::parse_doc(JsonObjectConst root, int64_t now) {
  if (this->inflight_ == Read::HEADER)
    this->found_ = this->header_parse_(root);
  else if (this->inflight_ == Read::CALENDAR)
    this->found_ = this->calendar_parse_(root, now);
  else
    this->found_ = -1;
  return this->found_ >= 0;
}

void BoardApp::apply(bool ok, int64_t now) {
  const Read r = this->inflight_;
  this->inflight_ = Read::NONE;
  if (r == Read::NONE)
    return;
  if (!ok) {
    if (this->fails_ < 255)
      this->fails_++;
    return;
  }
  this->fails_ = 0;
  this->ok_[(int) r] = now;
  if (r == Read::CALENDAR) {
    // None left this season: next season's list now
    if (this->found_ == 0 && this->cal_pass_ == 0) {
      this->cal_pass_ = 1;
      return;
    }
    this->next_ = this->found_ > 0 ? this->p_next_ : GolfNext{};
    this->cal_pass_ = 0;
    this->cal_for_ = this->cal_after_;
    return;
  }
  // An edge's older copy: kept out, twice at most.
  const bool older = this->found_ > 0 && this->read_older_();
  if (older && this->stale_reads_ < 2) {
    this->stale_reads_++;
    return;
  }
  this->stale_reads_ = 0;
  this->refresh_ = false;
  this->header_take_(now);
  // An older copy taken: the next read starts over
  if (older)
    this->disarm_();
  else
    this->cue_check_(now);
}

void BoardApp::state(JsonObject out, int64_t now) const {
  out["max"] = (int) kFollowMax;
  out["anim"] = this->anim_on();
  JsonArray follow = out["follow"].to<JsonArray>();
  for (size_t k = 0; k < kFollowMax && this->prefs_.follow[k].id != 0; k++) {
    const FollowPick &p = this->prefs_.follow[k];
    JsonObject o = follow.add<JsonObject>();
    o["id"] = p.id;
    o["name"] = (const char *) p.name;
    if (p.num[0] != '\0')
      o["num"] = (const char *) p.num;
    this->follow_state_(o, k);
  }
  size_t n = 0;
  const FieldName *field = this->field_(n);
  JsonArray list = out["field"].to<JsonArray>();
  for (size_t i = 0; i < n; i++) {
    JsonObject o = list.add<JsonObject>();
    o["id"] = field[i].id;
    o["name"] = (const char *) field[i].name;
    if (field[i].num[0] != '\0')
      o["num"] = (const char *) field[i].num;
  }
  this->phase_state_(out);
  if (now > 0) {
    LbCard list5[5];
    if (this->rotation(now, list5, 5) > 0)
      out["card"] = lb_card_key(this->card(now));
  }
  if (this->ok_[(int) Read::HEADER] != 0)
    out["read"] = this->ok_[(int) Read::HEADER];
  if (this->fails_ >= 3)
    out["failing"] = true;
}

void BoardApp::frame(int w, int h, int64_t now, AppFrame &out) const {
  const bool tall = tall_board(w, h), wide = w >= 128;
  LbCard list[5];
  if (this->rotation(now, list, 5) == 0) {
    this->redraw_ = 60000;
    out.message = display_name(this->id());
    const std::string name = this->name_();
    // An event on with nobody listed yet: its words
    out.ticker = this->fails_ >= 3                         ? "Can't reach the " + name + " schedule"
                 : this->snap_.valid                       ? this->ticker_(LbCard::LIVE, now)
                 : this->ok_[(int) Read::HEADER] != 0 ? "No " + name + " events listed"
                                                       : "Reading the " + name + " schedule";
    return;
  }
  uint32_t left = 0;
  const LbCard c = this->card(now, &left);
  // Only when the card or a countdown changes.
  uint32_t next = left > 0 ? left * 1000 : 60000;
  if (c == LbCard::NEXT) {
    const uint32_t tick = (uint32_t) (60 - (now < 0 ? 0 : now) % 60) * 1000;
    next = next < tick ? next : tick;
  }
  bool drawn = false;
  this->turn_ms_ = 0;
  switch (c) {
    case LbCard::LIVE:
    case LbCard::FOLLOW: {
      const bool fo = c == LbCard::FOLLOW;
      if (!fo && this->race_frame_(w, h, now, out)) {
        drawn = true;
        break;
      }
      const size_t strip = !fo && tall ? this->following_() : 0;
      const size_t rows = !tall ? kGolfBoardRows : fo ? kFollowMax : strip > 0 ? 8 : 10;
      this->lines_(rows, wide, fo, out.rows);
      this->band_(c, w, h, out);
      if (!tall)
        break;
      app_rows_texts(out, w, fo ? 12 : 9, fo ? 12 : 10);
      // The followed under the order, one line each
      int y = 88;
      for (size_t k = 0; k < kFollowMax && strip > 0; k++) {
        const std::string s = this->strip_line_(k, (size_t) (w - 4) / 5);
        if (s.empty())
          continue;
        put_text(out, 2, y, w - 4, BoardFont::S8, AppAlign::LEFT, kLbFollowInk, s);
        y += 8;
      }
      break;
    }
    case LbCard::NEXT: {
      const LbNext n = this->next_card_(now, w);
      if (n.count_color != kWhite)
        next = next < 1000 ? next : 1000;
      lb_next_frame(n, w, h, out);
      break;
    }
    default:
      lb_win_frame(this->won_, c == LbCard::FINAL ? "FINAL" : this->last_head_(), this->checker_(), w, h, out);
      break;
  }
  this->redraw_ = this->turn_ms_ > 0 ? std::min(next, this->turn_ms_) : next;
  if (this->anim_on() && !drawn)
    this->scene_box_(c, w, h, now, out);
  out.ticker = this->ticker_(c, now);
  if (this->fails_ >= 3)
    out.ticker = "Can't reach ESPN right now | " + out.ticker;
}

// ---- golf ----------------------------------------------------------------------

static const char *const kGolfSetKeys[] = {"golftour", "golffollow", "golfunfollow", "golfanim", nullptr};

// "Nov 13-16" in the panel's zone, like the board
static std::string event_days(int64_t start, int64_t end) {
  if (start <= 0)
    return "";
  return golf_dates(app_local(tbd_day_epoch(start)), app_local(tbd_day_epoch(end > 0 ? end : start)));
}

static std::string signed_par(int n) { return n == 0 ? std::string("E") : (n > 0 ? "+" : "") + std::to_string(n); }

std::string golf_follow_text(const GolfRow &r, const GolfRowExt &x, GolfPhase phase) {
  std::string s = std::string(r.name) + " " + golf_place_text(r) + " " + golf_score_text(r);
  if (phase == GolfPhase::FINAL)
    return s;
  if (x.today_known && r.state != 'p')
    s += ", today " + signed_par(x.today);
  if (r.state == 'i' && r.thru > 0)
    s += " thru " + std::to_string(r.thru);
  else if (r.state == 'p' && r.tee[0] != '\0')
    s += ", tees off " + std::string(r.tee);
  if (x.move < 0)
    s += ", up " + std::to_string(-x.move);
  else if (x.move > 0)
    s += ", down " + std::to_string(x.move);
  return s;
}

// One row as golf_lines lays it out.
static void golf_row(BoardLines &l, const GolfRow &r, GolfPhase phase, bool wide, uint32_t name_color) {
  l.pos.push_back(golf_pos_text(r));
  l.name.push_back(detail::cut(r.name, wide ? 11 : 7));
  l.value.push_back(golf_score_text(r));
  l.detail.push_back(wide ? golf_thru_text(r, phase) : std::string());
  l.value_color.push_back((int) golf_score_color(r));
  l.name_color.push_back((int) name_color);
}

static void drop_row(BoardLines &l) {
  l.pos.pop_back();
  l.name.pop_back();
  l.value.pop_back();
  l.detail.pop_back();
  l.value_color.pop_back();
  l.name_color.pop_back();
}

GolfApp::GolfApp() = default;
GolfApp::~GolfApp() = default;

const char *const *GolfApp::set_keys() const { return kGolfSetKeys; }

AppSet GolfApp::set(const std::string &key, const std::string &value) {
  if (key == "golftour") {
    const int tour = value == "pga" ? 0 : value == "lpga" ? 1 : -1;
    if (tour < 0)
      return AppSet::REFUSED;
    if (tour == this->prefs_.tour)
      return AppSet::SAME;
    this->prefs_.tour = (uint8_t) tour;
    // Another tour: its own event, field and winner
    this->reset_reads_();
    this->ext_ = GolfExt{};
    return AppSet::CHANGED;
  }
  if (key == "golffollow" || key == "golfunfollow")
    return this->follow_key_(key == "golffollow", value);
  if (key == "golfanim")
    return this->anim_key_(value);
  return AppSet::REFUSED;
}

void GolfApp::state(JsonObject out, int64_t now) const {
  out["tour"] = this->prefs_.tour == 1 ? "lpga" : "pga";
  BoardApp::state(out, now);
}

void GolfApp::header_filter_(JsonDocument &f) const { detail::fill_golf_filter_ext(f); }
void GolfApp::calendar_filter_(JsonDocument &f) const { detail::fill_golf_calendar_filter(f); }

int GolfApp::header_parse_(JsonObjectConst root) {
  for (size_t k = 0; k < kFollowMax; k++)
    this->p_ext_.want[k] = this->prefs_.follow[k].id;
  this->p_snap_.clear();
  return detail::golf_from_doc(root, this->p_snap_, &this->p_ext_);
}

int GolfApp::calendar_parse_(JsonObjectConst root, int64_t now) {
  this->p_next_ = GolfNext{};
  return detail::golf_next_from_doc(root, now, this->cal_after_, this->p_next_);
}

void GolfApp::header_take_(int64_t /*now*/) {
  if (this->found_ > 0)
    this->snap_ = std::move(this->p_snap_);
  else
    this->snap_.clear();
  for (size_t k = 0; k < kFollowMax; k++) {
    this->ext_.follow[k] = this->p_ext_.follow[k];
    this->ext_.follow_x[k] = this->p_ext_.follow_x[k];
  }
  memcpy(this->ext_.rows_x, this->p_ext_.rows_x, sizeof(this->ext_.rows_x));
  // Between events the last field stays for the search
  if (this->p_ext_.n_field > 0) {
    memcpy(this->ext_.field, this->p_ext_.field, sizeof(this->ext_.field));
    this->ext_.n_field = this->p_ext_.n_field;
  }
  auto tee = [](GolfRow &r) {
    if (r.tee_epoch > 0)
      r.set_tee(golf_tee_label(app_local(r.tee_epoch)));
  };
  for (GolfRow &r : this->snap_.golf.rows)
    tee(r);
  for (GolfRow &r : this->ext_.follow)
    tee(r);
  const Golf &g = this->snap_.golf;
  if (g.phase != GolfPhase::FINAL)
    return;
  const GolfRow *win = nullptr;
  for (const GolfRow &r : g.rows)
    if (r.winner && win == nullptr)
      win = &r;
  if (win == nullptr)
    return;
  LbWin &x = this->won_;
  x = LbWin{};
  x.valid = true;
  GolfRow::put(x.event, sizeof(x.event), golf_event_name(this->snap_.game_name, sizeof(x.event) - 1));
  GolfRow::put(x.winner, sizeof(x.winner), win->name);
  GolfRow::put(x.line, sizeof(x.line), "Won at " + golf_score_text(*win) + (g.playoff ? " in a playoff" : ""));
  for (const GolfRow &r : g.rows) {
    if (&r == win || x.n_top >= 4)
      continue;
    GolfRow::put(x.top_l[x.n_top], sizeof(x.top_l[0]), golf_place_text(r) + " " + r.name);
    GolfRow::put(x.top_r[x.n_top], sizeof(x.top_r[0]), golf_score_text(r));
    x.n_top++;
  }
}

bool GolfApp::read_older_() const { return golf_read_is_older(this->snap_, this->p_snap_); }

uint32_t GolfApp::header_poll_ms_(int64_t now) const {
  return this->snap_.valid ? golf_poll_ms(this->snap_, now) : 30 * 60 * 1000;
}

bool GolfApp::has_board_() const {
  const GolfPhase p = this->snap_.golf.phase;
  return this->snap_.valid && !this->snap_.golf.rows.empty() &&
         (p == GolfPhase::LIVE || p == GolfPhase::BREAK || p == GolfPhase::FINAL);
}

bool GolfApp::live_() const {
  return this->snap_.golf.phase == GolfPhase::LIVE || this->snap_.golf.phase == GolfPhase::BREAK;
}

bool GolfApp::final_recent_(int64_t now) const {
  const Golf &g = this->snap_.golf;
  const int64_t last = g.end_epoch > 0 ? g.end_epoch : this->snap_.kickoff_epoch;
  return g.phase == GolfPhase::FINAL && now - last <= 2 * kDay;
}

bool GolfApp::needs_calendar_() const {
  return !this->snap_.valid || this->snap_.golf.phase == GolfPhase::FINAL || this->snap_.golf.phase == GolfPhase::OFF;
}

size_t GolfApp::following_() const {
  size_t n = 0;
  for (const GolfRowExt &x : this->ext_.follow_x)
    n += this->followed_(x.id) ? 1 : 0;
  return n;
}

const FieldName *GolfApp::field_(size_t &n) const {
  n = this->ext_.n_field;
  return this->ext_.field;
}

void GolfApp::follow_state_(JsonObject o, size_t k) const {
  for (size_t i = 0; i < kFollowMax; i++) {
    const GolfRow &r = this->ext_.follow[i];
    const uint32_t id = this->ext_.follow_x[i].id;
    if (id != 0 && id == this->prefs_.follow[k].id) {
      o["pos"] = golf_place_text(r);
      o["score"] = golf_score_text(r);
      const std::string thru = golf_thru_text(r, this->snap_.golf.phase);
      if (!thru.empty())
        o["thru"] = thru;
    }
  }
}

void GolfApp::phase_state_(JsonObject out) const {
  const GameSnapshot &s = this->snap_;
  const bool pre = s.valid && s.golf.phase == GolfPhase::PRE;
  out["phase"] = s.valid ? lb_phase_key(s.golf.phase) : "none";
  if (s.valid) {
    out["event"] = s.game_name;
    out["status"] = golf_round_long(s);
  }
  if (pre || this->next_.valid) {
    out["next"] = pre ? s.game_name : this->next_.name;
    out["next_at"] = pre ? s.kickoff_epoch : this->next_.start_epoch;
  }
}

void GolfApp::lines_(size_t rows, bool wide, bool follow, BoardLines &l) const {
  const GolfPhase phase = this->snap_.golf.phase;
  if (follow) {
    l.status = golf_round_text(this->snap_);
    l.status_color = golf_round_color(this->snap_);
    if (wide)
      l.title = "Following";
    for (size_t k = 0; k < kFollowMax; k++)
      if (this->followed_(this->ext_.follow_x[k].id) && l.name.size() < rows)
        golf_row(l, this->ext_.follow[k], phase, wide, kLbFollowInk);
    return;
  }
  l = golf_lines(this->snap_, wide);
  const std::vector<GolfRow> &all = this->snap_.golf.rows;
  for (size_t i = l.name.size(); i < all.size() && i < rows; i++)
    golf_row(l, all[i], phase, wide, all[i].winner ? kGold : kWhite);
  bool shown[kFollowMax]{};
  for (size_t i = 0; i < l.name.size(); i++)
    for (size_t k = 0; k < kFollowMax; k++)
      if (this->followed_(this->ext_.rows_x[i].id) && this->ext_.follow_x[k].id == this->ext_.rows_x[i].id) {
        shown[k] = true;
        if (!all[i].winner)
          l.name_color[i] = (int) kLbFollowInk;
      }
  // One followed further down takes the last row
  for (size_t k = 0; k < kFollowMax && l.name.size() == rows && rows > 1 && rows <= kGolfBoardRows; k++) {
    const GolfRow &r = this->ext_.follow[k];
    if (shown[k] || !this->followed_(this->ext_.follow_x[k].id))
      continue;
    drop_row(l);
    golf_row(l, r, phase, wide, kLbFollowInk);
    break;
  }
}

std::string GolfApp::strip_line_(size_t k, size_t chars) const {
  const GolfRow &r = this->ext_.follow[k];
  if (!this->followed_(this->ext_.follow_x[k].id))
    return "";
  std::string s = golf_place_text(r) + " " + r.name + " " + golf_score_text(r);
  const std::string thru = golf_thru_text(r, this->snap_.golf.phase);
  if (!thru.empty())
    s += (r.state == 'i' ? " thru " : " ") + thru;
  return f1_fit(s, chars);
}

LbNext GolfApp::next_card_(int64_t now, int w) const {
  LbNext n;
  const GameSnapshot &s = this->snap_;
  const size_t max = (size_t) (w - 4) / 6 * 2;
  int64_t start = 0, end = 0;
  if (s.valid && s.golf.phase == GolfPhase::PRE) {
    n.name = golf_event_name(s.game_name, max);
    n.venue = s.venue;
    start = s.kickoff_epoch;
    end = s.golf.end_epoch;
  } else if (this->next_.valid) {
    n.name = golf_event_name(this->next_.name, max);
    start = this->next_.start_epoch;
    end = this->next_.end_epoch;
  } else {
    return n;
  }
  n.valid = true;
  n.when = event_days(start, end);
  n.count = day_label(app_local(tbd_day_epoch(start)), app_local(now));
  return n;
}

std::string GolfApp::ticker_(LbCard c, int64_t /*now*/) const {
  const GameSnapshot &s = this->snap_;
  const GolfPhase phase = s.golf.phase;
  std::string t;
  if (c == LbCard::FOLLOW) {
    for (size_t k = 0; k < kFollowMax; k++)
      if (this->followed_(this->ext_.follow_x[k].id))
        detail::add_part(t, golf_follow_text(this->ext_.follow[k], this->ext_.follow_x[k], phase));
    return t;
  }
  const bool pre = s.valid && phase == GolfPhase::PRE;
  if (c == LbCard::LIVE || c == LbCard::FINAL || pre)
    t = golf_status_text(s, TickerOptions{}, pre ? event_days(s.kickoff_epoch, s.golf.end_epoch) : "");
  if (!pre && this->next_.valid)
    detail::add_part(t, "Next: " + this->next_.name + ", " +
                            event_days(this->next_.start_epoch, this->next_.end_epoch));
  if ((c == LbCard::NEXT || c == LbCard::LAST) && this->won_.valid)
    detail::add_part(t, "Last: " + std::string(this->won_.event) + ", " + this->won_.winner + " " +
                            detail::lower(this->won_.line));
  return t.empty() ? std::string(this->name_()) : t;
}

static void cue_row(CueRow &c, uint32_t id, const GolfRow &r) {
  c.id = id;
  c.thru = r.thru;
  c.to_par = r.to_par;
  c.known = r.par_known;
  GolfRow::put(c.name, sizeof(c.name), r.name);
  GolfRow::put(c.score, sizeof(c.score), golf_score_text(r));
}

CueView GolfApp::cue_view_() const {
  CueView v;
  const Golf &g = this->snap_.golf;
  v.valid = this->snap_.valid;
  v.phase = g.phase == GolfPhase::LIVE || g.phase == GolfPhase::BREAK ? 1 : g.phase == GolfPhase::FINAL ? 2 : 0;
  if (!g.rows.empty() && g.rows[0].place == 1 && !g.rows[0].tie)
    cue_row(v.lead, this->ext_.rows_x[0].id, g.rows[0]);
  for (size_t i = 0; i < g.rows.size() && i < kGolfRows; i++)
    if (g.rows[i].winner) {
      cue_row(v.winner, this->ext_.rows_x[i].id, g.rows[i]);
      break;
    }
  for (size_t k = 0; k < kFollowMax; k++)
    if (this->followed_(this->ext_.follow_x[k].id))
      cue_row(v.follow[k], this->ext_.follow_x[k].id, this->ext_.follow[k]);
  return v;
}

AnimKind GolfApp::cue_of_(const CueView &prev, const CueView &cur, AppCue *out) const {
  return golf_cue(prev, cur, this->cues_.lead, out);
}

uint8_t GolfApp::scene_() const { return kSkyGreen; }

// ---- NASCAR --------------------------------------------------------------------

static const uint32_t kAmber = 0xFFA000;

static const char *const kNascarSetKeys[] = {"nascarfollow", "nascarunfollow", "nascaranim", nullptr};

std::string nascar_status_text(const GameSnapshot &s) {
  const Racing &r = s.race;
  if (r.phase == RacePhase::FINAL)
    return "Checkered";
  if (r.phase == RacePhase::LIVE && r.flag == 'Y')
    return s.period > 0 ? "Caution L" + std::to_string(s.period) : std::string("Caution");
  // Waved with one lap to go
  if (r.phase == RacePhase::LIVE && r.kind == RaceKind::RACE && r.laps > 0 && s.period == r.laps - 1)
    return "White flag";
  return racing_state_text(s);
}

static std::string ordinal(unsigned n) {
  const unsigned t = n % 100, u = n % 10;
  const char *suf = t >= 11 && t <= 13 ? "th" : u == 1 ? "st" : u == 2 ? "nd" : u == 3 ? "rd" : "th";
  return std::to_string(n) + suf;
}

std::string nascar_follow_text(const RaceRow &r, const RaceRowExt &x) {
  std::string s = (r.num[0] != '\0' ? "#" + std::string(r.num) + " " : std::string()) + r.name + " P" +
                  racing_pos_text(r);
  const std::string d = racing_detail_long(r);
  if (!d.empty())
    s += ", " + d;
  if (x.laps_led > 0)
    s += ", led " + std::to_string(x.laps_led) + (x.laps_led == 1 ? " lap" : " laps");
  if (x.start > 0)
    s += ", started " + ordinal(x.start);
  return s;
}

// One number after "key": in the feed's head
static bool feed_num(const char *s, const char *key, long &out) {
  const char *p = strstr(s, key);
  if (p == nullptr)
    return false;
  char *end = nullptr;
  out = strtol(p + strlen(key), &end, 10);
  return end != p + strlen(key);
}

bool nascar_feed_head(const char *s, size_t n, NascarFeed &out) {
  char buf[kNascarFeedHead + 1];
  n = std::min(n, kNascarFeedHead);
  memcpy(buf, s, n);
  buf[n] = 0;
  out = NascarFeed{};
  long v = 0;
  if (!feed_num(buf, "\"flag_state\":", v) || v < 0 || v > 99)
    return false;
  out.flag = (int8_t) v;
  if (feed_num(buf, "\"race_id\":", v))
    out.race = (int32_t) std::max(-1L, std::min(v, 999999L));
  if (feed_num(buf, "\"lap_number\":", v))
    out.lap = (int16_t) std::max(-1L, std::min(v, 9999L));
  if (feed_num(buf, "\"laps_in_race\":", v))
    out.laps = (int16_t) std::max(-1L, std::min(v, 9999L));
  return true;
}

int nascar_feed_flag(const NascarFeed &f, int lap, int laps) {
  // Another series' race, or one long over
  if (f.race <= 0 || f.lap < 0 || std::abs(f.lap - lap) > 25)
    return -1;
  if (laps > 0 && f.laps > 0 && std::abs(f.laps - laps) > std::max(10, laps / 10))
    return -1;
  switch (f.flag) {
    case 1:
      return 0;
    case 4:
      return 'C';  // the finish: no green
    case 2:
      return 'Y';
    case 3:
      return 'R';
    default:
      return -1;  // before the start, or none on
  }
}

// One row as racing_lines lays it out.
static void race_row(BoardLines &l, const RaceRow &r, bool wide, uint32_t name_color) {
  l.pos.push_back(racing_pos_text(r));
  l.name.push_back(racing_name_fit(r.name, wide ? 11 : 10));
  l.value.push_back(wide ? detail::cut(r.num, 3) : std::string());
  l.detail.push_back(wide ? racing_detail_text(r) : std::string());
  l.value_color.push_back((int) kGray);
  l.name_color.push_back((int) name_color);
}

// Its title again, for the band's own words.
static void band_words(BoardLines &l, const GameSnapshot &s, bool wide) {
  l.status = nascar_status_text(s);
  l.status_color = kWhite;
  l.title.clear();
  if (wide && l.status.size() + 1 < kBoardTitleRow)
    l.title = racing_event_name(s.game_name, kBoardTitleRow - 1 - l.status.size());
}

NascarApp::NascarApp() = default;
NascarApp::~NascarApp() = default;

const char *const *NascarApp::set_keys() const { return kNascarSetKeys; }

AppSet NascarApp::set(const std::string &key, const std::string &value) {
  if (key == "nascarfollow" || key == "nascarunfollow")
    return this->follow_key_(key == "nascarfollow", value);
  if (key == "nascaranim")
    return this->anim_key_(value);
  return AppSet::REFUSED;
}

bool NascarApp::busy(int64_t now) const {
  const int64_t heard = this->ok_[(int) Read::HEADER];
  if (heard != 0 && now - heard < 15 * 60 && racing_on_track(this->snap_, now))
    return true;
  return this->race_window_(now);
}

// Reads that stop mid-race keep it up
bool NascarApp::race_window_(int64_t now) const {
  const GameSnapshot &s = this->snap_;
  const int64_t start = s.race.race_epoch;
  if (!s.valid || start <= 0 || s.race.phase == RacePhase::FINAL || s.race.phase == RacePhase::OFF)
    return false;
  return now >= start - 10 * 60 && now < start + 5 * kHour;
}

uint32_t NascarApp::night_poll_ms(int64_t now) const {
  if (!this->race_window_(now))
    return 0;
  const uint32_t ms = this->poll_ms(now);
  return ms == 0 ? 1 : ms;
}

// ---- NASCAR's flag, from its own feed ----

bool NascarApp::flag_due_(int64_t now, int64_t &at) const {
  const GameSnapshot &s = this->snap_;
  const int64_t heard = this->ok_[(int) Read::HEADER];
  if (!s.valid || s.race.kind != RaceKind::RACE || s.race.phase != RacePhase::LIVE || heard == 0 ||
      now - heard > 10 * 60)
    return false;
  at = this->flag_at_ == 0 ? now : this->flag_at_ + this->flag_wait_;
  return true;
}

uint32_t NascarApp::poll_ms(int64_t now) const {
  const uint32_t ms = BoardApp::poll_ms(now);
  int64_t at;
  if (!this->flag_due_(now, at))
    return ms;
  if (at <= now || at <= this->last_any_)
    return 0;
  return std::min(ms, (uint32_t) ((at - this->last_any_) * 1000));
}

bool NascarApp::request(int64_t now, AppRequest &out) {
  // A flag read given up on counts as failed
  if (this->flag_inflight_)
    this->flag_take_(false, now);
  this->flag_stale_(now);
  int64_t at = 0, fat = 0;
  const bool espn = this->next_read(now, at) != Read::NONE && at <= now;
  if (espn || !this->flag_due_(now, fat) || fat > now)
    return BoardApp::request(now, out);
  out = AppRequest{};
  out.url = kNascarFeedUrl;
  // Its head alone: the flag, never the cars
  app_header(out, "Range", "bytes=0-" + std::to_string(kNascarFeedHead - 1));
  out.side = true;
  this->flag_inflight_ = true;
  this->flag_at_ = this->last_any_ = now;
  return true;
}

bool NascarApp::filter(JsonDocument &f) { return !this->flag_inflight_ && BoardApp::filter(f); }

bool NascarApp::parse(AppStream &in, int64_t /*now*/) {
  if (!this->flag_inflight_)
    return false;
  char buf[kNascarFeedHead];
  const size_t n = in.readBytes(buf, sizeof buf);
  return nascar_feed_head(buf, n, this->p_feed_);
}

void NascarApp::apply(bool ok, int64_t now) {
  if (this->flag_inflight_) {
    this->flag_take_(ok, now);
    return;
  }
  BoardApp::apply(ok, now);
  this->flag_stale_(now);
}

// No word from the feed for 3 minutes
void NascarApp::flag_stale_(int64_t now) {
  if (this->flag_ == 0 || now - this->flag_ok_ <= 3 * 60)
    return;
  this->flag_ = this->snap_.race.flag = 0;
  this->cues_.was.flag = this->cue_view_().flag;
}

// Main loop only, as apply; reads may wait
void NascarApp::state(JsonObject out, int64_t now) const {
  const_cast<NascarApp *>(this)->flag_stale_(now);
  BoardApp::state(out, now);
}

void NascarApp::frame(int w, int h, int64_t now, AppFrame &out) const {
  const_cast<NascarApp *>(this)->flag_stale_(now);
  BoardApp::frame(w, h, now, out);
  // Redrawn once the flag goes stale
  if (this->flag_ != 0) {
    const int64_t left = std::max<int64_t>(1, this->flag_ok_ + 3 * 60 + 1 - now);
    this->redraw_ = (uint32_t) std::min<int64_t>(this->redraw_, left * 1000);
  }
}

void NascarApp::dropped() {
  this->flag_inflight_ = false;
  BoardApp::dropped();
}

bool NascarApp::share(League league) { return !this->flag_inflight_ && BoardApp::share(league); }

void NascarApp::flag_take_(bool ok, int64_t now) {
  this->flag_inflight_ = false;
  const Racing &g = this->snap_.race;
  const int f = ok ? nascar_feed_flag(this->p_feed_, this->snap_.period, g.laps) : -1;
  // Backs off to 8 minutes; stale after 3
  this->flag_wait_ = ok ? 30 : (uint16_t) std::min(480, this->flag_wait_ * 2);
  if (f < 0) {
    this->flag_stale_(now);
    return;
  }
  // New race, long gap or finish: no cue
  const bool quiet = this->p_feed_.race != this->flag_race_ || now - this->flag_ok_ > 3 * 60 || f == 'C';
  this->flag_race_ = this->p_feed_.race;
  this->flag_ok_ = now;
  const char flag = f == 'C' ? 0 : (char) f;
  if (flag == this->flag_)
    return;
  this->flag_ = this->snap_.race.flag = flag;
  if (quiet)
    this->cues_.was.flag = this->cue_view_().flag;
  else
    this->cue_check_(now);
}

void NascarApp::header_filter_(JsonDocument &f) const { detail::fill_racing_filter_ext(f); }
void NascarApp::calendar_filter_(JsonDocument &f) const { detail::fill_racing_calendar_filter(f); }

int NascarApp::header_parse_(JsonObjectConst root) {
  for (size_t k = 0; k < kFollowMax; k++)
    this->p_ext_.want[k] = this->prefs_.follow[k].id;
  this->p_snap_.clear();
  return detail::racing_from_doc(root, this->p_snap_, &this->p_ext_);
}

int NascarApp::calendar_parse_(JsonObjectConst root, int64_t now) {
  this->p_next_ = GolfNext{};
  return detail::racing_next_from_doc(root, now, this->cal_after_, this->cal_after_start_, this->p_next_);
}

void NascarApp::header_take_(int64_t /*now*/) {
  if (this->found_ > 0)
    this->snap_ = std::move(this->p_snap_);
  else
    this->snap_.clear();
  // ESPN's NASCAR flag is unproven: NASCAR's own feed's
  const bool racing = this->snap_.race.phase == RacePhase::LIVE && this->snap_.race.kind == RaceKind::RACE;
  if (!racing)
    this->flag_ = 0;
  this->snap_.race.flag = this->flag_;
  for (size_t k = 0; k < kFollowMax; k++) {
    this->ext_.follow[k] = this->p_ext_.follow[k];
    this->ext_.follow_x[k] = this->p_ext_.follow_x[k];
  }
  memcpy(this->ext_.rows_x, this->p_ext_.rows_x, sizeof(this->ext_.rows_x));
  if (this->p_ext_.n_field > 0) {
    memcpy(this->ext_.field, this->p_ext_.field, sizeof(this->ext_.field));
    this->ext_.n_field = this->p_ext_.n_field;
  }
  const Racing &g = this->snap_.race;
  if (g.phase != RacePhase::FINAL || g.kind != RaceKind::RACE)
    return;
  const RaceRow *win = nullptr;
  uint16_t led = 0;
  for (size_t i = 0; i < g.rows.size(); i++)
    if (g.rows[i].winner && win == nullptr) {
      win = &g.rows[i];
      led = i < kRaceRows ? this->ext_.rows_x[i].laps_led : 0;
    }
  if (win == nullptr)
    return;
  LbWin &x = this->won_;
  x = LbWin{};
  x.valid = true;
  GolfRow::put(x.event, sizeof(x.event), racing_event_name(this->snap_.game_name, sizeof(x.event) - 1));
  GolfRow::put(x.winner, sizeof(x.winner), racing_name_fit(win->name, sizeof(x.winner) - 1));
  std::string line = win->num[0] != '\0' ? "#" + std::string(win->num) : std::string();
  if (led > 0)
    line += (line.empty() ? "Led " : ", led ") + std::to_string(led) + " laps";
  GolfRow::put(x.line, sizeof(x.line), line);
  GolfRow::put(x.num, sizeof(x.num), win->num);
  const size_t wi = (size_t) (win - g.rows.data());
  x.make = wi < kRaceRows ? this->ext_.rows_x[wi].make : 0;
  for (const RaceRow &r : g.rows) {
    if (&r == win || x.n_top >= 4)
      continue;
    const size_t ri = (size_t) (&r - g.rows.data());
    x.top_make[x.n_top] = ri < kRaceRows ? this->ext_.rows_x[ri].make : 0;
    GolfRow::put(x.top_l[x.n_top], sizeof(x.top_l[0]), racing_pos_text(r) + " " + r.name);
    GolfRow::put(x.top_r[x.n_top], sizeof(x.top_r[0]), r.num[0] != '\0' ? "#" + std::string(r.num) : "");
    x.n_top++;
  }
}

bool NascarApp::read_older_() const { return racing_read_is_older(this->snap_, this->p_snap_); }

uint32_t NascarApp::header_poll_ms_(int64_t now) const {
  return this->snap_.valid ? racing_poll_ms(this->snap_, now) : 30 * 60 * 1000;
}

bool NascarApp::has_board_() const {
  const RacePhase p = this->snap_.race.phase;
  return this->snap_.valid && !this->snap_.race.rows.empty() &&
         (p == RacePhase::LIVE || p == RacePhase::BREAK || p == RacePhase::FINAL);
}

bool NascarApp::live_() const {
  return this->snap_.race.phase == RacePhase::LIVE || this->snap_.race.phase == RacePhase::BREAK;
}

bool NascarApp::final_recent_(int64_t now) const {
  return this->snap_.race.phase == RacePhase::FINAL && now - this->snap_.race.race_epoch <= 2 * kDay;
}

bool NascarApp::needs_calendar_() const {
  return !this->snap_.valid || this->snap_.race.phase == RacePhase::FINAL ||
         this->snap_.race.phase == RacePhase::OFF;
}

size_t NascarApp::following_() const {
  size_t n = 0;
  for (const RaceRowExt &x : this->ext_.follow_x)
    n += this->followed_(x.id) ? 1 : 0;
  return n;
}

const FieldName *NascarApp::field_(size_t &n) const {
  n = this->ext_.n_field;
  return this->ext_.field;
}

void NascarApp::follow_state_(JsonObject o, size_t k) const {
  for (size_t i = 0; i < kFollowMax; i++) {
    const RaceRow &r = this->ext_.follow[i];
    const RaceRowExt &x = this->ext_.follow_x[i];
    if (x.id != 0 && x.id == this->prefs_.follow[k].id) {
      o["pos"] = racing_pos_text(r);
      if (x.laps_led > 0)
        o["led"] = x.laps_led;
      const std::string d = racing_detail_long(r);
      if (!d.empty())
        o["detail"] = d;
    }
  }
}

void NascarApp::phase_state_(JsonObject out) const {
  const GameSnapshot &s = this->snap_;
  const bool pre = s.valid && s.race.phase == RacePhase::PRE;
  out["phase"] = s.valid ? lb_phase_key(s.race.phase) : "none";
  if (s.valid) {
    out["event"] = s.game_name;
    out["status"] = racing_state_long(s);
  }
  if (pre || this->next_.valid) {
    out["next"] = pre ? s.game_name : this->next_.name;
    out["next_at"] = pre ? (s.race.next_start > 0 ? s.race.next_start : s.kickoff_epoch) : this->next_.start_epoch;
  }
}

void NascarApp::lines_(size_t rows, bool wide, bool follow, BoardLines &l) const {
  if (follow) {
    l.value_narrow = false;
    band_words(l, this->snap_, false);
    if (wide)
      l.title = "Following";
    for (size_t k = 0; k < kFollowMax; k++)
      if (this->followed_(this->ext_.follow_x[k].id) && l.name.size() < rows)
        race_row(l, this->ext_.follow[k], wide, kLbFollowInk);
    return;
  }
  l = racing_lines(this->snap_, wide);
  band_words(l, this->snap_, wide);
  const std::vector<RaceRow> &all = this->snap_.race.rows;
  for (size_t i = l.name.size(); i < all.size() && i < rows; i++)
    race_row(l, all[i], wide, all[i].winner ? kGold : kWhite);
  bool shown[kFollowMax]{};
  for (size_t i = 0; i < l.name.size(); i++)
    for (size_t k = 0; k < kFollowMax; k++)
      if (this->followed_(this->ext_.rows_x[i].id) && this->ext_.follow_x[k].id == this->ext_.rows_x[i].id) {
        shown[k] = true;
        if (!all[i].winner)
          l.name_color[i] = (int) kLbFollowInk;
      }
  // One followed further back takes the last row
  for (size_t k = 0; k < kFollowMax && l.name.size() == rows && rows > 1 && rows <= kGolfBoardRows; k++) {
    const RaceRow &r = this->ext_.follow[k];
    if (shown[k] || !this->followed_(this->ext_.follow_x[k].id))
      continue;
    drop_row(l);
    race_row(l, r, wide, kLbFollowInk);
    break;
  }
}

std::string NascarApp::strip_line_(size_t k, size_t chars) const {
  const RaceRow &r = this->ext_.follow[k];
  const uint16_t led = this->ext_.follow_x[k].laps_led;
  if (!this->followed_(this->ext_.follow_x[k].id))
    return "";
  std::string s = racing_pos_text(r) + " " + r.name;
  if (r.num[0] != '\0')
    s += " #" + std::string(r.num);
  const std::string d = racing_detail_text(r);
  if (!d.empty())
    s += " " + d;
  if (led > 0)
    s += " led " + std::to_string(led);
  return f1_fit(s, chars);
}

void NascarApp::band_(LbCard c, int w, int h, AppFrame &out) const {
  if (c != LbCard::FOLLOW)
    return;
  out.fills.push_back(AppFill{0, 0, (int16_t) w, 8, 0x181818});
  out.fills.push_back(AppFill{0, 0, 2, 8, 0x808080});
  // Each followed row's maker beside it
  const bool tall = tall_board(w, h), wide = w >= 128;
  if (!wide)
    return;
  const int bx = w > 128 ? (w - 128) / 2 : 0;
  size_t row = 0;
  const RaceRow *who[kFollowMax] = {};
  uint8_t make[kFollowMax] = {};
  for (size_t k = 0; k < kFollowMax; k++)
    if (this->followed_(this->ext_.follow_x[k].id) && row < out.rows.name.size()) {
      const int y = (tall ? 12 + 12 * (int) row : 8 + 8 * (int) row) + 1;
      out.fills.push_back(AppFill{(int16_t) bx, (int16_t) y, 2, 7, nascar_make_color(this->ext_.follow_x[k].make)});
      who[row] = &this->ext_.follow[k];
      make[row] = this->ext_.follow_x[k].make;
      row++;
    }
  // Badges in row order; 64 rows: right of the rows
  const int y = (tall ? 12 + 12 * (int) row : 8 + 8 * (int) row) + 2;
  const int n = (int) row, room = tall ? 128 : 64;
  const int px = n > 0 ? std::min({24, (tall ? 86 : 55) - y, room / n - 3}) : 0;
  if (px < 14)
    return;
  int x = tall ? 2 : bx + 128 - n * (px + 3) + 1;
  for (size_t i = 0; i < row; i++, x += px + 3) {
    if (who[i]->num[0] == '\0')
      continue;
    race_logo(out, x, y, px, nascar_badge_url, who[i]->num, 0, px >= 20 ? BoardFont::S12 : BoardFont::S8,
              nascar_make_color(make[i]), "#" + std::string(who[i]->num));
    out.fills.push_back(AppFill{(int16_t) x, (int16_t) (y + px + 1), (int16_t) px, 1, nascar_make_color(make[i])});
  }
}

static uint8_t nascar_state(const GameSnapshot &s) {
  const RacePhase p = s.race.phase;
  if (p == RacePhase::LIVE && s.race.flag != 0)
    return s.race.flag == 'Y' ? kTrackYellow : kTrackRed;
  return p == RacePhase::FINAL ? kTrackDone : p == RacePhase::BREAK ? kTrackRed : kTrackGreen;
}

size_t NascarApp::track_cars_(uint32_t *colors, uint16_t &follow) const {
  const std::vector<RaceRow> &all = this->snap_.race.rows;
  const size_t n = std::min(all.size(), kRaceRows);
  follow = 0;
  bool shown[kFollowMax]{};
  for (size_t i = 0; i < n; i++) {
    const RaceRowExt &x = this->ext_.rows_x[i];
    colors[i] = nascar_make_color(x.make);
    if (!this->followed_(x.id))
      continue;
    follow |= (uint16_t) (1u << i);
    for (size_t k = 0; k < kFollowMax; k++)
      shown[k] = shown[k] || this->ext_.follow_x[k].id == x.id;
  }
  // One followed further back takes the last car
  for (size_t k = 0; k < kFollowMax && n == kRaceRows; k++)
    if (!shown[k] && this->followed_(this->ext_.follow_x[k].id)) {
      colors[n - 1] = nascar_make_color(this->ext_.follow_x[k].make);
      follow |= (uint16_t) (1u << (n - 1));
      break;
    }
  return n;
}

bool NascarApp::race_frame_(int w, int h, int64_t now, AppFrame &out) const {
  const GameSnapshot &s = this->snap_;
  const bool tall = tall_board(w, h);
  const uint8_t state = nascar_state(s);
  const bool scene = this->anim_on();
  const RaceLayout L = race_layout(w, h, scene, false);
  const bool on = racing_on_track(s, now), turn = w < 128 && scene && on && race_track_turn(now);
  if (w < 128 && scene && on)
    this->turn_ms_ = race_turn_left(now) * 1000;
  // One panel: the caution's word, its lap left out
  const bool caution = w < 128 && state == kTrackYellow;
  std::string status = caution ? "Caution" : f1_fit(nascar_status_text(s), w < 128 ? 12 : (size_t) (w - 2) / 5);
  auto room = [w](const std::string &t) {
    return w < 128 ? (size_t) 0 : (size_t) std::max(0, (w - 10 - 5 * (int) t.size()) / 5);
  };
  std::string name = racing_event_name(s.game_name, room(status));
  // The venue cut short: the caution's lap gives way
  if (w >= 128 && state == kTrackYellow && name != racing_event_name(s.game_name, 64)) {
    status = "Caution";
    name = racing_event_name(s.game_name, room(status));
  }
  race_band(out, w, name, status, state, s.race.kind == RaceKind::RACE, s.period, s.race.laps);
  const std::vector<RaceRow> &all = s.race.rows;
  uint32_t colors[kRaceRows];
  uint16_t follow = 0;
  const size_t n = this->track_cars_(colors, follow);
  AppBox box = turn ? AppBox{0, 10, (int16_t) w, 45} : L.scene;
  if (box.w > 0)
    race_sky(out.sky, box, track_of_venue(s.venue), (uint8_t) (state | kTrackByPos), colors, nullptr, (int) n, follow,
             this->name_(), now);
  if (turn)
    return true;
  // Rows; strip lines under the table on full screen
  const size_t strip = tall && !scene ? this->following_() : 0;
  const size_t rows = strip > 0 ? 8 : L.rows;
  std::vector<RaceLine> lines;
  bool shown[kFollowMax]{};
  int32_t led[kRaceRows] = {};
  uint32_t bar[kRaceRows] = {};
  auto line = [&](const RaceRow &r, const RaceRowExt &x, uint32_t name_color) {
    const uint8_t make = x.make;
    if (lines.size() < kRaceRows) {
      led[lines.size()] = x.laps_led;
      bar[lines.size()] = nascar_make_color(make);
    }
    RaceLine l;
    l.pos = racing_pos_text(r);
    l.bar = nascar_make_color(make);
    l.name = racing_name_fit(r.name, L.narrow ? 10 : 11);
    l.name_color = name_color;
    l.value = detail::cut(r.num, 3);
    l.detail = L.narrow ? std::string() : racing_detail_text(r);
    lines.push_back(std::move(l));
  };
  for (size_t i = 0; i < n && i < rows; i++) {
    const RaceRowExt &x = this->ext_.rows_x[i];
    bool fo = false;
    for (size_t k = 0; k < kFollowMax; k++)
      if (this->followed_(x.id) && this->ext_.follow_x[k].id == x.id)
        shown[k] = fo = true;
    line(all[i], x, all[i].winner ? kGold : fo ? kLbFollowInk : kWhite);
  }
  // One followed further back takes the last row
  for (size_t k = 0; k < kFollowMax && lines.size() == rows && rows > 1 && strip == 0; k++) {
    if (shown[k] || !this->followed_(this->ext_.follow_x[k].id))
      continue;
    lines.pop_back();
    line(this->ext_.follow[k], this->ext_.follow_x[k], kLbFollowInk);
    break;
  }
  race_rows(out, lines, L.rows_x, L.rows_y, L.pitch, L.rows_w, L.narrow);
  // 256 wide: each car's laps led as a bar
  if (L.bars_x > 0 && s.race.kind == RaceKind::RACE)
    race_gap_bars(out, L, led, bar, std::min(lines.size(), kRaceRows));
  int y = L.rows_y + L.pitch * (int) rows + 2;
  for (size_t k = 0; k < kFollowMax && strip > 0 && y + 8 <= 120; k++) {
    const std::string t = this->strip_line_(k, (size_t) (w - 4) / 5);
    if (t.empty())
      continue;
    put_text(out, 2, y, w - 4, BoardFont::S8, AppAlign::LEFT, kLbFollowInk, t);
    y += 8;
  }
  return true;
}

void NascarApp::scene_fill_(LbCard c, AppSky &k) const {
  const GameSnapshot &s = this->snap_;
  if (c == LbCard::NEXT) {
    const bool pre = s.valid && s.race.phase == RacePhase::PRE;
    k.track = track_of_venue(pre ? s.venue : this->next_.name);
    k.race = kTrackPace;
    return;
  }
  k.track = track_of_venue(s.venue);
  k.race = (uint8_t) ((c == LbCard::FOLLOW ? nascar_state(s) : kTrackDone) | kTrackByPos);
  uint32_t colors[kRaceRows];
  uint16_t follow = 0;
  const size_t n = std::min(this->track_cars_(colors, follow), (size_t) kTrackCars);
  for (size_t i = 0; i < n; i++)
    k.car[i] = rgb565(colors[i]);
  k.cars = (uint8_t) n;
  k.follow = c == LbCard::FOLLOW ? follow : 0;
}

LbNext NascarApp::next_card_(int64_t now, int w) const {
  LbNext n;
  const GameSnapshot &s = this->snap_;
  const size_t max = (size_t) (w - 4) / 6 * 2;
  if (s.valid && s.race.phase == RacePhase::PRE) {
    const int64_t start = s.race.next_start > 0 ? s.race.next_start : s.kickoff_epoch;
    n.name = racing_event_name(s.game_name, max);
    n.venue = s.venue;
    n.when = racing_when(app_local(start), app_local(now));
    n.count = f1_countdown(start - now, 8);
    n.count_color = start - now <= 3600 ? kAmber : kWhite;
  } else if (this->next_.valid) {
    // The calendar's times run off: its day alone
    n.name = racing_event_name(this->next_.name, max);
    n.when = golf_dates(app_local(this->next_.start_epoch), app_local(this->next_.end_epoch));
    n.count = day_label(app_local(this->next_.start_epoch), app_local(now));
  } else {
    return n;
  }
  n.valid = true;
  return n;
}

std::string NascarApp::ticker_(LbCard c, int64_t now) const {
  const GameSnapshot &s = this->snap_;
  std::string t;
  if (c == LbCard::FOLLOW) {
    for (size_t k = 0; k < kFollowMax; k++)
      if (this->followed_(this->ext_.follow_x[k].id))
        detail::add_part(t, nascar_follow_text(this->ext_.follow[k], this->ext_.follow_x[k]));
    return t;
  }
  const bool pre = s.valid && s.race.phase == RacePhase::PRE;
  if (c == LbCard::LIVE || c == LbCard::FINAL || pre) {
    const std::string when = s.race.next_start > 0 ? racing_when(app_local(s.race.next_start), app_local(now)) : "";
    t = racing_status_text(s, TickerOptions{}, when);
  }
  if (!pre && this->next_.valid)
    detail::add_part(t, "Next race: " + racing_event_name(this->next_.name, 40) + ", " +
                            golf_dates(app_local(this->next_.start_epoch), app_local(this->next_.end_epoch)));
  if ((c == LbCard::NEXT || c == LbCard::LAST) && this->won_.valid)
    detail::add_part(t, "Last: " + std::string(this->won_.event) + ", " + this->won_.winner + " won");
  return t.empty() ? std::string("NASCAR") : t;
}

static void cue_row(CueRow &c, uint32_t id, const RaceRow &r, uint8_t make) {
  c.id = id;
  c.known = true;
  c.rgb = nascar_make_color(make);
  GolfRow::put(c.name, sizeof(c.name), r.name);
}

CueView NascarApp::cue_view_() const {
  CueView v;
  const Racing &g = this->snap_.race;
  v.valid = this->snap_.valid && g.kind == RaceKind::RACE;
  v.phase = race_cue_phase(g.phase);
  v.lap = (uint16_t) std::max(0, this->snap_.period);
  v.start = (uint32_t) g.session_start;
  // Stopped after the start: a red flag
  v.held = race_held(g.status);
  v.flag = v.held && v.lap > 0 ? 'R' : g.phase == RacePhase::LIVE ? this->flag_ : 0;
  if (!g.rows.empty() && g.rows[0].place == 1)
    cue_row(v.lead, this->ext_.rows_x[0].id, g.rows[0], this->ext_.rows_x[0].make);
  for (size_t i = 0; i < g.rows.size() && i < kRaceRows; i++)
    if (g.rows[i].winner) {
      cue_row(v.winner, this->ext_.rows_x[i].id, g.rows[i], this->ext_.rows_x[i].make);
      break;
    }
  return v;
}

AnimKind NascarApp::cue_of_(const CueView &prev, const CueView &cur, AppCue *out) const {
  return nascar_cue(prev, cur, this->cues_.lead, out);
}

uint8_t NascarApp::scene_() const { return kSkyTrack; }

}  // namespace espn
