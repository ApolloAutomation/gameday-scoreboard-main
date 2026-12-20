// Golf's and NASCAR's animations: cues, gates, scenes and boxes.
#include <ArduinoJson.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "app_golf.h"
#include "app_nascar.h"
#include "board_app_check.h"
#include "course_scene.h"
#include "scene_render.h"
#include "sky.h"
#include "track.h"
#include "split.h"

using namespace espn;
using namespace board_check;

namespace {

int checks = 0;
int failures = 0;

#define ACHECK(cond, ...)                         \
  do {                                            \
    checks++;                                     \
    if (!(cond)) {                                \
      failures++;                                 \
      printf("FAIL %s:%d: ", __FILE__, __LINE__); \
      printf(__VA_ARGS__);                        \
      printf("\n");                               \
    }                                             \
  } while (0)

int64_t at(const char *iso) { return parse_iso8601_z(iso); }

CueRow row(uint32_t id, const char *name, int thru, int par) {
  CueRow r;
  r.id = id;
  r.thru = (uint8_t) thru;
  r.to_par = (int16_t) par;
  r.known = true;
  snprintf(r.name, sizeof r.name, "%s", name);
  snprintf(r.score, sizeof r.score, "%s%d", par > 0 ? "+" : "", par);
  return r;
}

CueView view(uint8_t phase, uint32_t lead) {
  CueView v;
  v.valid = true;
  v.phase = phase;
  if (lead != 0)
    v.lead = row(lead, "Leader", 10, -12);
  return v;
}

void test_golf_detector() {
  CueView a = view(1, 7), b = view(1, 8);
  AppCue c;
  ACHECK(golf_cue(a, b, 7, &c) == AnimKind::GOLF_LEAD && c.say == "NEW LEADER" && c.score == "LEADER -12",
         "lead change: %s / %s", c.say.c_str(), c.score.c_str());
  ACHECK(golf_cue(a, view(1, 0), 7, nullptr) == AnimKind::NONE, "a tie at the top: none");
  ACHECK(golf_cue(view(1, 0), b, 0, nullptr) == AnimKind::NONE, "no sole leader seen yet: none");
  ACHECK(golf_cue(a, b, 8, nullptr) == AnimKind::NONE, "the same sole leader back: none");
  ACHECK(golf_cue(view(0, 7), view(0, 8), 7, nullptr) == AnimKind::NONE, "before the round: none");
  ACHECK(golf_cue(view(1, 7), view(2, 7), 7, nullptr) == AnimKind::NONE, "final with no winner: none");
  // A followed golfer
  auto with = [](CueView v, CueRow r) {
    v.follow[1] = r;
    return v;
  };
  const CueView p = with(view(1, 7), row(42, "Somebody", 11, -4));
  ACHECK(golf_cue(p, with(view(1, 7), row(42, "Somebody", 12, -5)), 7, &c) == AnimKind::GOLF_BIRDIE &&
             c.say == "BIRDIE!" && c.score == "SOMEBODY -5",
         "birdie: %s / %s", c.say.c_str(), c.score.c_str());
  ACHECK(golf_cue(p, with(view(1, 7), row(42, "Somebody", 12, -6)), 7, &c) == AnimKind::GOLF_BIRDIE &&
             c.say == "EAGLE!",
         "eagle");
  ACHECK(golf_cue(p, with(view(1, 7), row(42, "Somebody", 12, -7)), 7, &c) == AnimKind::GOLF_BIRDIE &&
             c.say.compare(0, 10, "ALBATROSS!") == 0,
         "three under on a hole");
  ACHECK(golf_cue(p, with(view(1, 7), row(42, "Somebody", 12, -4)), 7, nullptr) == AnimKind::NONE, "par: none");
  ACHECK(golf_cue(p, with(view(1, 7), row(42, "Somebody", 12, -3)), 7, nullptr) == AnimKind::NONE, "bogey: none");
  // Two holes between reads: no telling which
  ACHECK(golf_cue(p, with(view(1, 7), row(42, "Somebody", 13, -5)), 7, nullptr) == AnimKind::NONE, "two holes: none");
  ACHECK(golf_cue(p, with(view(1, 7), row(42, "Somebody", 13, -6)), 7, nullptr) == AnimKind::NONE,
         "two holes, two under: none");
  // The hole lands, then its score a read later
  const CueView split1 = with(view(1, 7), row(42, "Somebody", 12, -4));
  const CueView split2 = with(view(1, 7), row(42, "Somebody", 12, -5));
  ACHECK(golf_cue(p, split1, 7, nullptr) == AnimKind::NONE && golf_cue(split1, split2, 7, nullptr) == AnimKind::NONE,
         "a split update: none");
  ACHECK(golf_cue(p, with(view(1, 7), row(43, "Other", 12, -5)), 7, nullptr) == AnimKind::NONE, "another golfer");
  CueRow unk = row(42, "Somebody", 12, -5);
  unk.known = false;
  ACHECK(golf_cue(p, with(view(1, 7), unk), 7, nullptr) == AnimKind::NONE, "no score: none");
  ACHECK(golf_cue(p, with(view(1, 7), row(42, "Somebody", 0, -5)), 7, nullptr) == AnimKind::NONE, "a new round: none");
  // The finish beats both
  CueView fin = with(view(2, 7), row(42, "Somebody", 12, -5));
  fin.winner = row(9, "Champion", 18, -20);
  ACHECK(golf_cue(p, fin, 7, &c) == AnimKind::GOLF_WIN && c.say == "WINNER!" && c.score == "CHAMPION -20", "win");
  ACHECK(golf_cue(fin, fin, 7, nullptr) == AnimKind::NONE, "a final read again: none");
  // Final first, its winner a read later
  const CueView tied = view(2, 0);
  ACHECK(golf_cue(p, tied, 7, nullptr) == AnimKind::NONE, "final, winner unknown: none");
  ACHECK(golf_cue(tied, fin, 0, &c) == AnimKind::GOLF_WIN && c.score == "CHAMPION -20", "the winner a read later");
  CueView bad = b;
  bad.valid = false;
  ACHECK(golf_cue(a, bad, 7, nullptr) == AnimKind::NONE && golf_cue(bad, b, 7, nullptr) == AnimKind::NONE, "unread");
  // A long name is cut for the caption
  CueView longer = view(1, 8);
  snprintf(longer.lead.name, sizeof longer.lead.name, "Abcdefghijklmnop");
  ACHECK(golf_cue(a, longer, 7, &c) == AnimKind::GOLF_LEAD && c.score == "ABCDEFGHIJ -12", "cut: %s", c.score.c_str());
}

void test_nascar_detector() {
  AppCue c;
  ACHECK(nascar_cue(view(1, 3), view(1, 4), 3, &c) == AnimKind::RACE_PASS && c.say == "NEW LEADER" &&
             c.score == "LEADER",
         "pass: %s", c.score.c_str());
  ACHECK(nascar_cue(view(1, 3), view(1, 3), 3, nullptr) == AnimKind::NONE, "same leader");
  ACHECK(nascar_cue(view(0, 3), view(0, 4), 3, nullptr) == AnimKind::NONE, "not running");
  ACHECK(nascar_cue(view(1, 3), view(1, 4), 0, nullptr) == AnimKind::NONE, "first leader seen");
  CueView fin = view(2, 4);
  fin.winner = row(4, "Fastest", 0, 0);
  ACHECK(nascar_cue(view(1, 3), fin, 3, &c) == AnimKind::RACE_WIN && c.say == "WINNER!" && c.score == "FASTEST", "win");
  ACHECK(nascar_cue(fin, fin, 4, nullptr) == AnimKind::NONE, "final again");
  ACHECK(nascar_cue(view(2, 4), fin, 4, nullptr) == AnimKind::RACE_WIN, "the winner a read after the final");
  // A caution mid-race: the flag, not the start
  CueView go = view(1, 3), yel = view(1, 3);
  go.start = yel.start = 5000;
  go.lap = 33;
  yel.lap = 34;
  yel.flag = 'Y';
  c = AppCue{};
  ACHECK(nascar_cue(go, yel, 3, &c) == AnimKind::RACE_FLAG && c.say == "CAUTION" && c.score == "LAP 34" &&
             c.args.dist == kWaveYellow && (c.args.flags & kAnimOpen) == 0,
         "caution: %s %s", c.say.c_str(), c.score.c_str());
}

// F1's and NASCAR's starts, flags and colors
void test_race_cues() {
  AppCue c;
  CueView pre = view(0, 3), go = view(1, 3);
  go.start = 5000;
  go.lap = 1;
  go.lead.rgb = 0x00D2BE;
  ACHECK(race_cue(pre, go, 3, &c, true) == AnimKind::RACE_START && c.say == "LIGHTS OUT" &&
             (c.args.flags & kAnimOpen) && c.color == 0x00D2BE,
         "F1: lights out in the leader's color");
  ACHECK(race_cue(pre, go, 3, &c, false) == AnimKind::RACE_FLAG && c.say == "GREEN FLAG" && c.args.dist == kWaveGreen &&
             !(c.args.flags & kAnimOpen) && c.score == "LEADER",
         "NASCAR: the green flag and the leader: %s", c.score.c_str());
  CueView unread = pre;
  unread.valid = false;
  ACHECK(race_cue(unread, go, 3, nullptr, true) == AnimKind::NONE, "no start without a read before it");
  // Qualifying's result on the board, then the race on
  CueView qual = view(0, 0);
  qual.start = 4000;
  ACHECK(race_cue(qual, go, 3, nullptr, true) == AnimKind::RACE_START, "qualifying, then lights out");
  ACHECK(race_cue(go, go, 3, nullptr, true) == AnimKind::NONE, "the same session on: no start");
  // Held on the grid, then away
  CueView hold = go;
  hold.held = true;
  hold.lap = 0;
  ACHECK(race_cue(qual, hold, 3, nullptr, true) == AnimKind::NONE, "delayed before the start: none");
  ACHECK(race_cue(hold, go, 3, nullptr, true) == AnimKind::RACE_START, "the delay over: lights out");
  // A sprint's finish: its winner, not a flag
  CueView sprint = view(2, 3);
  sprint.start = 5000;
  sprint.winner = row(3, "Leader", 0, 0);
  ACHECK(race_cue(go, sprint, 3, &c, true) == AnimKind::RACE_WIN && c.say == "WINNER!", "the sprint's winner");
  CueView race_fin = sprint;
  race_fin.start = 9000;
  CueView race_go = go;
  race_go.start = 9000;
  ACHECK(race_cue(race_go, race_fin, 3, nullptr, true) == AnimKind::RACE_WIN, "the race's winner after the sprint's");
  ACHECK(race_cue(sprint, race_fin, 3, nullptr, true) == AnimKind::RACE_WIN, "another session's final: a new win");
  CueView yel = go;
  yel.flag = 'Y';
  yel.lap = 34;
  ACHECK(race_cue(go, yel, 3, &c, true) == AnimKind::RACE_FLAG && c.say == "CAUTION" && c.args.dist == kWaveYellow &&
             c.score == "LAP 34",
         "caution, its lap: %s", c.score.c_str());
  CueView red = yel;
  red.flag = 'R';
  ACHECK(race_cue(yel, red, 3, &c, true) == AnimKind::RACE_FLAG && c.say == "RED FLAG" && c.args.dist == kWaveRed,
         "red flag");
  ACHECK(race_cue(red, go, 3, &c, true) == AnimKind::RACE_FLAG && c.say == "GREEN FLAG", "back to green");
  ACHECK(race_cue(yel, yel, 3, nullptr, true) == AnimKind::NONE, "the same flag twice: none");
  CueView was = view(1, 3), now = view(1, 4);
  was.lead.rgb = 0xDC0000;
  now.lead.rgb = 0xFF8700;
  ACHECK(race_cue(was, now, 3, &c, true) == AnimKind::RACE_PASS && c.color == 0xFF8700 && c.other == 0xDC0000,
         "a pass in both teams' colors");
  CueView fin = view(2, 4);
  fin.winner = row(4, "Norris", 0, 0);
  fin.winner.rgb = 0xFF8700;
  ACHECK(race_cue(red, fin, 4, &c, true) == AnimKind::RACE_WIN && c.color == 0xFF8700, "the winner beats the flag");
  // Wins, starts and flags skip the 90 s wait
  CueTrack t;
  t.offer(AnimKind::RACE_PASS, AppCue{}, 1000);
  AppCue got;
  ACHECK(t.take(got) && !t.take(got), "a pass, once");
  t.read = 1000;
  t.played(AnimKind::RACE_PASS);
  t.offer(AnimKind::RACE_PASS, AppCue{}, 1030);
  ACHECK(!t.take(got), "another pass within 90 s: dropped");
  t.offer(AnimKind::RACE_FLAG, AppCue{}, 1030);
  ACHECK(t.take(got), "a caution right after: kept");
  t.read = 1030;
  t.played(AnimKind::RACE_FLAG);
  t.offer(AnimKind::RACE_PASS, AppCue{}, 1091);
  ACHECK(t.take(got), "a flag starts no wait");
  // Yellow and green: one each 90 s; red always
  AppCue wave;
  wave.args.dist = kWaveGreen;
  t.offer(AnimKind::RACE_FLAG, AppCue(wave), 1100);
  ACHECK(!t.take(got), "a green flag 70 s after the yellow: dropped");
  wave.args.dist = kWaveRed;
  t.offer(AnimKind::RACE_FLAG, AppCue(wave), 1101);
  ACHECK(t.take(got), "a red flag: kept");
  wave.args.dist = kWaveYellow;
  t.offer(AnimKind::RACE_FLAG, AppCue(wave), 1121);
  ACHECK(t.take(got), "a yellow 91 s after the last: kept");
  // The page's Try it plays
  for (const char *p : {"f1start", "f1pass", "f1win", "flagyellow", "flagred", "flaggreen"}) {
    const AnimSample a = anim_sample(p);
    ACHECK(course_kind(a.args.kind) && a.score == kAnimSampleScore && a.color != 0 && scene_ms(a.args.kind) <= kAnimMaxMs,
           "%s: a sample", p);
  }
  ACHECK(anim_sample("f1pass").args.flags & kAnimOpen, "F1's car");
  ACHECK(anim_sample("nascarpass").color == 0, "NASCAR's sample keeps its own colors");
}

void test_gate() {
  CueGate g;
  g.main = true;
  ACHECK(app_cue_ok(g), "main, awake, nothing else up");
  CueGate x = g;
  x.main = false;
  ACHECK(!app_cue_ok(x), "not the main display");
  x = g;
  x.dim = true;
  ACHECK(!app_cue_ok(x), "Off or dim");
  x = g;
  x.area2_live = true;
  ACHECK(!app_cue_ok(x), "a live game in the second area");
  x = g;
  x.busy = true;
  ACHECK(!app_cue_ok(x), "a scene or splash up");
  // The second area's view and its busy, composed
  struct Case {
    AreaView v;
    bool busy, live;
  };
  const Case cases[] = {
      {AreaView::LIVE, false, true},   {AreaView::LIVE, true, true},     {AreaView::GAME, true, true},
      {AreaView::GAME, false, false},  {AreaView::TEAM, true, true},     {AreaView::TEAM, false, false},
      {AreaView::DETAIL, true, true},  {AreaView::APP, true, true},      {AreaView::APP, false, false},
      {AreaView::CLOCK, true, false},  {AreaView::SCORES, true, false},  {AreaView::NONE, true, false},
  };
  for (const Case &k : cases) {
    x = g;
    x.area2_live = area_live(k.v, k.busy);
    ACHECK(app_cue_ok(x) == !k.live, "second area %s, busy %d", area_view_key(k.v), (int) k.busy);
  }
}

void test_app_cues() {
  const int64_t t = at("2026-11-07T03:00:00Z");
  AppCue c;
  {
    GolfApp a;
    a.setup();
    a.cue_step(view(1, 7), "e1", t);
    ACHECK(!a.cue(c), "the first read: none");
    a.cue_step(view(1, 8), "e1", t + 60);
    ACHECK(a.cue(c) && c.args.kind == AnimKind::GOLF_LEAD, "a lead change");
    ACHECK(!a.cue(c), "taken once");
    // Dropped by the gate: the next still plays
    a.cue_step(view(1, 7), "e1", t + 90);
    ACHECK(a.cue(c), "a dropped cue spends no time");
    a.cue_played(c.args.kind);
    a.cue_step(view(1, 8), "e1", t + 120);
    ACHECK(!a.cue(c), "another within 90 s of one played: none");
    a.cue_step(view(1, 7), "e1", t + 240);
    ACHECK(a.cue(c), "after 90 s");
    a.cue_played(c.args.kind);
    CueView fin = view(2, 8);
    fin.winner = row(8, "Champion", 18, -20);
    a.cue_step(fin, "e1", t + 250);
    ACHECK(a.cue(c) && c.args.kind == AnimKind::GOLF_WIN, "a win waits for nothing");
    a.cue_played(c.args.kind);
    // Another event, or a long gap: a first read again
    a.cue_step(view(1, 5), "e2", t + 400);
    a.cue_step(view(1, 6), "e2", t + 600);
    ACHECK(a.cue(c), "the new event's lead change");
    a.cue_step(view(1, 5), "e2", t + 600 + 21 * 60);
    ACHECK(!a.cue(c), "after a long gap: none");
    // Off the panel, a follow or the switch: starts over
    a.shown(false);
    a.cue_step(view(1, 6), "e2", t + 3000);
    ACHECK(!a.cue(c), "after it was off the panel");
    a.set("golffollow", "99:Somebody");
    a.cue_step(view(1, 5), "e2", t + 3200);
    ACHECK(!a.cue(c), "after a follow");
    a.set("golfanim", "0");
    a.cue_step(view(1, 6), "e2", t + 3400);
    a.cue_step(view(1, 5), "e2", t + 3600);
    ACHECK(!a.cue(c), "animations off");
    a.set("golfanim", "1");
    a.cue_step(view(1, 6), "e2", t + 3800);
    ACHECK(!a.cue(c), "switched on: a first read");
    a.cue_step(view(1, 5), "e2", t + 4000);
    ACHECK(a.cue(c), "then cues");
    a.set("golftour", "lpga");
    a.cue_step(view(1, 6), "e2", t + 4200);
    ACHECK(!a.cue(c), "after a tour change");
  }
  {
    // A race's reads: a new leader, then the finish
    NascarApp a;
    a.setup();
    auto body = [](bool swap, bool final, int lap = 143) {
      JsonDocument doc;
      deserializeJson(doc, slurp("fixtures/racing_header_nascar_final.json"));
      JsonObject ev = doc["sports"][0]["leagues"][0]["events"][0];
      JsonArray cs = ev["competitors"].as<JsonArray>();
      if (!final) {
        ev["fullStatus"]["period"] = lap;
        JsonObject type = ev["fullStatus"]["type"];
        type["name"] = "STATUS_IN_PROGRESS";
        type["state"] = "in";
        type["completed"] = false;
        type["shortDetail"] = "Lap 143";
        for (JsonObject c : cs)
          c["winner"] = false;
      }
      if (swap) {
        cs[0]["order"] = 2;
        cs[0]["place"] = 2;
        cs[1]["order"] = 1;
        cs[1]["place"] = 1;
      }
      std::string out;
      serializeJson(doc, out);
      return out;
    };
    const int64_t now = at("2026-11-01T21:00:00Z");
    auto read = [&](const std::string &b, int64_t when) {
      ACHECK(a.share(League::NASCAR), "shared");
      ACHECK(read_body(a, b, when), "parsed");
      a.apply(true, when);
    };
    read(body(false, false), now);
    ACHECK(!a.cue(c), "the race's first read: none");
    read(body(false, false), now + 60);
    ACHECK(!a.cue(c), "the same order: none");
    read(body(true, false), now + 120);
    ACHECK(a.cue(c) && c.args.kind == AnimKind::RACE_PASS && c.say == "NEW LEADER" && !c.score.empty(),
           "a new leader: %s", c.score.c_str());
    read(body(false, true), now + 150);
    ACHECK(a.cue(c) && c.args.kind == AnimKind::RACE_WIN && c.say == "WINNER!", "the winner");
    // An edge's older copy, taken the third time
    NascarApp o;
    o.setup();
    auto read2 = [&](const std::string &b, int64_t when) {
      ACHECK(o.share(League::NASCAR), "shared");
      ACHECK(read_body(o, b, when), "parsed");
      o.apply(true, when);
      AppCue x;
      return o.cue(x) ? x.args.kind : AnimKind::NONE;
    };
    read2(body(false, false, 140), now);
    ACHECK(read2(body(true, false, 150), now + 30) == AnimKind::RACE_PASS, "a pass");
    ACHECK(read2(body(false, false, 140), now + 60) == AnimKind::NONE, "older, kept out");
    ACHECK(read2(body(false, false, 140), now + 90) == AnimKind::NONE, "older again, kept out");
    ACHECK(read2(body(false, false, 140), now + 200) == AnimKind::NONE, "the third older copy: no pass");
    ACHECK(read2(body(true, false, 151), now + 330) == AnimKind::NONE, "the current read after it: no pass");
    ACHECK(read2(body(false, false, 155), now + 460) == AnimKind::RACE_PASS, "then cues again");
  }
}

// Slow frames miss no lamp or rubber
void test_lights_slow_frames() {
  for (const ScenePlay &play : kCoursePlays) {
    const std::string name = play.play;
    if (name != "f1start" && name != "nascarwin")
      continue;
    for (const auto &sz : kSceneScreens) {
      const int w = sz[0], h = sz[1];
      const Kit2 kit{"k", 0x14284B, 0, 0x9E1B32, 0};
      const Scene sc = scene_of(play, w, h, kit, false, false);
      for (uint32_t gap = 60; gap < 180; gap += 17) {
        const size_t n = (size_t) w * h;
        std::vector<uint16_t> inc(n), full(n);
        scene_full(inc, sc, 0);
        bool same = true;
        for (uint32_t t = gap; t <= scene_ms(sc.args.kind); t += gap) {
          scene_step(inc, sc, t - gap, t);
          scene_full(full, sc, t);
          same = same && inc == full;
        }
        ACHECK(same, "%s %dx%d, frames %u ms apart: no lamp lit or rubber missed", play.play, w, h, gap);
      }
    }
  }
}

// Every scene drawn box by box matches it drawn whole
void test_course_scenes() {
  for (const ScenePlay &play : kCoursePlays)
    for (const auto &sz : kSceneScreens) {
      const int w = sz[0], h = sz[1];
      for (bool named : {false, true}) {
        const Kit2 kit{"k", 0x14284B, 0, 0x9E1B32, 0};
        const Scene sc = scene_of(play, w, h, kit, named, false);
        const AnimKind k = sc.args.kind;
        ACHECK(course_kind(k) && scene_ms(k) > 0 && scene_ms(k) <= kAnimMaxMs, "%s: its length", play.play);
        ACHECK(sc.say[0] != 0 && sc.score[0] != 0, "%s %dx%d: both lines fit (%s / %s)", play.play, w, h, sc.say,
               sc.score);
        if (!named)
          ACHECK(std::string(sc.score) == kAnimSampleScore, "%s: SAMPLE", play.play);
        const size_t n = (size_t) w * h;
        std::vector<uint16_t> inc(n), full(n);
        const std::vector<uint32_t> ts = scene_times(k);
        const int limit = sc.g.s == 2 ? 6000 : 3500;
        bool same = true, small = true, inside = true;
        for (size_t i = 0; i < ts.size(); i++) {
          scene_full(full, sc, ts[i]);
          if (i == 0) {
            inc = full;
            continue;
          }
          const int px = scene_step(inc, sc, ts[i - 1], ts[i]);
          if (px > limit) {
            small = false;
            printf("  %s %dx%d t=%u: %d dirty px\n", play.play, w, h, ts[i], px);
          }
          if (inc != full && same) {
            same = false;
            printf("  %s %dx%d: trails at t=%u\n", play.play, w, h, ts[i]);
          }
          PxBox boxes[kSceneBoxes];
          const int nb = scene_boxes(sc, ts[i], boxes);
          for (int b = 0; b < nb; b++)
            inside = inside && boxes[b].x >= 0 && boxes[b].y >= 0 && boxes[b].x + boxes[b].w <= w &&
                     boxes[b].y + boxes[b].h <= h && nb <= kSceneBoxes;
        }
        ACHECK(same, "%s %dx%d: no trails", play.play, w, h);
        ACHECK(small, "%s %dx%d: small redraws", play.play, w, h);
        ACHECK(inside, "%s %dx%d: boxes inside", play.play, w, h);
        // Where each ends
        const CoursePose end = course_pose(sc, scene_ms(k));
        if (k == AnimKind::GOLF_LEAD)
          ACHECK(end.shown && end.x2 - end.x >= 0 && end.x2 - end.x <= 4 * sc.g.s, "%s %dx%d: by the pin (%d, %d)",
                 play.play, w, h, end.x, end.x2);
        if (k == AnimKind::GOLF_BIRDIE)
          ACHECK(!end.shown && course_pose(sc, 500).shown, "%s: in the cup", play.play);
        if (k == AnimKind::GOLF_WIN)
          ACHECK(end.shown && end.y >= 13 * sc.g.s && end.x >= 0, "%s %dx%d: the cup clear of the caption", play.play,
                 w, h);
        if (k == AnimKind::RACE_PASS) {
          const CoursePose start = course_pose(sc, 0);
          ACHECK(start.x < start.x2 && end.x > end.x2 && end.y == start.y, "%s %dx%d: the pass", play.play, w, h);
        }
        if (k == AnimKind::RACE_WIN) {
          // NASCAR's car spins in place; F1's does its burnout
          int lo = 9999, hi = -9999, top = 9999, last = 0;
          bool turns = true;
          for (uint32_t t = 500; t <= scene_ms(k); t += 33) {
            const CoursePose p = course_pose(sc, t);
            lo = std::min<int>(lo, p.x);
            hi = std::max<int>(hi, p.x);
            top = std::min<int>(top, p.y);
            turns = turns && p.deg >= last;
            last = p.deg;
          }
          if ((sc.args.flags & kAnimOpen) == 0)
            ACHECK(end.deg >= 720 && turns && hi - lo <= 16 * sc.g.s && top >= 23 * sc.g.s,
                   "%s %dx%d: two donuts in place under the caption (%d deg, x %d to %d, top %d)", play.play, w, h,
                   end.deg, lo, hi, top);
          else
            ACHECK(end.deg == 0 && lo == hi, "%s %dx%d: the burnout stays", play.play, w, h);
        }
      }
    }
  // The Try it names, and back
  for (const char *p : {"golflead", "golfbirdie", "golfwin", "nascarpass", "nascarwin"}) {
    const AnimSample a = anim_sample(p);
    ACHECK(course_kind(a.args.kind) && std::string(anim_name(a.args.kind)) == p && a.score == kAnimSampleScore &&
               !a.say.empty(),
           "%s: Try it", p);
  }
  ACHECK(anim_sample("golfnope").args.kind == AnimKind::TD_PASS, "an unknown play: the default");
}

// The scene box: clear of every word, inside the area
void check_boxes(const BoardApp &a, int64_t now, const char *what, int &boxes) {
  for (const Drawn &d : every_card(a, now)) {
    const AppSky &k = d.f.sky;
    if (k.w == 0)
      continue;
    boxes++;
    const int bottom = d.h >= 128 ? 120 : 56;
    ACHECK(k.x >= 0 && k.y >= 8 && k.x + k.w <= d.w && k.y + k.h <= bottom && k.w <= kAppSkyMaxW &&
               k.h <= kAppSkyMaxH && k.w >= kLbSceneMinW && k.h >= kLbSceneMinH,
           "%s %s %dx%d: box %d,%d %dx%d", what, lb_card_key(d.card), d.w, d.h, k.x, k.y, k.w, k.h);
    ACHECK(k.scene == (a.id() == Display::GOLF ? kSkyGreen : kSkyTrack), "%s: its scene", what);
    for (const AppText &t : d.f.texts) {
      const int iw = std::min<int>(t.w, (int) t.text.size() * esphome::gameday::font_px(t.font));
      const int x0 = t.align == AppAlign::LEFT ? t.x : t.align == AppAlign::RIGHT ? t.x + t.w - iw : t.x + (t.w - iw) / 2;
      const int y1 = t.y + esphome::gameday::font_rows(t.font);
      const bool clear = x0 + iw <= k.x || x0 >= k.x + k.w || y1 <= k.y || t.y >= k.y + k.h;
      ACHECK(clear, "%s %s %dx%d: \"%s\" under the scene", what, lb_card_key(d.card), d.w, d.h, t.text.c_str());
    }
    // Never between a table row's labels
    for (const AppText &t : d.f.texts) {
      int x0 = t.x, x1 = t.x + t.w, n = 0;
      for (const AppText &u : d.f.texts)
        if (u.y == t.y) {
          x0 = std::min<int>(x0, u.x);
          x1 = std::max<int>(x1, u.x + u.w);
          n++;
        }
      const int y1 = t.y + esphome::gameday::font_rows(t.font);
      ACHECK(n < 2 || y1 <= k.y || t.y >= k.y + k.h || k.x >= x1 || k.x + k.w <= x0,
             "%s %s %dx%d: box %d,%d %dx%d inside the row at %d", what, lb_card_key(d.card), d.w, d.h, k.x, k.y, k.w,
             k.h, t.y);
    }
    // Cell text alone never moves it
    AppFrame again = d.f;
    bool rows = false;
    for (AppText &t : again.texts) {
      int n = 0;
      for (const AppText &u : d.f.texts)
        n += u.y == t.y;
      if (n < 2)
        continue;
      rows = true;
      t.text = t.text.size() > 1 ? t.text.substr(0, 1) : t.text + "00";
    }
    // NASCAR's LIVE has fixed boxes, not the free one
    if (rows && !(a.id() == Display::NASCAR && d.card == LbCard::LIVE)) {
      const AppBox b = lb_free_box(again, d.w, d.h, k.scene == kSkyTrack ? kAppSkyMaxH : kLbSceneMaxH);
      ACHECK(b.x == k.x && b.y == k.y && b.w == k.w && b.h == k.h, "%s %s %dx%d: box moved with text", what,
             lb_card_key(d.card), d.w, d.h);
    }
    for (size_t i = 0; i < d.f.rows.name.size(); i++) {
      const int y = esphome::gameday::rows_y((int) i);
      const auto cells = esphome::gameday::rows_cells(d.w, d.f.rows.value_narrow, d.f.rows.cols);
      for (const auto &c : cells.cell)
        ACHECK(c.w == 0 || c.x + c.w <= k.x || c.x >= k.x + k.w || y + 8 <= k.y || y >= k.y + k.h,
               "%s %s %dx%d: a row under the scene", what, lb_card_key(d.card), d.w, d.h);
    }
    for (const AppArt &r : d.f.art)
      ACHECK(r.x + r.w * r.scale <= k.x || r.x >= k.x + k.w || r.y + r.h * r.scale <= k.y || r.y >= k.y + k.h,
             "%s: art under the scene", what);
    // It paints, moving, and holds still when asked
    std::vector<uint16_t> a0((size_t) k.w * k.h), a1(a0.size()), s0(a0.size()), s1(a0.size());
    // The track draws from its still layer
    std::vector<uint64_t> mem((wx_cache_size() + 7) / 8);
    wx_cache_clear(reinterpret_cast<WxCache *>(mem.data()));
    auto paint = [&](std::vector<uint16_t> &buf, uint32_t ms, bool still) {
      AppSky s = k;
      if (still)
        s.flags |= kSkyStill;
      Px565 p;
      p.px = buf.data();
      p.w = p.stride = k.w;
      p.h = k.h;
      p.clip = PxBox{0, 0, (int16_t) k.w, (int16_t) k.h};
      sky_paint(p, s, ms, k.scene == kSkyTrack ? reinterpret_cast<WxCache *>(mem.data()) : nullptr);
    };
    paint(a0, 0, false);
    paint(a1, 600, false);
    paint(s0, 0, true);
    paint(s1, 600, true);
    const bool parked = k.scene == kSkyTrack && (k.race & kTrackState) == kTrackDone;
    ACHECK(a0 != a1 || parked, "%s %dx%d: it moves", what, d.w, d.h);
    ACHECK(s0 == s1 && s0 == a0, "%s %dx%d: still holds its first frame", what, d.w, d.h);
  }
}

// At night the green still reads from the fairway
void test_night_green() {
  const int W = 64, H = 32;
  for (int elev : {45, -30}) {
    AppSky s;
    s.w = W;
    s.h = H;
    s.elev = (int8_t) elev;
    s.scene = kSkyGreen;
    s.home = 7;
    s.seed = 11;
    std::vector<uint16_t> buf((size_t) W * H);
    Px565 p;
    p.px = buf.data();
    p.w = p.stride = W;
    p.h = H;
    p.clip = PxBox{0, 0, (int16_t) W, (int16_t) H};
    sky_paint(p, s, 0);
    auto lum = [&](int x0, int x1, int y0, int y1) {
      int sum = 0, n = 0;
      for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++, n++) {
          const uint16_t c = buf[(size_t) y * W + x];
          sum += (2 * ((c >> 11) << 3) + 5 * (((c >> 5) & 63) << 2) + ((c & 31) << 3)) / 8;
        }
      return sum / n;
    };
    // The green right of the pin; fairway far left
    const int green = lum(52, 55, 27, 28), fairway = lum(4, 20, 22, 28);
    ACHECK(green - fairway >= 12 && fairway >= 16, "elev %d: green %d, fairway %d", elev, green, fairway);
  }
}

void test_scene_boxes() {
  AppEnv &env = app_env();
  int boxes = 0;
  {
    GolfApp a;
    a.setup();
    Net net;
    net.bodies["scoreboard/header"] = slurp("fixtures/golf_header_lpga_live.json");
    net.bodies["dates=2026"] = slurp("fixtures/golf_calendar_pga_2026.json");
    net.bodies["dates=2027"] = slurp("fixtures/golf_calendar_pga_2027.json");
    a.set("golftour", "lpga");
    const int64_t now = at("2026-11-07T03:00:00Z");
    settle(a, now, net);
    a.set("golffollow", "4832026");
    settle(a, now, net);
    check_boxes(a, now, "golf live", boxes);
    GolfApp f;
    f.setup();
    net.bodies["scoreboard/header"] = slurp("fixtures/golf_header_kft_final.json");
    settle(f, at("2026-11-10T03:00:00Z"), net);
    check_boxes(f, at("2026-11-10T03:00:00Z"), "golf final", boxes);
    // Off: no scene anywhere
    a.set("golfanim", "0");
    for (const Drawn &d : every_card(a, now))
      ACHECK(d.f.sky.w == 0, "golf off %dx%d: no scene", d.w, d.h);
  }
  {
    NascarApp a;
    a.setup();
    Net net;
    net.bodies["scoreboard/header"] = slurp("fixtures/racing_header_nascar_pre.json");
    net.bodies["dates="] = slurp("fixtures/racing_calendar_nascar_2026.json");
    const int64_t now = at("2026-11-08T19:30:00Z");
    settle(a, now, net);
    check_boxes(a, now, "nascar next", boxes);
    NascarApp f;
    f.setup();
    net.bodies["scoreboard/header"] = slurp("fixtures/racing_header_nascar_final.json");
    settle(f, at("2026-11-02T03:00:00Z"), net);
    check_boxes(f, at("2026-11-02T03:00:00Z"), "nascar final", boxes);
  }
  ACHECK(boxes >= 12, "scenes on most cards: %d", boxes);
  // A frame with no room has none
  AppFrame full;
  for (int y = 0; y < 64; y += 8) {
    AppText t;
    t.x = 0;
    t.y = (int16_t) y;
    t.w = 64;
    t.text = std::string(13, 'x');
    full.texts.push_back(t);
  }
  ACHECK(lb_free_box(full, 64, 64).w == 0, "no room: no box");
  AppFrame empty;
  const AppBox b = lb_free_box(empty, 256, 64);
  ACHECK(b.w == kAppSkyMaxW && b.h <= kAppSkyMaxH && b.y >= 8 && b.y + b.h <= 56, "an empty card: %d,%d %dx%d", b.x,
         b.y, b.w, b.h);
  env = AppEnv{};
}

}  // namespace

int run_board_anim_tests(int &total_checks) {
  test_golf_detector();
  test_nascar_detector();
  test_race_cues();
  test_lights_slow_frames();
  test_gate();
  test_app_cues();
  test_course_scenes();
  test_night_green();
  test_scene_boxes();
  app_env() = AppEnv{};
  total_checks += checks;
  printf("golf and NASCAR animations: %d checks, %d failures\n", checks, failures);
  return failures;
}
