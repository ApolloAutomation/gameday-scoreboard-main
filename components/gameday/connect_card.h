// The connect card: steps, an address, its code
#pragma once

#include <cstdint>
#include <string>

#include "boot_brand.h"
#include "qrcodegen.h"
#include "setup_qr.h"

namespace esphome::gameday {

// Follows the M-1's WLED setup card
enum class CardKind : uint8_t { SETUP, LOST, CANT_JOIN, CONTROL, SET_UP, SIGN_IN };
static const int kCardKinds = 6;

static const int kCodeBufLen = qrcodegen_BUFFER_LEN_FOR_VERSION(1);
// The code's top on one 64x64 card
static const int kCardCodeY = kDogSize - kCodeQuiet - kCodeSize;
// Text percent, beside the full white code
static const int kCardTextPct = 50;
// The address to type stands out more
static const int kCardIpPct = 80;
// Panel brightness while a code shows
static const uint8_t kCardFloor = 220;
// Longest IPv4 address, plus its end
static const int kCardIpLen = 16;

// Brighter for owner-started cards, never outages
inline bool card_floor_wanted(int card, bool code, bool up) {
  const bool outage = card == (int) CardKind::LOST || card == (int) CardKind::SIGN_IN;
  // card < 0: the unplug turn keeps it
  return code && !outage && (up || card < 0);
}

// Version 1 only; false means no code
inline bool connect_qr(const std::string &ip, uint8_t qr[], uint8_t tmp[]) {
  if (ip.empty() || ip.size() >= (size_t) kCardIpLen)
    return false;
  const std::string url = connect_url(ip);
  return qrcodegen_encodeText(url.c_str(), tmp, qr, qrcodegen_Ecc_LOW, 1, 1, qrcodegen_Mask_AUTO, true) &&
         qrcodegen_getSize(qr) == kCodeSize;
}

struct CardLine {
  std::string text;
  uint32_t color{0};
  int y{0};
  int pct{kCardTextPct};
};

// One 64x64 card's lines, in the tiny capitals
struct Card64 {
  CardLine lines[6];
  int n{0};
  int rule_y{-1};
};

inline Card64 card64(CardKind k, const std::string &suffix, const std::string &ip) {
  Card64 c;
  auto add = [&c](const std::string &t, uint32_t color, int y, int pct = kCardTextPct) {
    c.lines[c.n++] = CardLine{t, color, y, pct};
  };
  const uint32_t white = 0xFFFFFF;
  switch (k) {
    case CardKind::CONTROL:
    case CardKind::SET_UP:
      add("APOLLO PULSE", kBrandLight, 2);
      c.rule_y = 9;
      add(k == CardKind::CONTROL ? "TO CONTROL IT," : "TO SET IT UP,", white, 13);
      add("SCAN OR OPEN", white, 20);
      add(ip, kBrandGreen, 28, kCardIpPct);
      break;
    case CardKind::SIGN_IN:
      add("WI-FI NEEDS", kBrandOrange, 1);
      add("A SIGN-IN PAGE", white, 7);
      add("TO CHANGE WI-FI", white, 15);
      add("SCAN OR OPEN", white, 21);
      add(ip, kBrandGreen, 28, kCardIpPct);
      break;
    default: {
      // A header line pushes the steps up
      int y = 2;
      if (k != CardKind::SETUP) {
        add(k == CardKind::LOST ? "WI-FI LOST" : "CAN'T JOIN", kBrandOrange, 0);
        y = 6;
      }
      add("1 JOIN WI-FI", white, y);
      add("APOLLO PULSE", kBrandLight, y + 6);
      add(suffix, kBrandLight, y + 12);
      add("2 SCAN OR OPEN", white, y + (k == CardKind::SETUP ? 20 : 18));
      add(ip, kBrandGreen, y + (k == CardKind::SETUP ? 26 : 24), kCardIpPct);
      break;
    }
  }
  return c;
}

// Beside the code, four lines; chars fit a line
struct CardWide {
  std::string l[4];
};

inline CardWide card_wide(CardKind k, const std::string &suffix, const std::string &ip, const std::string &host,
                          int chars) {
  CardWide w;
  switch (k) {
    case CardKind::CONTROL:
    case CardKind::SET_UP: {
      w.l[0] = k == CardKind::CONTROL ? "To control it, open" : "To set it up, open";
      w.l[1] = ip;
      w.l[2] = "or scan the code";
      // The .local name only on a line of its own
      const std::string local = "or " + host + ".local";
      w.l[3] = !host.empty() && (int) local.size() <= chars ? local : "on the same Wi-Fi";
      break;
    }
    case CardKind::SIGN_IN:
      w.l[0] = "Wi-Fi needs";
      w.l[1] = "sign-in";
      w.l[2] = "use home or";
      w.l[3] = "a hotspot";
      break;
    default:
      w.l[0] = k == CardKind::SETUP ? "1 Join Wi-Fi" : k == CardKind::LOST ? "Wi-Fi lost. 1 Join" : "Can't join. 1 Join";
      w.l[1] = std::string(kHotspotName) + " " + suffix;
      w.l[2] = "2 Open " + ip;
      w.l[3] = "or scan the code";
      break;
  }
  return w;
}

// White modules, one px each, at (x, y)
inline void paint_code(::espn::Px565 &p, int x, int y, const uint8_t qr[]) {
  const uint16_t on = ::espn::rgb565(0xFFFFFF);
  for (int j = 0; j < kCodeSize; j++)
    for (int i = 0; i < kCodeSize; i++)
      if (qrcodegen_getModule(qr, i, j))
        p.put(x + i, y + j, on);
}

// kind < 0: the code alone, centered; qr null: none
inline void paint_connect(::espn::Px565 &p, int kind, const std::string &suffix, const std::string &ip,
                          const uint8_t *qr) {
  p.fill(0, 0, p.w, p.h, ::espn::rgb565(kBootBg));
  if (kind < 0 || kind >= kCardKinds) {
    if (qr != nullptr)
      paint_code(p, (p.w - kCodeSize) / 2, (p.h - kCodeSize) / 2, qr);
    return;
  }
  const Card64 c = card64((CardKind) kind, suffix, ip);
  for (int i = 0; i < c.n; i++) {
    const CardLine &l = c.lines[i];
    const int w = ::espn::px_text_w(l.text.c_str(), 1);
    ::espn::px_text(p, (kDogSize - w) / 2, l.y, l.text.c_str(), ::espn::rgb565(::espn::dim_rgb(l.color, l.pct)), 1);
  }
  if (c.rule_y >= 0)
    p.hline(4, c.rule_y, kDogSize - 8, ::espn::rgb565(::espn::dim_rgb(kBrandOrange, kCardTextPct)));
  if (qr != nullptr)
    paint_code(p, (kDogSize - kCodeSize) / 2, kCardCodeY, qr);
}

}  // namespace esphome::gameday
