// Rotate displays: order, waits and reads ahead
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>

#include "split.h"
#include "turns.h"

using namespace espn;

namespace {

int checks = 0;
int failures = 0;

#define TCHECK(cond, ...)                         \
  do {                                            \
    checks++;                                     \
    if (!(cond)) {                                \
      failures++;                                 \
      printf("FAIL %s:%d: ", __FILE__, __LINE__); \
      printf(__VA_ARGS__);                        \
      printf("\n");                               \
    }                                             \
  } while (0)

constexpr uint16_t bit(int d) { return (uint16_t) (1u << d); }

// One panel second by second, millis() wrapping soon.
struct Panel {
  Turns t;
  TurnIn in;
  uint16_t secs{0};
  uint32_t ms{0xFFFFFFFFu - 50000};
  Panel() {
    this->t.since_ms = this->ms;
    this->in.ready = 1;
  }
  bool tick() {
    this->in.now = this->ms;
    return turns_step(this->t, this->in, this->secs);
  }
  // Seconds on, one step each; the display shown each second
  std::string run(int seconds) {
    std::string seen;
    for (int i = 0; i < seconds; i++) {
      this->ms += 1000;
      this->tick();
      seen += (char) ('0' + this->t.cur);
    }
    return seen;
  }
  // Seconds until cur changes; -1 within limit none
  int until_move(int limit = 1000) {
    const int8_t was = this->t.cur;
    for (int i = 1; i <= limit; i++) {
      this->ms += 1000;
      this->tick();
      if (this->t.cur != was)
        return i;
    }
    return -1;
  }
};

void test_times() {
  TCHECK(turn_secs(0, 0) == 30 && turn_secs(0, 7) == 30, "an old blob reads 30 s everywhere");
  for (int secs : {15, 30, 60, 300}) {
    const int code = turn_code(secs);
    TCHECK(code >= 0, "%d s has a code", secs);
    for (int d = 0; d < kTurnSlots; d++) {
      const uint16_t p = turn_secs_with(0xFFFF, d, code);
      TCHECK(turn_secs(p, d) == (uint32_t) secs, "%d s round trips for display %d", secs, d);
      for (int o = 0; o < kTurnSlots; o++)
        TCHECK(o == d || turn_secs(p, o) == 300, "display %d's time leaves %d alone", d, o);
    }
  }
  for (int secs : {0, 1, 14, 16, 29, 45, 90, 120, 301, -15})
    TCHECK(turn_code(secs) == -1, "%d s refused", secs);
  // The set parser's codes are turn_code's
  SetOp op;
  for (int secs : {15, 30, 60, 300})
    TCHECK(parse_set("turnsec", "1," + std::to_string(secs), op, 16) && op.slot == turn_code(secs) && op.value == 1,
           "turnsec %d", secs);
  TCHECK(!parse_set("turnsec", "1,45", op, 16) && !parse_set("turnsec", "8,30", op, 16) &&
             !parse_set("turnsec", "1", op, 16) && !parse_set("turnsec", ",30", op, 16) &&
             !parse_set("turnsec", "1,030", op, 16) && !parse_set("turnsec", "1,30,1", op, 16),
         "turnsec refusals");
  TCHECK(parse_set("turnshow", "7,1", op, 16) && op.kind == SetKind::TURN_SHOW && op.value == 7 && op.on,
         "turnshow 7,1");
  TCHECK(parse_set("turnshow", "0,0", op, 16) && op.value == 0 && !op.on, "turnshow 0,0");
  TCHECK(!parse_set("turnshow", "9,1", op, 16) && !parse_set("turnshow", "1,", op, 16) &&
             !parse_set("turnshow", "1,yes", op, 16) && !parse_set("turnshow", "-1,1", op, 16),
         "turnshow refusals");
  TCHECK(parse_set("turns", "1", op, 16) && op.kind == SetKind::TURNS && op.on, "turns 1");
  TCHECK(parse_set("turns", "on", op, 16) && !op.on, "turns on is off: 1 alone");
  int show = -1, sec = -1, turns = -1, display = -1, at = 0;
  for (const char *k : kSetKeys) {
    const std::string s = k;
    show = s == "turnshow" ? at : show;
    sec = s == "turnsec" ? at : sec;
    turns = s == "turns" ? at : turns;
    display = s == "display" ? at : display;
    at++;
  }
  TCHECK(show >= 0 && show < turns && sec < turns && turns < display,
         "ticks, then Rotate displays, then a pick: in one request a pick holds");
}

void test_saved_blob() {
  // The bytes older panels saved stay where they were
  TCHECK(offsetof(SplitPrefs, show) == 0 && offsetof(SplitPrefs, team_id) == 2 && offsetof(SplitPrefs, display) == 6 &&
             offsetof(SplitPrefs, area_detail) == 9,
         "SplitPrefs' older fields keep their offsets");
  TCHECK(offsetof(SplitPrefs, turns) == 10 && offsetof(SplitPrefs, turn_mask) == 11 &&
             offsetof(SplitPrefs, turn_secs) == 13 && sizeof(SplitPrefs) == 16,
         "the rotation takes the spare bytes");
  // An older panel's blob: spare bytes zero
  uint8_t old[16] = {5, 1, 6, 0, 0, 0, 4, 1, 0, 1, 0, 0, 0, 0, 0, 0};
  SplitPrefs p;
  memcpy(&p, old, sizeof p);
  TCHECK(p.show == 5 && p.display == 4 && p.full == 1 && p.area_detail == 1, "an old blob's settings");
  TCHECK((p.turns & kTurnsOn) == 0 && (p.turns & kTurnsChosen) == 0 && p.turn_mask == 0, "an old blob reads off");
  for (int d = 0; d < kTurnSlots; d++)
    TCHECK(turn_secs(p.turn_secs, d) == 30, "an old blob's display %d at 30 s", d);
  SplitPrefs q{};
  q.turns = kTurnsOn | kTurnsChosen;
  q.turn_mask = 0x00B1;
  q.turn_secs = turn_secs_with(turn_secs_with(0, 4, turn_code(15)), 7, turn_code(300));
  uint8_t bytes[16];
  memcpy(bytes, &q, sizeof q);
  SplitPrefs r;
  memcpy(&r, bytes, sizeof r);
  TCHECK(r.turns == 3 && r.turn_mask == 0x00B1 && turn_secs(r.turn_secs, 4) == 15 && turn_secs(r.turn_secs, 7) == 300 &&
             turn_secs(r.turn_secs, 1) == 30,
         "a blob round trips");
}

void test_order() {
  Panel p;
  p.in.elig = bit(0) | bit(1) | bit(4);
  p.in.ready = bit(0) | bit(1) | bit(4);
  // 30 s each, in Display order, wrapping
  const std::string seen = p.run(120);
  TCHECK(seen.substr(0, 29) == std::string(29, '0') && seen.substr(29, 30) == std::string(30, '1') &&
             seen.substr(59, 30) == std::string(30, '4') && seen[89] == '0',
         "order and wrap: %s", seen.c_str());
  TCHECK(p.t.why == TurnWhy::RUN, "running");
  // Each display's own time
  Panel q;
  q.in.elig = q.in.ready = bit(0) | bit(1) | bit(4);
  q.secs = turn_secs_with(turn_secs_with(0, 1, turn_code(15)), 4, turn_code(300));
  TCHECK(q.until_move() == 30 && q.t.cur == 1, "Scoreboard 30 s");
  TCHECK(q.until_move() == 15 && q.t.cur == 4, "F1 15 s");
  TCHECK(q.until_move() == 300 && q.t.cur == 0, "Weather 5 min");
  // A single display stays up
  Panel one;
  one.t.cur = 4;
  one.in.elig = one.in.ready = bit(4);
  TCHECK(one.until_move(400) == -1 && one.t.cur == 4, "one display, no moves");
  // First on: every display ticked, the empty skipped
  Panel all;
  all.in.elig = 0xFF;
  all.in.ready = bit(0) | bit(2) | bit(4);
  const std::string lap = all.run(91);
  TCHECK(lap.find('1') == std::string::npos && lap.find('3') == std::string::npos && lap.find('2') != std::string::npos &&
             lap.find('4') != std::string::npos && lap.back() == '0',
         "every display ticked, only those with something show: %s", lap.c_str());
}

void test_skips() {
  Panel p;
  p.in.elig = bit(0) | bit(1) | bit(3) | bit(4);
  p.in.ready = bit(0) | bit(4);
  p.in.unread = bit(3);  // F1 (1) has nothing
  bool warmed = false;
  for (int i = 0; i < 29; i++) {
    p.ms += 1000;
    p.tick();
    warmed = warmed || p.t.probe == 3;
    TCHECK(p.t.warm == -1 || (i >= 9 && p.t.warm == 4), "only the next reads ahead, in the last 20 s (%d s)", i + 1);
  }
  TCHECK(warmed, "the unread Flight Tracker reads to join");
  TCHECK(p.until_move() == 1 && p.t.cur == 4, "still unread at the turn: skipped to Weather, not %d", p.t.cur);
  // Read in time: it gets its turn next lap
  p.in.ready |= bit(3);
  p.in.unread = 0;
  TCHECK(p.until_move() == 30 && p.t.cur == 0, "Weather, then the Scoreboard");
  TCHECK(p.until_move() == 30 && p.t.cur == 3, "the Flight Tracker joins");
  // Empty mid-turn: off after a moment
  p.in.ready &= (uint16_t) ~bit(3);
  TCHECK(p.until_move() == (int) (kTurnMinMs / 1000) && p.t.cur == 4, "planes gone mid-turn: on to Weather");
  // Nothing anywhere: the Scoreboard
  Panel n;
  n.t.cur = 4;
  n.in.elig = bit(1) | bit(3) | bit(4) | bit(7);
  n.in.ready = 1;
  n.in.unread = bit(3) | bit(7);
  n.tick();
  TCHECK(n.t.cur == 0 && n.t.why == TurnWhy::NONE, "nothing to show: the Scoreboard");
  // One unread display reads at a time, each in turn
  std::string warm;
  for (int i = 0; i < 80; i++) {
    n.ms += 1000;
    n.tick();
    if (warm.empty() || warm.back() != '0' + n.t.probe)
      warm += (char) ('0' + n.t.probe);
  }
  // F1 and Weather, skipped, get a retry first
  TCHECK(warm.find("3737") != std::string::npos || warm.find("7373") != std::string::npos, "reads ahead take turns: %s",
         warm.c_str());
  n.in.ready |= bit(7);
  n.in.unread = bit(3);
  TCHECK(n.until_move(5) >= 1 && n.t.cur == 7, "one with something to show takes over");
}

void test_live() {
  Panel p;
  p.in.elig = p.in.ready = bit(0) | bit(1) | bit(4) | bit(5);
  p.run(35);
  TCHECK(p.t.cur == 1, "on F1");
  p.in.live = true;
  p.ms += 1000;
  TCHECK(p.tick() && p.t.cur == 0 && p.t.why == TurnWhy::LIVE, "a live game takes the panel");
  TCHECK(p.until_move(3600) == -1, "the Scoreboard stays through the game");
  TCHECK(p.t.warm == -1, "no reads ahead during the game");
  p.in.live = false;
  p.ms += 1000;
  TCHECK(p.tick() && p.t.cur == 4, "after it, the display after F1: %d", p.t.cur);
  // A live game on the Scoreboard's own turn
  Panel q;
  q.in.elig = q.in.ready = bit(0) | bit(4);
  q.in.live = true;
  q.run(100);
  q.in.live = false;
  q.ms += 1000;
  q.tick();
  TCHECK(q.t.cur == 4, "after a game in its turn, on to Weather");
  // A celebration is never cut off
  Panel a;
  a.t.cur = 4;
  a.in.elig = a.in.ready = bit(0) | bit(4) | bit(5);
  a.in.anim = true;
  a.in.live = true;
  a.run(5);
  TCHECK(a.t.cur == 4, "the game waits for the celebration");
  a.in.anim = false;
  a.run(1);
  TCHECK(a.t.cur == 0, "then takes the panel");
  a.in.live = false;
  a.in.anim = true;
  a.run(40);
  TCHECK(a.t.cur == 0, "a scene up: no move");
  a.in.anim = false;
  a.run(1);
  TCHECK(a.t.cur == 5, "after it, on from Weather: %d", a.t.cur);
  Panel b;
  b.in.elig = b.in.ready = bit(0) | bit(4);
  b.run(25);
  b.in.anim = true;
  b.run(20);
  TCHECK(b.t.cur == 0, "a turn over during a scene waits");
  b.in.anim = false;
  b.run(1);
  TCHECK(b.t.cur == 4, "and goes after it");
}

void test_hold() {
  Panel p;
  p.in.elig = p.in.ready = bit(0) | bit(1) | bit(4);
  p.run(10);
  turns_hold(p.t, 4, p.ms);
  TCHECK(p.t.cur == 4 && p.t.why == TurnWhy::HOLD, "a pick holds");
  p.in.live = true;
  const int moved = p.until_move(kTurnHoldMs / 1000 + 5);
  TCHECK(moved == (int) (kTurnHoldMs / 1000) && p.t.cur == 0, "the pick beats a live game for 5 min: %d", moved);
  p.in.live = false;
  p.run(1);
  TCHECK(p.t.cur == 0, "then the Scoreboard resumes from the held display");
  // Expiry advances at once
  Panel q;
  q.in.elig = q.in.ready = bit(0) | bit(1) | bit(4);
  turns_hold(q.t, 1, q.ms);
  bool warm = false;
  for (uint32_t i = 0; i < kTurnHoldMs / 1000 - 1; i++) {
    q.ms += 1000;
    q.tick();
    warm = warm || q.t.warm == 4;
  }
  TCHECK(q.t.cur == 1 && warm, "held, with the next read ahead near the end");
  q.run(1);
  TCHECK(q.t.cur == 4 && q.t.why == TurnWhy::RUN, "the hold ends on to the next");
  // An empty pick holds too
  Panel e;
  e.in.elig = bit(0) | bit(3);
  turns_hold(e.t, 3, e.ms);
  e.run(60);
  TCHECK(e.t.cur == 3, "a pick with nothing to show still holds");
  // Resume now: on at once
  turns_resume(e.t, e.ms);
  e.run(1);
  TCHECK(e.t.cur == 0, "resumed: on at once");
}

void test_quiet() {
  // Night hours: only busy displays
  Panel p;
  p.in.elig = p.in.ready = bit(0) | bit(1) | bit(4) | bit(6);
  p.in.night = true;
  p.run(5);
  TCHECK(p.t.cur == 0 && p.t.why == TurnWhy::NIGHT, "nothing busy at night: the clock as today");
  p.in.active = bit(6);
  p.run(4);
  TCHECK(p.t.cur == 6, "a race on at night shows");
  TCHECK(p.until_move(400) == -1, "and stays alone");
  p.in.active = bit(4) | bit(6);
  TCHECK(p.until_move() > 0 && p.t.cur == 4, "a warning joins it");
  p.in.active = 0;
  p.run(10);
  TCHECK(p.t.cur == 4 && p.t.why == TurnWhy::NIGHT, "none busy again: stays, as today's clock");
  // Off or dim: only lit displays
  Panel d;
  d.t.cur = 4;
  d.in.elig = d.in.ready = bit(0) | bit(3) | bit(4);
  d.in.dim = true;
  d.run(5);
  TCHECK(d.t.cur == 4 && d.t.why == TurnWhy::DIM, "nothing lit: dark, as today");
  d.in.active = bit(3);
  d.run(5);
  TCHECK(d.t.cur == 3 && d.t.why == TurnWhy::DIM, "planes overhead light it");
  for (int i = 0; i < 100; i++) {
    d.ms += 1000;
    d.tick();
    TCHECK(d.t.warm == -1 || ((d.in.active >> d.t.warm) & 1), "no read ahead of a dark display");
  }
}

void test_parked() {
  Panel p;
  p.in.elig = p.in.ready = bit(0) | bit(4);
  p.run(20);
  p.in.parked = true;
  p.run(100);
  TCHECK(p.t.cur == 0 && p.t.why == TurnWhy::PARKED && p.t.warm == -1, "the Clock page or the demo: no moves");
  p.in.parked = false;
  TCHECK(p.until_move() == 30, "back: a whole turn");
}

void test_warm() {
  Panel p;
  p.in.elig = p.in.ready = bit(0) | bit(2) | bit(4) | bit(5);
  p.secs = turn_secs_with(0, 2, turn_code(15));
  p.run(31);
  TCHECK(p.t.cur == 2, "on Stocks");
  TCHECK(p.t.warm == 4, "a 15 s turn reads ahead from its start: %d", p.t.warm);
  // The warmed display goes empty: the next one reads
  p.in.ready &= (uint16_t) ~bit(4);
  p.run(1);
  TCHECK(p.t.warm == 5, "warm moves on: %d", p.t.warm);
  TCHECK(p.until_move() > 0 && p.t.cur == 5, "and that one is next");
  // The Scoreboard is never read ahead
  Panel s;
  s.t.cur = 5;
  s.in.elig = s.in.ready = bit(0) | bit(5);
  s.run(25);
  TCHECK(s.t.warm == -1, "no read ahead for the Scoreboard");
}

// Seconds reading, and whether it has read
struct Model {
  int warm_s{0};
  bool got{false};
};

void test_rejoin() {
  // Skipped after failures, read again slowly, back once it answers
  Panel p;
  p.in.elig = bit(0) | bit(3) | bit(4);
  p.in.ready = bit(0) | bit(4);
  int windows = 0;
  int8_t last = -1;
  for (int i = 0; i < 1200; i++) {
    p.ms += 1000;
    p.tick();
    if (p.t.probe == 3 && last != 3)
      windows++;
    last = p.t.probe;
  }
  const int gap = (int) (kTurnProbeMs / 1000);
  TCHECK(windows >= 1200 / gap - 1 && windows <= 1200 / gap + 1,
         "a skipped display gets a retry every 2 min: %d in 20 min", windows);
  p.in.ready |= bit(3);
  bool saw = false;
  for (int i = 0; i < 200 && !saw; i++) {
    p.ms += 1000;
    p.tick();
    saw = p.t.cur == 3;
  }
  TCHECK(saw, "the Flight Tracker is up again");
  // A display that never answers can't starve the rest
  Panel q;
  q.in.elig = bit(0) | bit(1) | bit(2) | bit(3) | bit(4);
  q.in.ready = 1;
  q.in.unread = bit(1) | bit(2) | bit(3) | bit(4);
  Model m[5];
  for (int i = 0; i < 600; i++) {
    q.ms += 1000;
    q.tick();
    for (int d = 2; d <= 4; d++) {
      if (q.t.probe == d || q.t.warm == d || q.t.cur == d)
        m[d].warm_s++;
      if (!m[d].got && m[d].warm_s >= 10) {
        m[d].got = true;
        q.in.unread &= (uint16_t) ~bit(d);
        q.in.ready |= bit(d);
      }
    }
  }
  TCHECK(m[2].got && m[3].got && m[4].got, "F1 unread for good, the others still read: %d %d %d", m[2].got, m[3].got,
         m[4].got);
  // An unread one never answering: a skipped one still retries
  Panel w;
  w.in.elig = bit(0) | bit(2) | bit(3);
  w.in.unread = bit(2);
  int retries = 0;
  for (int i = 0; i < 600; i++) {
    w.ms += 1000;
    w.tick();
    retries += w.t.probe == 3;
  }
  TCHECK(retries >= 80, "the skipped Flight Tracker still gets its windows: %d s", retries);
  // Off or dim: unlit ones read, so planes light it
  Panel d;
  d.in.elig = bit(0) | bit(3) | bit(4);
  d.in.ready = bit(0) | bit(4);
  d.in.unread = 0;
  d.in.dim = true;
  int flights = 0;
  for (int i = 0; i < 600; i++) {
    d.ms += 1000;
    d.tick();
    flights += d.t.probe == 3;
  }
  TCHECK(d.t.why == TurnWhy::DIM && flights >= 250, "under Off or dim the Flight Tracker still reads: %d s", flights);
  // A live game: no retries, the board reads first
  Panel l;
  l.in.elig = bit(0) | bit(3) | bit(4);
  l.in.ready = bit(0) | bit(4);
  l.in.unread = bit(3);
  l.in.live = true;
  for (int i = 0; i < 100; i++) {
    l.ms += 1000;
    l.tick();
    TCHECK(l.t.probe == -1 && l.t.warm == -1, "no reads ahead during a game");
  }
  // Resume now says run at once
  Panel r;
  r.in.elig = r.in.ready = bit(0) | bit(4);
  turns_hold(r.t, 4, r.ms);
  turns_resume(r.t, r.ms);
  TCHECK(r.t.why == TurnWhy::RUN && !r.t.hold, "resumed: run before the next step");
  // Parked: no reads ahead either
  Panel k;
  k.in.elig = bit(0) | bit(3);
  k.in.unread = bit(3);
  k.run(5);
  TCHECK(k.t.probe == 3, "unread reads to join");
  k.in.parked = true;
  k.run(1);
  TCHECK(k.t.probe == -1, "parked: none");
}

void test_area() {
  const uint16_t have = 0xFF;
  TCHECK(turn_eligible(0xFF, have, SplitShow::OFF, false, SplitAt::NONE) == 0xFF, "all of them");
  TCHECK(turn_eligible(0xFF, 0x13, SplitShow::OFF, false, SplitAt::NONE) == 0x13, "only displays the firmware has");
  TCHECK(turn_eligible(0xFF, have, split_of_display(Display::WEATHER), false, SplitAt::RIGHT1) == (0xFF & ~bit(4)),
         "never the second area's display");
  TCHECK(turn_eligible(0xFF, have, SplitShow::GAMEDAY, false, SplitAt::RIGHT1) == 0xFE,
         "the area's Scoreboard: none on the main board");
  TCHECK(turn_eligible(0xFF, have, SplitShow::CLOCK, true, SplitAt::BOTTOM) == 0xFE,
         "Full screen beside an area: no idle Scoreboard turn");
  TCHECK(turn_eligible(0xFF, have, SplitShow::OFF, true, SplitAt::NONE) == 0xFF, "Full screen without an area");
  TCHECK(turn_area_board((uint8_t) SplitShow::GAMEDAY, false, SplitAt::RIGHT2), "the area shows the game");
  TCHECK(!turn_area_board((uint8_t) SplitShow::GAMEDAY, true, SplitAt::RIGHT2), "not under Full screen");
  TCHECK(!turn_area_board((uint8_t) SplitShow::GAMEDAY, false, SplitAt::NONE), "nor without an area");
  TCHECK(!turn_area_board((uint8_t) SplitShow::CLOCK, false, SplitAt::RIGHT1), "nor the clock");
  // No Scoreboard and nothing to show: still the Scoreboard
  Panel p;
  p.t.cur = 4;
  p.in.elig = turn_eligible(0xFF, have, SplitShow::CLOCK, true, SplitAt::BOTTOM);
  p.in.ready = 1;
  p.run(1);
  TCHECK(p.t.cur == 0 && p.t.why == TurnWhy::NONE, "a fallback when the rest is empty");
}

void test_keys() {
  TCHECK(std::string(turn_why_key(TurnWhy::RUN)) == "run" && std::string(turn_why_key(TurnWhy::PARKED)) == "page" &&
             std::string(turn_why_key(TurnWhy::NONE)) == "none" && std::string(turn_why_key(TurnWhy::HOLD)) == "hold",
         "why keys");
  TCHECK(turn_next(0, 3) == -1 && turn_next(bit(3), 3) == 3 && turn_next(bit(0) | bit(5), 5) == 0 &&
             turn_next(bit(2), -1) == 2,
         "turn_next wraps");
}

}  // namespace

int run_turns_tests(int &total_checks) {
  test_times();
  test_saved_blob();
  test_order();
  test_skips();
  test_live();
  test_hold();
  test_quiet();
  test_parked();
  test_warm();
  test_area();
  test_rejoin();
  test_keys();
  printf("rotate displays: %d checks, %d failures\n", checks, failures);
  total_checks += checks;
  return failures;
}
