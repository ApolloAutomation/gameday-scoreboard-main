// Apollo Pulse's start-up screen: Apollo's logo, the layouts.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "boot_brand.h"
#include "boot_render.h"
#include "connect_card.h"
#include "guard.h"

using namespace espn;
using namespace esphome::gameday;

namespace {

int checks = 0;
int failures = 0;

#define BCHECK(cond, ...)                         \
  do {                                            \
    checks++;                                     \
    if (!(cond)) {                                \
      failures++;                                 \
      printf("FAIL %s:%d: ", __FILE__, __LINE__); \
      printf(__VA_ARGS__);                        \
      printf("\n");                               \
    }                                             \
  } while (0)

std::vector<uint16_t> dog_px() {
  std::vector<uint16_t> buf((size_t) kDogSize * kDogSize, 0x1234);
  Px565 p;
  p.px = buf.data();
  p.w = p.h = p.stride = kDogSize;
  p.clip = PxBox{0, 0, kDogSize, kDogSize};
  paint_apollo(p);
  return buf;
}

int r8(uint16_t c) { return (c >> 11) * 255 / 31; }
int g8(uint16_t c) { return ((c >> 5) & 63) * 255 / 63; }
int b8(uint16_t c) { return (c & 31) * 255 / 31; }
bool near(uint16_t c, uint32_t rgb, int tol) {
  return abs(r8(c) - (int) (rgb >> 16)) <= tol && abs(g8(c) - (int) ((rgb >> 8) & 255)) <= tol &&
         abs(b8(c) - (int) (rgb & 255)) <= tol;
}

void test_art() {
  BCHECK(kApolloBg == kBootBg, "apollo_logo.h laid on today's background: rerun build_apollo.py");
  BCHECK(kApolloH == kDogSize && kApolloW > 40 && kApolloW <= kDogSize, "Apollo %dx%d in his box", kApolloW,
         kApolloH);
  const int n = (int) (sizeof kApolloPal / sizeof kApolloPal[0]);
  for (uint8_t i : kApolloPx)
    BCHECK(i < n, "index %d past the palette", i);

  const std::vector<uint16_t> px = dog_px();
  auto at = [&](int x, int y) { return px[(size_t) y * kDogSize + x]; };
  const uint16_t bg = rgb565(kBootBg);
  BCHECK(std::count(px.begin(), px.end(), (uint16_t) 0x1234) == 0, "every pixel painted");
  for (int c : {0, kDogSize - 1})
    for (int r : {0, kDogSize - 1})
      BCHECK(at(c, r) == bg, "corner %d,%d background", c, r);
  for (int y = 0; y < kDogSize; y++)
    for (int x = 0; x < (kDogSize - kApolloW) / 2; x++)
      BCHECK(at(x, y) == bg && at(kDogSize - 1 - x, y) == bg, "background beside him at row %d", y);

  // The logo's own colors
  int orange = 0, charcoal = 0, tongue = 0, ink = 0;
  for (uint16_t c : px) {
    orange += near(c, 0xD47C3D, 12);
    charcoal += near(c, 0x3D3D3B, 12);
    tongue += near(c, 0xAE4144, 12);
    ink += near(c, 0x0F0E0C, 12);
  }
  BCHECK(orange > 400 && charcoal > 250 && tongue > 60 && ink > 300, "orange %d charcoal %d tongue %d ink %d", orange,
         charcoal, tongue, ink);

  // An eye's glint each side, in the upper half
  int glint_l = 0, glint_r = 0;
  for (int y = 16; y < 40; y++)
    for (int x = 0; x < kDogSize; x++) {
      const uint16_t c = at(x, y);
      if (r8(c) > 140 && g8(c) > 140 && b8(c) > 140)
        (x < kDogSize / 2 ? glint_l : glint_r)++;
    }
  BCHECK(glint_l >= 1 && glint_r >= 1, "glints left %d right %d", glint_l, glint_r);

  // No white fringe left from the logo's white background
  std::vector<uint8_t> outside((size_t) kDogSize * kDogSize, 0);
  std::vector<int> todo = {0, kDogSize - 1, (kDogSize - 1) * kDogSize, kDogSize * kDogSize - 1};
  while (!todo.empty()) {
    const int i = todo.back();
    todo.pop_back();
    if (outside[i] || px[i] != bg)
      continue;
    outside[i] = 1;
    const int x = i % kDogSize, y = i / kDogSize;
    if (x > 0)
      todo.push_back(i - 1);
    if (x < kDogSize - 1)
      todo.push_back(i + 1);
    if (y > 0)
      todo.push_back(i - kDogSize);
    if (y < kDogSize - 1)
      todo.push_back(i + kDogSize);
  }
  for (int y = 0; y < kDogSize; y++)
    for (int x = 0; x < kDogSize; x++) {
      if (outside[(size_t) y * kDogSize + x])
        continue;
      bool edge = false;
      for (int d = 0; d < 4; d++) {
        const int nx = x + (d == 0) - (d == 1), ny = y + (d == 2) - (d == 3);
        edge |= nx >= 0 && ny >= 0 && nx < kDogSize && ny < kDogSize && outside[(size_t) ny * kDogSize + nx];
      }
      const uint16_t c = at(x, y);
      if (edge)
        BCHECK(!(r8(c) > 140 && g8(c) > 140 && b8(c) > 140), "white fringe at %d,%d", x, y);
    }

  // His ledge: the bar covers it on one panel
  int ledge = 0;
  for (int x = 0; x < kDogSize; x++)
    ledge += r8(at(x, kApolloLedgeY)) + g8(at(x, kApolloLedgeY)) + b8(at(x, kApolloLedgeY)) < 72;
  BCHECK(ledge * 10 >= kApolloW * 9, "the ledge row %d holds %d dark px", kApolloLedgeY, ledge);
  const BootBoxes one = boot_boxes(64, 64, false, true);
  BCHECK(one.bar.y <= kApolloLedgeY && kApolloLedgeY < one.bar.y + one.bar.h && one.bar.y + one.bar.h == kDogSize,
         "one panel's bar %d covers the ledge %d", one.bar.y, kApolloLedgeY);
  BCHECK(one.bar.x <= (kDogSize - kApolloW) / 2 && one.bar.x + one.bar.w >= (kDogSize + kApolloW) / 2,
         "the bar spans the ledge");
}

void test_timing() {
  BCHECK(dog_turn(0, 12345), "no start yet: the dog");
  BCHECK(dog_turn(1000, 1000) && dog_turn(1000, 4999), "opens on the dog for 4 s");
  BCHECK(!dog_turn(1000, 5000) && !dog_turn(1000, 8999), "then the words for 4 s");
  BCHECK(dog_turn(1000, 9000), "and round again");
  BCHECK(dog_turn(0xFFFFF800u, 0x00000100u) && !dog_turn(0xFFFFF800u, 0x00001000u), "survives the millis() wrap");

}

struct Size {
  int w, h;
};
const Size kSizes[] = {{64, 64}, {128, 64}, {192, 64}, {256, 64}, {128, 128}};

void test_boxes() {
  const PxBox none{};
  for (const Size &s : kSizes)
    for (int qr = 0; qr < 2; qr++)
      for (int dog = 0; dog < 4; dog++) {
        const bool tall = dog & 2;
        const BootBoxes b = boot_boxes(s.w, s.h, qr, dog & 1, tall);
        const PxBox scr{0, 0, (int16_t) s.w, (int16_t) s.h};
        const PxBox words = b.mode == BootWords::NONE ? none : PxBox{b.x0, b.y0, b.cw, 64};
        const char *tag = "";
        char buf[64];
        snprintf(buf, sizeof buf, "%dx%d qr %d dog %d tall %d", s.w, s.h, qr, dog & 1, tall);
        tag = buf;
        for (const PxBox &x : {b.dog, b.qr, words, b.bar})
          BCHECK(x.empty() || box_clip(x, scr).w == x.w && box_clip(x, scr).h == x.h, "%s: a box off screen", tag);
        BCHECK(!box_overlap(b.dog, b.qr), "%s: dog and code overlap", tag);
        if (s.w >= 128) {
          BCHECK(!box_overlap(b.dog, words) && !box_overlap(b.qr, words), "%s: words under a box", tag);
          BCHECK(b.cw >= 64, "%s: words %d px", tag, b.cw);
        }
        BCHECK(qr == !b.qr.empty(), "%s: the code shows when up", tag);
        if (qr)
          BCHECK(b.qr.h == 64 && b.qr.w == (s.w < 128 || s.h > 64 ? 64 : kCodeSlotW), "%s: the code's box %dx%d", tag,
                 b.qr.w, b.qr.h);
        // The words' longest lines fit their column
        const bool split = boot_title_split(b.mode, tall);
        const BoardFont tf = b.mode == BootWords::NARROW ? (tall ? BoardFont::S12 : BoardFont::S8) : BoardFont::S16;
        const int name = (split ? 6 : 12) * font_px(tf);
        if (b.mode != BootWords::NONE) {
          BCHECK(name <= b.cw, "%s: APOLLO PULSE %d px in %d", tag, name, b.cw);
          BCHECK(12 * 5 <= b.cw - 4, "%s: Apollo Pulse and reconnecting fit", tag);
          // Two clear rows each side of the bar
          const int ink = b.y0 + boot_title_y(b.mode, tall) + (split ? font_rows(tf) : 0) + font_ink_bottom(tf);
          BCHECK(b.bar.w >= 50 && b.bar.y >= ink + 3, "%s: the bar %d under the name's ink %d", tag, b.bar.y, ink);
          for (int i = 0; i < 4; i++) {
            const int y = boot_line_y(b.mode, i, tall);
            const BoardFont lf = i == 1 && b.mode == BootWords::WIDE ? BoardFont::S12 : BoardFont::S8;
            BCHECK(y < 0 || b.y0 + y + font_desc_bottom(lf) < s.h, "%s: line %d inside", tag, i);
            BCHECK(y < 0 || i > 0 || b.bar.y + b.bar.h + 2 <= b.y0 + y + font_ink_top(lf), "%s: line %d off the bar",
                   tag, i);
            BCHECK(i < 3 || !tall || b.mode != BootWords::NARROW || y < 0, "%s: tall holds three lines", tag);
          }
        } else {
          BCHECK(s.w < 128 && ((dog & 1) || qr), "%s: words only give way on one 64x64", tag);
        }
      }
  // Where Apollo goes
  BCHECK(boot_boxes(64, 64, false, true).mode == BootWords::NONE, "64: the dog's turn fills it");
  BCHECK(boot_boxes(64, 64, true, true).dog.empty(), "64: never with the code");
  BCHECK(boot_boxes(128, 64, false, true).mode == BootWords::BESIDE, "128: name beside him");
  BCHECK(boot_boxes(128, 64, true, true).dog.empty() && boot_boxes(128, 64, true, true).qr.x == 0,
         "128: the code takes his place");
  BCHECK(boot_boxes(64, 64, true, false).mode == BootWords::NONE, "64: the card paints its own words");
  const BootBoxes w2 = boot_boxes(128, 64, true, true);
  BCHECK(w2.x0 == kCodeSlotW && w2.cw == 128 - kCodeSlotW && w2.mode == BootWords::WIDE, "128 with the code");
  const BootBoxes w3 = boot_boxes(192, 64, true, true);
  BCHECK(w3.dog.x == 0 && w3.qr.x == 64 && w3.x0 == 64 + kCodeSlotW && w3.mode == BootWords::WIDE,
         "192 with the code");
  BCHECK(boot_boxes(192, 64, false, true).mode == BootWords::WIDE, "192: wide words beside him");
  const BootBoxes w4 = boot_boxes(256, 64, true, true);
  BCHECK(w4.qr.x == 64 && w4.x0 == 64 + kCodeSlotW && w4.cw == 192 - kCodeSlotW && w4.mode == BootWords::WIDE,
         "256 with the code");
  const BootBoxes q = boot_boxes(128, 128, true, true);
  BCHECK(q.qr.x == 32 && q.qr.y == 0 && q.dog.empty() && q.y0 == 64, "2x2: the code on top");
  BCHECK(boot_boxes(128, 128, false, false).y0 == 32, "2x2 countdown centered");
  BCHECK(!boot_words_wide(64, 64) && !boot_words_wide(128, 64) && boot_words_wide(192, 64) &&
             boot_words_wide(128, 128),
         "wide words where 128 px stay beside him");
  BCHECK(!boot_words_wide(64, 64, 3) && boot_words_wide(128, 64, 3) && boot_words_wide(256, 64, 3),
         "Updating keeps its wide words on 128x64");
  // Four lines never sit beside him
  BCHECK(!boot_dog_wanted(128, 64, 3, false, 1, 1) && boot_dog_wanted(192, 64, 3, false, 1, 1),
         "the address keeps four lines");
  BCHECK(!boot_dog_wanted(64, 64, 2, false, 1, 1) && boot_dog_wanted(64, 64, 1, false, 1, 1) &&
             !boot_dog_wanted(64, 64, 1, true, 1, 1),
         "one 64x64: turns only on a busy screen with no code");
}

// Where the code lands, as boot_render paints it
PxBox code_at(const BootBoxes &b, int w) {
  if (w < 128)
    return PxBox{(int16_t) (b.qr.x + (kDogSize - kCodeSize) / 2), (int16_t) (b.qr.y + kCardCodeY), kCodeSize, kCodeSize};
  return PxBox{(int16_t) (b.qr.x + (b.qr.w - kCodeSize) / 2), (int16_t) (b.qr.y + (b.qr.h - kCodeSize) / 2), kCodeSize,
               kCodeSize};
}

void test_screens() {
  const ReviewFonts fonts;
  const char *busy[4] = {"", "Looking up", "scores", ""};
  const char *const ips[] = {"1.1.1.1", "192.168.1.50", "255.255.255.255"};
  for (const Size &s : kSizes)
    for (int card = -1; card < kCardKinds; card++)
      for (int dog = 0; dog < 4; dog++)
        for (const char *ip : ips) {
          BootShot shot;
          shot.w = s.w;
          shot.h = s.h;
          memcpy(shot.lines, busy, sizeof busy);
          shot.card = card;
          shot.ip = card < 0 && ip != ips[1] ? "" : ip;
          shot.dog = dog;
          shot.pct = 100;
          const Canvas cv = boot_render(shot, fonts);
          const double d = boot_drive(cv);
          BCHECK(d < 0.15, "%dx%d card %d dog %d: drives %.3f of full white", s.w, s.h, card, dog, d);
          const BootUp u = boot_up(shot);
          if (!u.up || !u.code)
            continue;
          // Four dark px round the code, all inside the panel
          const BootBoxes b = boot_boxes(s.w, s.h, true, boot_dog_wanted(s.w, s.h, dog, true, 1, 1));
          const PxBox c = code_at(b, s.w);
          BCHECK(c.x >= kCodeQuiet && c.y >= kCodeQuiet && c.x + c.w + kCodeQuiet <= s.w &&
                     c.y + c.h + kCodeQuiet <= s.h,
                 "%dx%d %s: the code and its margin inside", s.w, s.h, ip);
          int lit = 0;
          for (int y = c.y - kCodeQuiet; y < c.y + c.h + kCodeQuiet; y++)
            for (int x = c.x - kCodeQuiet; x < c.x + c.w + kCodeQuiet; x++) {
              if (x < 0 || y < 0 || x >= s.w || y >= s.h)
                continue;
              const uint16_t px = cv.px[(size_t) y * cv.w + x];
              const bool in = x >= c.x && x < c.x + c.w && y >= c.y && y < c.y + c.h;
              if (!in)
                BCHECK(px == 0, "%dx%d card %d: margin lit at %d,%d", s.w, s.h, card, x, y);
              else
                BCHECK(px == 0 || px == 0xFFFF, "%dx%d: code px %04x at %d,%d", s.w, s.h, px, x, y);
              lit += in && px == 0xFFFF;
            }
          BCHECK(lit > 100, "%dx%d %s: the code is drawn, %d px", s.w, s.h, ip, lit);
        }
}

// Each card line fits, the longest address and name included
void test_card_text() {
  const std::string ip = "255.255.255.255", suffix = "ffffff", host = "gameday-ffffff";
  for (int k = 0; k < kCardKinds; k++) {
    const Card64 c = card64((CardKind) k, suffix, k <= (int) CardKind::CANT_JOIN ? kHotspotIp : ip);
    BCHECK(c.n >= 4, "card %d: %d lines", k, c.n);
    int bottom = -1;
    for (int i = 0; i < c.n; i++) {
      const CardLine &l = c.lines[i];
      BCHECK(px_text_w(l.text.c_str(), 1) <= kDogSize - 2, "card %d: %s is %d px", k, l.text.c_str(),
             px_text_w(l.text.c_str(), 1));
      for (char ch : l.text)
        BCHECK(font3x5_has(ch), "card %d: no glyph for %c", k, ch);
      BCHECK(l.y > bottom && l.y >= 0, "card %d line %d at %d overlaps", k, i, l.y);
      if (c.rule_y > bottom && c.rule_y < l.y)
        bottom = c.rule_y;
      BCHECK(c.rule_y < 0 || c.rule_y < l.y - 1 || c.rule_y > l.y + 5, "card %d: the rule on line %d", k, i);
      bottom = l.y + 4;
    }
    BCHECK(bottom + kCodeQuiet < kCardCodeY, "card %d: words end %d, code at %d", k, bottom, kCardCodeY);
  }
  BCHECK(kCardCodeY + kCodeSize + kCodeQuiet <= kDogSize, "64: the code's bottom margin");
  for (const Size &s : kSizes) {
    if (s.w < 128)
      continue;
    const BootBoxes b = boot_boxes(s.w, s.h, true, boot_dog_wanted(s.w, s.h, 2, true, 1, 1));
    BCHECK(b.mode == BootWords::WIDE, "%dx%d: the card's words wide", s.w, s.h);
    const int room = b.cw - 4;
    for (int k = 0; k < kCardKinds; k++) {
      // Off Wi-Fi the hotspot's own address
      const bool hotspot = k <= (int) CardKind::CANT_JOIN;
      const CardWide w = card_wide((CardKind) k, suffix, hotspot ? kHotspotIp : ip, host, room / font_px(BoardFont::S8));
      for (int i = 0; i < 4; i++)
        BCHECK((int) w.l[i].size() * font_px(BoardFont::S8) <= room, "%dx%d card %d: %s in %d px", s.w, s.h, k,
               w.l[i].c_str(), room);
      if (k == (int) CardKind::CONTROL)
        BCHECK(w.l[3].find(".local") == std::string::npos || (int) w.l[3].size() * 5 <= room,
               "%dx%d: the .local name on a line of its own", s.w, s.h);
    }
  }
  // Wide enough: the .local name; narrow: none
  BCHECK(card_wide(CardKind::CONTROL, "2f6a70", "192.168.1.50", "gameday-2f6a70", 31).l[3] ==
             "or gameday-2f6a70.local",
         "the name where it fits");
  BCHECK(card_wide(CardKind::CONTROL, "2f6a70", "192.168.1.50", "gameday-2f6a70", 19).l[3] == "on the same Wi-Fi",
         "no split name");
  BCHECK(card_wide(CardKind::SETUP, "2f6a70", "192.168.4.1", "", 19).l[1] == "Apollo Pulse 2f6a70",
         "the hotspot's whole name");
}

// No address: words only, never a code
void test_no_code() {
  const ReviewFonts fonts;
  for (const Size &s : kSizes)
    for (int k = 0; k < kCardKinds; k++) {
      BootShot shot;
      shot.w = s.w;
      shot.h = s.h;
      shot.card = k;
      shot.ip = "";
      const Canvas cv = boot_render(shot, fonts);
      int white = 0;
      for (uint16_t px : cv.px)
        white += px == 0xFFFF;
      BCHECK(white == 0, "%dx%d card %d: %d code px without an address", s.w, s.h, k, white);
      BCHECK(!boot_up(shot).code, "%dx%d: no code", s.w, s.h);
    }
  uint8_t qr[kCodeBufLen], tmp[kCodeBufLen];
  BCHECK(!connect_qr("", qr, tmp), "empty: no code");
}

// A shown code's brightness floor
void test_card_floor() {
  BCHECK(card_brightness(128, 128, kCardFloor, 0, false) == kCardFloor, "raised to the floor");
  BCHECK(card_brightness(240, 240, kCardFloor, 0, false) == 240, "never lowered");
  BCHECK(card_brightness(40, 128, kCardFloor, 0, false) == 40, "night or idle dimming kept");
  BCHECK(card_brightness(128, 128, kCardFloor, 1, false) == 128, "not while heat limits it");
  BCHECK(card_brightness(128, 128, kCardFloor, 0, true) == 128, "not while power limits it");
  BCHECK(card_floor_wanted((int) CardKind::SETUP, true, true), "setup card raises it");
  BCHECK(card_floor_wanted((int) CardKind::CONTROL, true, true), "connected card raises it");
  BCHECK(!card_floor_wanted((int) CardKind::LOST, true, true), "not over a Wi-Fi outage");
  BCHECK(!card_floor_wanted((int) CardKind::SIGN_IN, true, true), "not on a sign-in network");
  BCHECK(card_floor_wanted(-1, true, false), "kept through the unplug turn");
  BCHECK(!card_floor_wanted((int) CardKind::SETUP, false, true), "never without a code");
  BCHECK(!card_floor_wanted((int) CardKind::SETUP, true, false), "never with the card hidden");
}

}  // namespace

int run_boot_brand_tests(int &total_checks) {
  test_art();
  test_timing();
  test_boxes();
  test_screens();
  test_card_text();
  test_no_code();
  test_card_floor();
  total_checks += checks;
  printf("boot brand: %d checks, %d failures\n", checks, failures);
  return failures;
}
