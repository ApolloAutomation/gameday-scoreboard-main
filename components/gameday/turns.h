// Rotate displays: the main board's turns; pure, for host tests.
#pragma once

#include <cstdint>

namespace espn {

// What a display has to show now.
enum class AppContent : uint8_t { NONE = 0, UNREAD, READY };
// Why the rotation does what it does now.
enum class TurnWhy : uint8_t { OFF = 0, RUN, LIVE, HOLD, NIGHT, DIM, PARKED, NONE };

// Displays the saved times hold, 2 bits each.
constexpr int kTurnSlots = 8;
// A pick holds; reads start ahead; an empty one leaves.
constexpr uint32_t kTurnHoldMs = 300000, kTurnWarmMs = 20000, kTurnLoadMs = 20000, kTurnMinMs = 3000;
// The saved flags byte
constexpr uint8_t kTurnsOn = 1, kTurnsChosen = 2;

// Code 0 is 30 s: old panels too
inline uint32_t turn_secs(uint16_t packed, int d) {
  static const uint16_t kSecs[4] = {30, 15, 60, 300};
  return d < 0 || d >= kTurnSlots ? 30 : kSecs[(packed >> (2 * d)) & 3];
}

// -1 refuses anything but the four times.
inline int turn_code(int secs) {
  return secs == 30 ? 0 : secs == 15 ? 1 : secs == 60 ? 2 : secs == 300 ? 3 : -1;
}

inline uint16_t turn_secs_with(uint16_t packed, int d, int code) {
  const int at = 2 * d;
  return (uint16_t) ((packed & ~(3u << at)) | ((unsigned) (code & 3) << at));
}

// The first bit of m after d, wrapping; -1 none.
inline int turn_next(uint16_t m, int d) {
  for (int k = 1; k <= kTurnSlots; k++) {
    const int i = ((d + k) % kTurnSlots + kTurnSlots) % kTurnSlots;
    if ((m >> i) & 1)
      return i;
  }
  return -1;
}

// Memory only: where the rotation is.
struct Turns {
  int8_t cur{0};      // the display on the main board
  int8_t back{-1};    // a live game came during its turn
  int8_t warm{-1};    // up next, reading ahead of its turn
  int8_t next{-1};    // up after cur; -1 none
  int8_t probe{-1};   // unread or skipped, reading to rejoin
  int8_t probed{-1};  // the last probe, for taking turns
  TurnWhy why{TurnWhy::OFF};
  bool hold{false};
  uint32_t since_ms{0}, hold_ms{0}, probe_ms{0}, none_ms{0};
};

// Each second's view of the displays, bit per Display.
struct TurnIn {
  uint16_t elig{0};    // ticked, in the firmware, allowed now
  uint16_t ready{0};   // has something to show
  uint16_t unread{0};  // can't tell until it reads
  uint16_t active{0};  // busy at night, lit under Off or dim
  bool live{false};    // the scoreboard holds the board
  bool night{false}, dim{false};
  bool parked{false};  // nothing moves: page, demo, boot
  bool anim{false};    // a scene or splash plays
  uint32_t now{0};
};

// An owner's pick holds d from now.
inline void turns_hold(Turns &t, int d, uint32_t now) {
  t.cur = (int8_t) d;
  t.hold = true;
  t.hold_ms = t.since_ms = now;
  t.back = t.warm = t.next = -1;
  t.why = TurnWhy::HOLD;
}

// Due at once: a hold ended, or a live game
constexpr uint32_t kTurnDue = 0x40000000u;
// A skipped display's retry: one every 2 minutes
constexpr uint32_t kTurnProbeMs = 120000;
// Board's first read parks the rotation, this long
constexpr uint32_t kTurnBoardMs = 30000;

// Rotation goes on now, after a hold.
inline void turns_resume(Turns &t, uint32_t now) {
  t.hold = false;
  t.since_ms = now - kTurnDue;
  t.why = TurnWhy::RUN;
}

// The state document's word; parked is "page" there.
inline const char *turn_why_key(TurnWhy w) {
  static const char *const kKeys[] = {"off", "run", "live", "hold", "night", "dim", "page", "none"};
  return kKeys[(int) w];
}

// Unread ones take turns back to back; skipped ones slowly.
inline void turns_probe(Turns &t, const TurnIn &in, uint16_t cand) {
  const bool quiet = in.night || in.dim;
  const uint16_t mine = (uint16_t) ~(1u | (1u << t.cur) | (t.warm > 0 ? 1u << t.warm : 0u));
  const uint16_t u = in.elig & in.unread & mine;
  const uint16_t rest = in.elig & ~(quiet ? cand : in.ready) & mine & ~u;
  if (t.probe > 0 && (((u | rest) >> t.probe) & 1) && in.now - t.probe_ms < kTurnWarmMs)
    return;
  if (t.probe > 0)
    t.probed = t.probe;
  // Skipped ones every 2 minutes, or always when quiet
  const bool slow = rest != 0 && (quiet || in.now - t.none_ms >= kTurnProbeMs);
  const uint16_t pool = slow ? rest : u;
  t.probe = (int8_t) (pool == 0 ? -1 : turn_next(pool, t.probed));
  t.probe_ms = in.now;
  if (slow)
    t.none_ms = in.now;
}

// One second's step; true when cur changed.
inline bool turns_step(Turns &t, const TurnIn &in, uint16_t secs) {
  const int8_t was = t.cur;
  auto go = [&t, &in](int d) {
    t.cur = (int8_t) d;
    t.since_ms = in.now;
  };
  const bool quiet = in.night || in.dim;
  const uint16_t cand = in.elig & in.ready & (quiet ? in.active : 0xFFFF);
  // The display that goes next, never the Scoreboard
  auto warm_next = [&]() {
    const int w = turn_next((uint16_t) (cand & ~(1u << t.cur)), t.cur);
    return (int8_t) (w <= 0 ? -1 : w);
  };
  t.next = -1;
  if (in.parked || in.live)
    t.warm = t.probe = -1;
  if (in.parked) {
    t.why = TurnWhy::PARKED;
    t.since_ms = in.now;
    return false;
  }
  int from = t.cur;
  if (t.hold) {
    const uint32_t held = in.now - t.hold_ms;
    if (held < kTurnHoldMs) {
      t.why = TurnWhy::HOLD;
      t.since_ms = in.now;
      t.warm = held + kTurnWarmMs >= kTurnHoldMs ? warm_next() : -1;
      if (!in.live)
        turns_probe(t, in, cand);
      return false;
    }
    turns_resume(t, in.now);
  }
  if (in.live) {
    t.why = TurnWhy::LIVE;
    if (t.back < 0)
      t.back = t.cur;
    if (t.cur != 0 && !in.anim)
      go(0);
    return t.cur != was;
  }
  if (t.back >= 0) {
    from = t.back;
    t.since_ms = in.now - kTurnDue;
  }
  if (cand == 0) {
    t.back = t.warm = -1;
    if (quiet) {
      // The clock or the dim panel, as today
      t.why = in.night ? TurnWhy::NIGHT : TurnWhy::DIM;
      t.since_ms = in.now;
    } else {
      t.why = TurnWhy::NONE;
      if (t.cur != 0 && !in.anim)
        go(0);
    }
    turns_probe(t, in, cand);
    return t.cur != was;
  }
  t.why = in.dim ? TurnWhy::DIM : TurnWhy::RUN;
  const bool here = (cand >> t.cur) & 1;
  const bool loading = ((in.elig & in.unread) >> t.cur) & 1;
  const uint32_t dwell = here ? turn_secs(secs, t.cur) * 1000 : loading ? kTurnLoadMs : kTurnMinMs;
  const uint32_t on_for = in.now - t.since_ms;
  if (on_for >= dwell && !in.anim) {
    go(turn_next(cand, from));
    t.back = t.warm = -1;
  } else {
    t.warm = on_for + kTurnWarmMs >= dwell ? warm_next() : -1;
  }
  t.next = (int8_t) turn_next(cand, t.cur);
  turns_probe(t, in, cand);
  return t.cur != was;
}

}  // namespace espn
