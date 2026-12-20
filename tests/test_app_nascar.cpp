// The NASCAR display: its parse extras, reads, picks and cards.
#include <ArduinoJson.h>

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "app_nascar.h"
#include "board_app_check.h"
#include "espn_parse_impl.h"
#include "racing_view.h"
#include "track.h"

using namespace espn;
using namespace board_check;

namespace {

int checks = 0;
int failures = 0;

#define NCHECK(cond, ...)                         \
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

const uint32_t kDillon = 4511;  // P22, two laps down
const uint32_t kByron = 4721;   // the winner, P1

// The Martinsville final as if lap of laps were running.
std::string live_body(int lap, const char *name = "STATUS_IN_PROGRESS", const char *state = "in") {
  JsonDocument doc;
  deserializeJson(doc, slurp("fixtures/racing_header_nascar_final.json"));
  JsonObject ev = doc["sports"][0]["leagues"][0]["events"][0];
  ev["fullStatus"]["period"] = lap;
  ev["status"] = state;
  JsonObject type = ev["fullStatus"]["type"];
  type["name"] = name;
  type["state"] = state;
  type["completed"] = false;
  type["shortDetail"] = "Lap " + std::to_string(lap);
  for (JsonObject c : ev["competitors"].as<JsonArray>())
    c["winner"] = false;
  std::string out;
  serializeJson(doc, out);
  return out;
}

// NASCAR's live feed's head, as its Range read returns it
std::string feed_head(int lap, int flag, int race = 5632, int laps = 500) {
  std::string s = "{\"lap_number\":" + std::to_string(lap) + ",\"elapsed_time\":2739.125,\"flag_state\":" +
                  std::to_string(flag) + ",\"race_id\":" + std::to_string(race) + ",\"laps_in_race\":" +
                  std::to_string(laps) + ",\"laps_to_go\":" + std::to_string(laps - lap) +
                  ",\"vehicles\":[{\"average_restart_speed\":159.839,\"average_running_position\":6.769,\"av";
  s.resize(kNascarFeedHead, 'x');
  return s;
}

// Every read due now, and their cues
std::vector<AppCue> settle_cues(NascarApp &a, int64_t now, Net &net) {
  std::vector<AppCue> out;
  for (int i = 0; i < 10 && a.poll_ms(now) == 0 && serve(a, now, net); i++) {
    AppCue c;
    if (a.cue(c))
      out.push_back(c);
  }
  return out;
}

Net nascar_net(const std::string &header) {
  Net n;
  n.bodies["scoreboard/header"] = header;
  n.bodies["dates="] = slurp("fixtures/racing_calendar_nascar_2026.json");
  n.bodies["cf.nascar.com/live/feeds/live-feed.json"] = feed_head(143, 1);
  return n;
}

size_t espn_reads(const Net &n) {
  size_t k = 0;
  for (const std::string &u : n.asked)
    k += u.find("espn.com") != std::string::npos ? 1 : 0;
  return k;
}

void check_cards(const NascarApp &a, int64_t now, const char *what) {
  const std::vector<Drawn> all = every_card(a, now);
  print_cards(what, all);
  NCHECK(!all.empty(), "%s: some card", what);
  for (const Drawn &d : all) {
    NCHECK(d.f.texts.size() <= kAppTexts, "%s %s %dx%d: %d labels before the trim", what, lb_card_key(d.card), d.w,
           d.h, (int) d.f.texts.size());
    NCHECK(d.f.rows.name.size() <= (size_t) kAppRows, "%s: %d rows", what, (int) d.f.rows.name.size());
    NCHECK(app_frame_board(d.f), "%s %s %dx%d: draws something", what, lb_card_key(d.card), d.w, d.h);
    NCHECK(!d.f.ticker.empty(), "%s %s: a ticker", what, lb_card_key(d.card));
    AppFrame f = d.f;
    app_frame_trim(f);
    NCHECK(f.art.size() == d.f.art.size(), "%s: every picture drawable", what);
    for (const std::string &p : app_frame_problems(f, d.w, d.h))
      NCHECK(false, "%s %s %dx%d: %s", what, lb_card_key(d.card), d.w, d.h, p.c_str());
  }
}

void test_parse_ext() {
  const std::string body = slurp("fixtures/racing_header_nascar_final.json");
  GameSnapshot team;
  NCHECK(parse_racing(body, team) == 1 && team.race.rows.size() == kRaceRows, "team read");
  NCHECK(sizeof(RaceRow) == 42, "race rows keep their size: %d", (int) sizeof(RaceRow));
  JsonDocument filter, doc;
  espn::detail::fill_racing_filter_ext(filter);
  NCHECK(!deserializeJson(doc, body, DeserializationOption::Filter(filter)), "ext doc");
  RaceExt ext;
  ext.want[1] = kDillon;
  ext.want[3] = kByron;
  GameSnapshot g;
  NCHECK(espn::detail::racing_from_doc(doc.as<JsonObjectConst>(), g, &ext) == 1, "ext read");
  NCHECK(g.race.rows.size() == team.race.rows.size(), "same rows");
  for (size_t i = 0; i < g.race.rows.size(); i++)
    NCHECK(strcmp(g.race.rows[i].name, team.race.rows[i].name) == 0 && g.race.rows[i].place == team.race.rows[i].place,
           "row %d", (int) i);
  const RaceRowExt &w = ext.rows_x[0];
  NCHECK(w.id == kByron && w.laps_led == 362 && w.start == 8 && g.race.rows[0].winner, "the winner's extras");
  for (size_t i = 1; i < g.race.rows.size(); i++)
    NCHECK(ext.rows_x[i].id != 0 && ext.rows_x[i].id != kByron, "row %d's extras by index", (int) i);
  const RaceRow &d = ext.follow[1];
  NCHECK(ext.follow_x[1].id == kDillon && d.place == 22 && std::string(d.num) == "10" && d.laps_down == 2 &&
             ext.follow_x[1].start == 28,
         "followed in P22: %d", d.place);
  NCHECK(ext.rows_x[0].make == 1 && ext.follow_x[1].make != 0, "the makers: %d", ext.rows_x[0].make);
  NCHECK(ext.follow_x[0].id == 0 && ext.follow_x[3].id == kByron && ext.follow[3].winner, "want order kept");
  NCHECK(ext.n_field == 37 && std::string(ext.field[0].name) == "William Byron" && std::string(ext.field[0].num) == "24",
         "the whole field: %d", (int) ext.n_field);
  // Before the race: no rows, no field
  JsonDocument pre;
  deserializeJson(pre, slurp("fixtures/racing_header_nascar_pre.json"), DeserializationOption::Filter(filter));
  NCHECK(espn::detail::racing_from_doc(pre.as<JsonObjectConst>(), g, &ext) == 1 && ext.n_field == 0 && ext.follow_x[3].id == 0,
         "pre");
  // F1's read is untouched by the ext keys
  GameSnapshot f1;
  std::string f1_body = slurp("fixtures/racing_header_f1_final.json");
  NCHECK(parse_racing(f1_body, f1) == 1 && !f1.race.rows.empty(), "f1 read");
}

const AppText *text_at(const AppFrame &f, const std::string &s) {
  for (const AppText &t : f.texts)
    if (t.text == s)
      return &t;
  return nullptr;
}

void test_status_words() {
  GameSnapshot s;
  s.valid = true;
  s.sport = Sport::RACING;
  s.race.phase = RacePhase::LIVE;
  s.race.kind = RaceKind::RACE;
  s.race.laps = 400;
  s.period = 143;
  NCHECK(nascar_status_text(s) == "Lap 143/400", "%s", nascar_status_text(s).c_str());
  s.period = 399;
  NCHECK(nascar_status_text(s) == "White flag", "white flag a lap out");
  s.period = 400;
  NCHECK(nascar_status_text(s) == "Lap 400/400", "the last lap");
  s.race.phase = RacePhase::FINAL;
  NCHECK(nascar_status_text(s) == "Checkered", "checkered when complete");
  RaceRow r;
  strcpy(r.name, "Byron");
  strcpy(r.num, "24");
  r.place = 12;
  RaceRowExt x;
  x.laps_led = 40;
  x.start = 8;
  NCHECK(nascar_follow_text(r, x) == "#24 Byron P12, led 40 laps, started 8th", "%s", nascar_follow_text(r, x).c_str());
  r.out = 'R';
  x.laps_led = 1;
  x.start = 22;
  NCHECK(nascar_follow_text(r, x) == "#24 Byron P12, DNF, led 1 lap, started 22nd", "%s",
         nascar_follow_text(r, x).c_str());
}

void test_live() {
  NascarApp a;
  Net net = nascar_net(live_body(143));
  int64_t now = at("2026-11-01T21:00:00Z");
  settle(a, now, net);
  NCHECK(espn_reads(net) == 1 && net.asked[0].find("league=nascar-premier") != std::string::npos, "one header read");
  const int64_t start = a.snap().race.race_epoch;
  NCHECK(start > 0 && now > start && now < start + 5 * 3600, "the race's start: %lld", (long long) start);
  NCHECK(a.busy(now), "busy while the race runs");
  // Reads held 20 minutes, past the night start: still up
  NCHECK(a.busy(now + 20 * 60) && a.night_poll_ms(now + 20 * 60) != 0, "a stale read in the race's hours");
  NCHECK(!a.busy(start + 5 * 3600) && a.night_poll_ms(start + 5 * 3600) == 0, "not five hours on");
  // Reads behind the night clock, so busy returns
  const HostWait idle_wait;
  NCHECK(app_read_due(a, false, true, idle_wait, 0, 1000, 1000 + 31000, now + 20 * 60), "read at night in the race");
  NCHECK(!app_read_due(a, false, true, idle_wait, 0, 1000, 1000 + 31000, start + 6 * 3600), "not after it");
  NCHECK(a.poll_ms(now + 30) == 0 && a.poll_ms(now) == 30000, "every 30 seconds: %u", a.poll_ms(now));
  check_cards(a, now, "nascar live");
  AppFrame f;
  a.frame(128, 64, now, f);
  NCHECK(text_at(f, "Lap 143/500") != nullptr, "band words");
  NCHECK(!f.fills.empty() && f.fills[0].w == 128 && f.fills[0].h == 8 && f.fills[0].y == 0, "the band");
  NCHECK(text_at(f, "Byron") != nullptr && text_at(f, "24") != nullptr && text_at(f, "Byron")->x == 75, "order");
  NCHECK(f.sky.scene == kSkyTrack && f.sky.track == track_of_venue("Martinsville Speedway") && f.sky.cars == 10 &&
             (f.sky.race & kTrackByPos) != 0 && f.sky.x == 0 && f.sky.w == 58,
         "Martinsville's track beside the order");
  // Byron's Chevrolet, Gibbs' Toyota
  NCHECK(f.sky.car[0] == rgb565(0xE8B020) && f.sky.car[2] == rgb565(0xF03030), "makers' colors: %04x %04x",
         f.sky.car[0], f.sky.car[2]);
  for (const std::string &p : app_frame_problems(f, 128, 64))
    NCHECK(false, "live 128x64: %s", p.c_str());
  NCHECK(a.set("nascarfollow", std::to_string(kDillon)) == AppSet::CHANGED, "follow from the field");
  NCHECK(std::string(a.picks().follow[0].name) == "Ty Dillon" && std::string(a.picks().follow[0].num) == "10",
         "named and numbered: %s #%s", a.picks().follow[0].name, a.picks().follow[0].num);
  settle(a, now, net);
  LbCard list[5];
  NCHECK(a.rotation(now, list, 5) == 2 && list[1] == LbCard::FOLLOW, "follow card");
  check_cards(a, now, "nascar live followed");
  for (const Drawn &d : every_card(a, now)) {
    const std::string words = frame_words(d.f);
    NCHECK(words.find("Dillon") != std::string::npos, "%s %dx%d shows him", lb_card_key(d.card), d.w, d.h);
    const AppText *pos = text_at(d.f, "22"), *name = text_at(d.f, "Dillon");
    if (d.card == LbCard::LIVE && (d.w >= 128 || !race_track_turn(now)))
      NCHECK(pos != nullptr && name != nullptr && name->color == kLbFollowInk && pos->y == name->y,
             "%dx%d: the last row", d.w, d.h);
  }
  // Three followed: every badge, in the rows' order
  NCHECK(a.set("nascarfollow", "4539") == AppSet::CHANGED && a.set("nascarfollow", "4319") == AppSet::CHANGED,
         "two more followed");
  settle(a, now, net);
  for (const Drawn &d : every_card(a, now)) {
    if (d.card != LbCard::FOLLOW || d.w < 128)
      continue;
    std::string rows, badges;
    for (const std::string &n : d.f.rows.name)
      rows += (n.find("Dillon") != std::string::npos ? "10 " : n.find("Larson") != std::string::npos ? "5 " : "22 ");
    int last = -1;
    bool ordered = true;
    for (const AppIcon &ic : d.f.icons) {
      badges += std::string(ic.key) + " ";
      ordered = ordered && ic.x > last;
      last = ic.x;
    }
    NCHECK(d.f.icons.size() == 3 && (rows.empty() || badges == rows) && ordered, "%dx%d: badges '%s', rows '%s'", d.w,
           d.h, badges.c_str(), rows.c_str());
    NCHECK(d.h > 64 || (d.f.sky.w > 0 && d.f.icons[0].x - (d.f.sky.x + d.f.sky.w) <= 6),
           "%dx%d: the badges beside the track: %d %d %d", d.w, d.h, d.f.icons[0].x, d.f.sky.x, d.f.sky.w);
  }
  NCHECK(a.set("nascarunfollow", "4539") == AppSet::CHANGED && a.set("nascarunfollow", "4319") == AppSet::CHANGED,
         "back to one");
  settle(a, now, net);
  // White flag from the lap count
  net.bodies["scoreboard/header"] = live_body(499);
  settle(a, now + 30, net);
  int64_t t = now + 30;
  while (a.card(t) != LbCard::LIVE)
    t++;
  AppFrame w;
  a.frame(64, 64, t, w);
  NCHECK(text_at(w, "White flag") != nullptr || w.sky.w > 0, "white flag");
  JsonDocument doc;
  a.state(doc.to<JsonObject>(), now);
  NCHECK(doc["phase"] == "live" && doc["follow"][0]["id"] == kDillon && doc["follow"][0]["pos"] == "22" &&
             doc["follow"][0]["detail"] == "+2 laps" && doc["field"].size() == 37 && doc["field"][0]["num"] == "24",
         "state");
  NCHECK(doc["tour"].isNull(), "no tour");
}

void test_final_and_after() {
  NascarApp a;
  Net net = nascar_net(slurp("fixtures/racing_header_nascar_final.json"));
  int64_t now = at("2026-11-02T03:00:00Z");
  settle(a, now, net);
  NCHECK(!a.busy(now), "not busy after the race");
  LbCard list[5];
  NCHECK(a.rotation(now, list, 5) == 2 && list[0] == LbCard::FINAL, "final first");
  NCHECK(a.last().valid && std::string(a.last().winner) == "Byron" &&
             std::string(a.last().line) == "#24, led 362 laps" && std::string(a.last().event) == "Martinsville",
         "the winner: %s", a.last().line);
  NCHECK(net.asked.size() == 2 && a.calendar_next().valid && a.calendar_next().name == "NASCAR Cup Series at Miami",
         "the calendar's next race: %s", a.calendar_next().name.c_str());
  check_cards(a, now, "nascar final");
  for (const Drawn &d : every_card(a, now))
    if (d.card == LbCard::FINAL) {
      NCHECK(frame_words(d.f).find("BYRON") != std::string::npos, "the winner big");
      // One or two panels: the places take its room
      NCHECK((d.w <= 128 && d.h == 64) || d.f.art.size() == 1, "%dx%d: the checkered strip", d.w, d.h);
      NCHECK(d.f.icons.size() == 1 && std::string(d.f.icons[0].key) == "24" && d.f.icons[0].alt >= 0 &&
                 d.f.texts[d.f.icons[0].alt].text == "#24",
             "%dx%d: #24's badge, its number meanwhile", d.w, d.h);
    }
  const int64_t later = now + 3 * 86400;
  NCHECK(a.rotation(later, list, 5) == 2 && list[0] == LbCard::NEXT && list[1] == LbCard::LAST, "next and last");
  check_cards(a, later, "nascar after");
}

void test_pre() {
  NascarApp a;
  Net net = nascar_net(slurp("fixtures/racing_header_nascar_pre.json"));
  const int64_t now = at("2026-11-08T19:30:00Z");
  settle(a, now, net);
  LbCard list[5];
  NCHECK(a.rotation(now, list, 5) == 1 && list[0] == LbCard::NEXT, "next");
  check_cards(a, now, "nascar pre");
  AppFrame f;
  a.frame(128, 64, now, f);
  const std::string w = frame_words(f);
  NCHECK(w.find("Miami") != std::string::npos && w.find("Homestead-Miami Speedway") != std::string::npos &&
             w.find("30:00") != std::string::npos && w.find("Today 8:00p") != std::string::npos,
         "race, track, countdown: %s", w.c_str());
  NCHECK(f.texts[1].color == 0xFFA000, "amber in the last hour");
  NCHECK(a.redraw_ms() == 1000, "each second near the start");
  // Refused by ESPN with Game Day
  HostWait hw;
  NCHECK(!app_read_due(a, true, false, hw, 1000, 0, 5000, now) && app_read_due(a, true, false, hw, 0, 0, 5000, now),
         "waits with Game Day");
}

void test_set() {
  NascarApp a;
  a.setup();
  NCHECK(a.set("nascarfollow", "4721:William Byron") == AppSet::CHANGED, "follow named");
  NCHECK(a.set("nascarfollow", "abc") == AppSet::REFUSED && a.set("nascarfollow", "5") == AppSet::REFUSED,
         "refused");
  NCHECK(a.set("golftour", "pga") == AppSet::REFUSED && a.set("golffollow", "1:A") == AppSet::REFUSED, "golf's keys");
  NCHECK(a.set("nascarunfollow", "4721") == AppSet::CHANGED && board_follow_count(a.picks()) == 0, "unfollow");
  NCHECK(std::string(a.set_keys()[0]) == "nascarfollow" && std::string(a.set_keys()[1]) == "nascarunfollow" &&
             std::string(a.set_keys()[2]) == "nascaranim" && a.set_keys()[3] == nullptr,
         "keys");
  NCHECK(a.anim_on() && a.set("nascaranim", "0") == AppSet::CHANGED && !a.anim_on() &&
             a.set("golfanim", "0") == AppSet::REFUSED,
         "animations switch");
  NascarApp b;
  a.set("nascarfollow", "4721:William Byron");
  memcpy(b.prefs(), a.prefs(), a.prefs_size());
  b.setup();
  NCHECK(b.picks().follow[0].id == 4721 && std::string(b.picks().follow[0].name) == "William Byron" && !b.anim_on(),
         "round trip");
}

// The start, a stop and the restart, read by read
void test_cues() {
  NascarApp a;
  Net net = nascar_net(live_body(0, "STATUS_SCHEDULED", "pre"));
  int64_t t = at("2026-11-01T18:58:00Z");
  settle(a, t, net);
  AppCue c;
  NCHECK(a.snap().race.phase == RacePhase::PRE && !a.cue(c), "before the start: no cue");
  auto step = [&](const std::string &body) {
    net.bodies["scoreboard/header"] = body;
    for (int i = 0; i < 20; i++) {
      t += 31;
      const size_t was = espn_reads(net);
      settle(a, t, net);
      if (espn_reads(net) != was)
        return;
    }
  };
  step(live_body(1));
  NCHECK(a.cue(c) && c.args.kind == AnimKind::RACE_FLAG && c.args.dist == kWaveGreen && c.say == "GREEN FLAG" &&
             !c.score.empty() && c.score.find("LAP") == std::string::npos,
         "the green flag and the leader: %s", c.score.c_str());
  step(live_body(143));
  NCHECK(!a.cue(c), "running: no flag");
  step(live_body(143, "STATUS_SUSPENDED"));
  NCHECK(a.cue(c) && c.args.kind == AnimKind::RACE_FLAG && c.args.dist == kWaveRed && c.score == "LAP 143",
         "stopped: the red flag: %s", c.score.c_str());
  step(live_body(143));
  NCHECK(a.cue(c) && c.args.kind == AnimKind::RACE_FLAG && c.args.dist == kWaveGreen, "the restart: green");
  // Held before the start: no red flag
  NascarApp b;
  Net hold = nascar_net(live_body(0, "STATUS_SCHEDULED", "pre"));
  settle(b, at("2026-11-01T18:58:00Z"), hold);
  hold.bodies["scoreboard/header"] = live_body(0, "STATUS_DELAYED");
  settle(b, at("2026-11-01T19:05:00Z"), hold);
  NCHECK(!b.cue(c), "a rain delay: no cue");
  hold.bodies["scoreboard/header"] = live_body(1);
  settle(b, at("2026-11-01T19:07:00Z"), hold);
  NCHECK(b.cue(c) && c.say == "GREEN FLAG", "then the green flag");
}

// NASCAR's own feed: what its head says
void test_feed_head() {
  NascarFeed f;
  // Off season, as the feed reads between races
  const char *off = "{\"lap_number\":0,\"elapsed_time\":0,\"flag_state\":9,\"race_id\":-1,\"laps_in_race\":0,"
                    "\"laps_to_go\":0,\"vehicles\":[],\"run_id\":-1,\"run_name\":null,\"series_id\":0,";
  NCHECK(nascar_feed_head(off, strlen(off), f) && f.flag == 9 && f.race == -1 && f.lap == 0 && f.laps == 0,
         "the off season's head: %d %d", f.flag, (int) f.race);
  NCHECK(nascar_feed_flag(f, 0, 0) == -1, "no race: no flag");
  // The 2026 final's head, cut where the Range stops
  const char *fin = "{\"lap_number\":267,\"elapsed_time\":10798,\"flag_state\":9,\"race_id\":5601,"
                    "\"laps_in_race\":267,\"laps_to_go\":0,\"vehicles\":[{\"average_restart_speed\":159.8";
  NCHECK(nascar_feed_head(fin, strlen(fin), f) && f.race == 5601 && f.lap == 267 && f.laps == 267 && f.flag == 9,
         "a race's head");
  NCHECK(!nascar_feed_head("{\"lap_number\":3,", 15, f) && !nascar_feed_head("", 0, f), "no flag_state: nothing");
  const std::string head = feed_head(143, 2);
  NCHECK(head.size() == kNascarFeedHead && nascar_feed_head(head.data(), head.size(), f) && f.flag == 2,
         "a full head");
  // flag_state codes, as NASCAR's feed sends them
  const int want[10] = {-1, 0, 'Y', 'R', 'C', -1, -1, -1, -1, -1};
  for (int k = 0; k < 10; k++) {
    nascar_feed_head(feed_head(143, k).c_str(), kNascarFeedHead, f);
    NCHECK(nascar_feed_flag(f, 143, 500) == want[k], "flag_state %d", k);
  }
  nascar_feed_head(feed_head(143, 2).c_str(), kNascarFeedHead, f);
  NCHECK(nascar_feed_flag(f, 140, 500) == 'Y' && nascar_feed_flag(f, 0, 0) == -1 && nascar_feed_flag(f, 175, 500) == -1,
         "ESPN's lap a little behind, not far");
  NCHECK(nascar_feed_flag(f, 143, 250) == -1 && nascar_feed_flag(f, 143, 505) == 'Y' && nascar_feed_flag(f, 143, 0) == 'Y',
         "another series' race is refused");
  nascar_feed_head(feed_head(143, 2, -1).c_str(), kNascarFeedHead, f);
  NCHECK(nascar_feed_flag(f, 143, 500) == -1, "no race id");
}

// A feed caution: band, track and cue
void test_feed_flag() {
  NascarApp a;
  Net net = nascar_net(live_body(143));
  int64_t t = at("2026-11-01T21:00:00Z");
  settle(a, t, net);
  NCHECK(net.asked.size() == 2 && net.asked[1] == kNascarFeedUrl && a.flag() == 0, "the header, then the flag");
  AppRequest rq;
  NCHECK(!a.request(t, rq), "nothing more now");
  NCHECK(a.request(t + 31, rq) && rq.url.find("espn.com") != std::string::npos && !rq.side, "the header first");
  a.apply(read_body(a, body_for(net, rq.url), t + 31), t + 31);
  NCHECK(a.request(t + 31, rq) && rq.url == kNascarFeedUrl && rq.headers.size() == 1 &&
             rq.headers[0].name == "Range" && rq.headers[0].value == "bytes=0-255" && rq.side,
         "then the flag's head alone, a side read");
  NCHECK(a.failed(false) && !a.share(League::NASCAR), "its own failure, no share meanwhile");
  net.bodies["cf.nascar.com"] = feed_head(144, 2);
  net.bodies.erase("cf.nascar.com/live/feeds/live-feed.json");
  a.apply(read_body(a, body_for(net, rq.url), t + 31), t + 31);
  NCHECK(!a.failed(false), "an ESPN read's failure isn't");
  AppCue c;
  NCHECK(a.flag() == 'Y' && a.cue(c) && c.args.kind == AnimKind::RACE_FLAG && c.args.dist == kWaveYellow &&
             c.say == "CAUTION" && c.score == "LAP 143" && (c.args.flags & kAnimOpen) == 0,
         "the caution: %s %s", c.say.c_str(), c.score.c_str());
  t += 31;
  AppFrame f;
  a.frame(128, 64, t, f);
  NCHECK(text_at(f, "Caution") != nullptr && text_at(f, "Martinsville") != nullptr &&
             f.fills[0].color == race_band_look(kTrackYellow, true).fill && (f.sky.race & kTrackState) == kTrackYellow,
         "the band amber, the cars bunched, the venue whole");
  AppFrame wide;
  a.frame(192, 64, t, wide);
  NCHECK(text_at(wide, "Caution L143") != nullptr && text_at(wide, "Martinsville") != nullptr, "wider: the lap too");
  NCHECK(f.ticker.find("yellow flag") != std::string::npos, "the ticker says so: %s", f.ticker.c_str());
  // Reads over a span, and their cues
  auto run = [&](int64_t until) {
    std::vector<AppCue> all;
    for (; t < until; t++)
      for (AppCue &k : settle_cues(a, t, net))
        all.push_back(k);
    return all;
  };
  std::vector<AppCue> got = run(t + 40);
  NCHECK(a.flag() == 'Y' && a.snap().race.flag == 'Y' && got.empty(), "kept through the header");
  // Green inside 90 s of the caution: the band alone
  net.bodies["cf.nascar.com"] = feed_head(149, 1);
  got = run(t + 40);
  NCHECK(a.flag() == 0 && got.empty(), "green under 90 s: the band only (%d cues)", (int) got.size());
  a.frame(128, 64, t, f);
  NCHECK(text_at(f, "Lap 143/500") != nullptr && (f.sky.race & kTrackState) == kTrackGreen, "back to green");
  net.bodies["cf.nascar.com"] = feed_head(160, 2);
  got = run(t + 100);
  NCHECK(a.flag() == 'Y' && got.size() == 1 && got[0].args.dist == kWaveYellow, "the next caution");
  net.bodies["cf.nascar.com"] = feed_head(166, 1);
  got = run(t + 100);
  NCHECK(a.flag() == 0 && got.size() == 1 && got[0].args.dist == kWaveGreen && got[0].say == "GREEN FLAG",
         "green after 90 s");
  // The feed's red flag, then the restart
  net.bodies["cf.nascar.com"] = feed_head(165, 3);
  got = run(t + 40);
  NCHECK(a.flag() == 'R' && got.size() == 1 && got[0].args.dist == kWaveRed && got[0].say == "RED FLAG",
         "a red flag from the feed");
  net.bodies["cf.nascar.com"] = feed_head(166, 2);
  got = run(t + 40);
  NCHECK(a.flag() == 'Y', "yellow under the red");
  // Failing: backs off, then the caution goes stale quietly
  net.bodies.erase("cf.nascar.com");
  const size_t before = net.asked.size();
  got = run(t + 6 * 60);
  size_t feeds = 0;
  for (size_t k = before; k < net.asked.size(); k++)
    feeds += net.asked[k] == kNascarFeedUrl ? 1 : 0;
  NCHECK(feeds >= 3 && feeds <= 5 && a.flag() == 0 && got.empty(), "backed off (%d reads), then stale: no cue",
         (int) feeds);
  // A different race id comes back quietly
  net.bodies["cf.nascar.com"] = feed_head(150, 2, 5700);
  got = run(t + 10 * 60);
  NCHECK(a.flag() == 'Y' && got.empty(), "a feed taken afresh: no cue (%d)", (int) got.size());
  // No flag reads off the race
  NascarApp b;
  Net fin = nascar_net(slurp("fixtures/racing_header_nascar_final.json"));
  fin.bodies["cf.nascar.com"] = feed_head(500, 2);
  settle(b, at("2026-11-02T03:00:00Z"), fin);
  for (const std::string &u : fin.asked)
    NCHECK(u.find("nascar.com") == std::string::npos, "no feed after the race: %s", u.c_str());
  NCHECK(b.flag() == 0 && b.snap().race.flag == 0, "no flag");
}

// The finish under caution or red: no green flag
void test_feed_finish() {
  for (const int under : {2, 3}) {
    NascarApp a;
    Net net = nascar_net(live_body(498));
    int64_t t = at("2026-11-01T21:00:00Z");
    net.bodies["cf.nascar.com/live/feeds/live-feed.json"] = feed_head(498, 1);
    settle(a, t, net);
    net.bodies["cf.nascar.com/live/feeds/live-feed.json"] = feed_head(498, under);
    std::vector<AppCue> got;
    for (const int64_t end = t + 200; t < end; t++)
      for (AppCue &k : settle_cues(a, t, net))
        got.push_back(k);
    NCHECK(a.flag() == (under == 2 ? 'Y' : 'R') && got.size() == 1, "under %d: its cue", under);
    net.bodies["cf.nascar.com/live/feeds/live-feed.json"] = feed_head(500, 4);
    got.clear();
    for (const int64_t end = t + 200; t < end; t++)
      for (AppCue &k : settle_cues(a, t, net))
        got.push_back(k);
    NCHECK(a.flag() == 0 && a.snap().race.flag == 0, "under %d, then checkered: the flag down", under);
    bool green = false;
    for (const AppCue &k : got)
      green = green || k.args.dist == kWaveGreen;
    NCHECK(!green, "under %d, then checkered: no green flag (%d cues)", under, (int) got.size());
  }
}

// As start_app_job_ and apply_app_job_ schedule, a second a pass
struct Sched {
  NascarApp &a;
  Net &net;
  Sched(NascarApp &app, Net &n) : a(app), net(n) {}
  int espn_status{200};  // ESPN's answer; 200 serves the body
  uint32_t retry_ms{0};  // a refusal's Retry-After
  HostWait w;             // ESPN's host
  Backoff espn_run;       // Game Day's ESPN wait
  uint32_t espn_since{0}, espn_ms{0}, last_ms{0}, rnd{7}, drawn_ms{0}, redraw{0};
  size_t espn{0}, feed{0}, side_touched{0};
  int64_t feed_ok{0};  // the last flag read's time
  std::vector<int64_t> espn_at;
  std::vector<AppCue> cues;
  AppFrame f;

  void draw(int64_t t, uint32_t ms) {
    f = AppFrame{};
    a.frame(192, 64, t, f);
    drawn_ms = ms;
    redraw = a.redraw_ms();
  }
  void pass(int64_t t, uint32_t ms) {
    if (drawn_ms == 0 || ms - drawn_ms >= redraw)
      draw(t, ms);
    const uint32_t wait = espn_ms != 0 && ms - espn_since < espn_ms ? espn_ms - (ms - espn_since) : 0;
    app_env().espn_wait_ms = wait;
    AppRequest rq;
    if (!app_read_due(a, true, false, w, wait, last_ms, ms, t) || !a.request(t, rq))
      return;
    last_ms = ms | 1;
    net.asked.push_back(rq.url);
    const bool from_espn = rq.url.find("espn.com") != std::string::npos;
    std::string body = body_for(net, rq.url);
    if (from_espn && espn_status != 200)
      body.clear();
    const int status = !body.empty() ? 200 : from_espn ? espn_status : 500;
    const bool refused = is_throttle_status(status);
    const bool ok = !body.empty() && read_body(a, body, t);
    (from_espn ? espn : feed)++;
    if (from_espn)
      espn_at.push_back(t);
    else if (ok)
      feed_ok = t;
    a.ended(AppResult{status, refused, refused ? retry_ms : 0});
    const HostWait before = w;
    if (ok && !rq.side) {
      w.clear();
    } else if (!ok && !rq.side) {
      if (refused && app_refused_espn(rq.url, status) && wait == 0) {
        espn_ms = espn_run.fail(true, retry_ms, rnd);
        espn_since = ms;
      }
      rnd = rnd * 1664525u + 1013904223u;
      app_read_failed(&a, w, refused, retry_ms, rnd, ms);
    }
    if (rq.side && (w.run.streak != before.run.streak || w.wait_ms != before.wait_ms))
      side_touched++;
    a.apply(ok, t);
    AppCue c;
    if (a.cue(c))
      cues.push_back(c);
    draw(t, ms);
  }
  // Passes until the band is green; its time
  int64_t run_until_green(int64_t &t, uint32_t &ms, int64_t span) {
    const int64_t end = t + span;
    for (; t < end && (f.sky.race & kTrackState) != kTrackGreen; t++, ms += 1000)
      pass(t, ms);
    return t;
  }
};

bool waves_green(const std::vector<AppCue> &all) {
  for (const AppCue &c : all)
    if (c.args.kind == AnimKind::RACE_FLAG && c.args.dist == kWaveGreen)
      return true;
  return false;
}

// ESPN failing or refusing under caution: the band still clears
void test_feed_espn_down() {
  struct Case {
    const char *what;
    int status;
    uint32_t retry_ms;
  };
  for (const Case &k : {Case{"500s", 500, 0}, Case{"429s, 10 minutes each", 429, 600000}}) {
    NascarApp a;
    Net net = nascar_net(live_body(143));
    net.bodies["cf.nascar.com/live/feeds/live-feed.json"] = feed_head(143, 2);
    Sched s(a, net);
    int64_t t = at("2026-11-01T21:00:00Z");
    uint32_t ms = 1000;
    for (const int64_t end = t + 40; t < end; t++, ms += 1000)
      s.pass(t, ms);
    NCHECK(a.flag() == 'Y' && (s.f.sky.race & kTrackState) == kTrackYellow && s.feed >= 1,
           "%s: the caution on screen", k.what);
    // ESPN goes; the feed's caution its last word
    s.espn_status = k.status;
    s.retry_ms = k.retry_ms;
    net.bodies.erase("cf.nascar.com/live/feeds/live-feed.json");
    const size_t espns = s.espn;
    s.cues.clear();
    s.run_until_green(t, ms, 60 * 60);
    // Stale after 3 minutes, redrawn then
    const int64_t last = s.feed_ok;
    NCHECK((s.f.sky.race & kTrackState) == kTrackGreen && t - last > 3 * 60 && t - last <= 3 * 60 + 2 &&
               text_at(s.f, "Caution L143") == nullptr && s.f.ticker.find("yellow flag") == std::string::npos,
           "%s: cleared %d s after the last read", k.what, (int) (t - last));
    NCHECK(!waves_green(s.cues), "%s: gone stale, no green flag", k.what);
    NCHECK(s.side_touched == 0, "%s: no side read moved ESPN's wait", k.what);
    if (k.status == 429)
      NCHECK(s.espn_ms >= 600000 && s.espn - espns == 1, "%s: Game Day waits %u s, %d ESPN reads", k.what,
             s.espn_ms / 1000, (int) (s.espn - espns));
  }
  // The device page too, with nothing drawn
  NascarApp b;
  Net net = nascar_net(live_body(143));
  net.bodies["cf.nascar.com/live/feeds/live-feed.json"] = feed_head(143, 2);
  int64_t t = at("2026-11-01T21:00:00Z");
  settle(b, t, net);
  JsonDocument d;
  b.state(d.to<JsonObject>(), t + 60);
  NCHECK(std::string(d["status"] | "").find("yellow flag") != std::string::npos, "the page: under caution");
  JsonDocument e;
  b.state(e.to<JsonObject>(), t + 3 * 60 + 1);
  NCHECK(std::string(e["status"] | "").find("yellow flag") == std::string::npos && b.flag() == 0,
         "the page: gone stale: %s", (const char *) (e["status"] | ""));
}

// Flag reads leave ESPN's own reads and backoff alone
void test_feed_espn_timing() {
  NascarApp a;
  Net net = nascar_net(live_body(143));
  Sched s(a, net);
  int64_t t = at("2026-11-01T21:00:00Z");
  uint32_t ms = 1000;
  for (const int64_t end = t + 10 * 60; t < end; t++, ms += 1000)
    s.pass(t, ms);
  int lo = INT32_MAX, hi = 0;
  for (size_t i = 1; i < s.espn_at.size(); i++) {
    lo = std::min(lo, (int) (s.espn_at[i] - s.espn_at[i - 1]));
    hi = std::max(hi, (int) (s.espn_at[i] - s.espn_at[i - 1]));
  }
  NCHECK(s.feed >= 15 && s.espn >= 18 && lo >= 29 && hi <= 32, "ESPN every %d-%d s beside %d flag reads", lo, hi,
         (int) s.feed);
  // ESPN failing: its backoff grows under the flag reads
  s.espn_status = 500;
  uint8_t most = 0;
  for (const int64_t end = t + 10 * 60; t < end; t++, ms += 1000) {
    s.pass(t, ms);
    most = std::max(most, s.w.run.streak);
  }
  NCHECK(most >= 3 && s.w.run.streak == most && s.side_touched == 0, "streak %d, kept through flag reads", (int) most);
  s.espn_status = 200;
  for (const int64_t end = t + 5 * 60; t < end; t++, ms += 1000)
    s.pass(t, ms);
  NCHECK(s.w.run.streak == 0 && a.fails() == 0, "an ESPN read clears it");
}

// ESPN's own flag for NASCAR is never taken
void test_espn_flag_ignored() {
  for (const char *fl : {"YELLOW", "CAUTION", "RED"}) {
    JsonDocument doc;
    deserializeJson(doc, live_body(143));
    doc["sports"][0]["leagues"][0]["events"][0]["fullStatus"]["flag"] = fl;
    std::string body;
    serializeJson(doc, body);
    NascarApp a;
    Net net = nascar_net(body);
    net.bodies["cf.nascar.com/live/feeds/live-feed.json"] = feed_head(143, 1);
    settle(a, at("2026-11-01T21:00:00Z"), net);
    AppFrame f;
    a.frame(192, 64, at("2026-11-01T21:00:00Z"), f);
    NCHECK(a.snap().valid && a.flag() == 0 && a.snap().race.flag == 0 && (f.sky.race & kTrackState) == kTrackGreen &&
               text_at(f, "Lap 143/500") != nullptr,
           "ESPN's %s: green", fl);
  }
}

// Board team NASCAR too: one header read per poll.
void test_shared_read() {
  NascarApp a;
  Net net = nascar_net(live_body(143));
  const std::string body = live_body(143);
  const int64_t t0 = at("2026-11-01T21:00:00Z");
  NCHECK(!a.share(League::F1) && !a.share(League::PGA), "another league's header isn't its own");
  int board = 0, own = 0;
  for (int64_t t = t0; t < t0 + 10 * 60; t++) {
    // Game Day's board, every 30 seconds
    if ((t - t0) % 30 == 0 && a.share(League::NASCAR)) {
      a.apply(read_body(a, body, t), t);
      board++;
    }
    AppRequest rq;
    if (a.request(t, rq)) {
      own += rq.url == kNascarFeedUrl ? 0 : 1;
      a.apply(read_body(a, body_for(net, rq.url), t), t);
    }
  }
  NCHECK(board == 20 && own == 0, "the board's read serves both: %d board, %d own", board, own);
  NCHECK(a.snap().valid && a.ext().n_field == 37 && a.fails() == 0, "the display took it: %d", (int) a.ext().n_field);
  // A follow change re-reads now, through either
  NCHECK(a.set("nascarfollow", std::to_string(kDillon)) == AppSet::CHANGED && a.poll_ms(t0 + 600) == 0, "refresh");
  NCHECK(a.share(League::NASCAR), "taken by the board's next read");
  NCHECK(read_body(a, body, t0 + 601), "parsed with the follow");
  a.apply(true, t0 + 601);
  AppRequest fq;
  NCHECK(a.ext().follow_x[0].id == kDillon && (!a.request(t0 + 601, fq) || fq.url == kNascarFeedUrl),
         "their row, no read of its own");
  if (!fq.url.empty())
    a.apply(read_body(a, body_for(net, fq.url), t0 + 601), t0 + 601);
  // A dropped share leaves it to read itself
  NCHECK(a.share(League::NASCAR) && !a.share(League::NASCAR), "one at a time");
  a.dropped();
  // Game Day stops: its own read within half a poll more
  int64_t t = t0 + 602;
  AppRequest rq;
  for (; t < t0 + 700; t++) {
    if (!a.request(t, rq))
      continue;
    if (rq.url != kNascarFeedUrl)
      break;
    a.apply(read_body(a, body_for(net, rq.url), t), t);
  }
  NCHECK(t >= t0 + 601 + 30 && t <= t0 + 601 + 45, "own read %d s on", (int) (t - t0 - 601));
  a.apply(read_body(a, body_for(net, rq.url), t), t);
  NCHECK(a.poll_ms(t) <= 30000 && a.poll_ms(t) > 0, "back to its own poll: %u", a.poll_ms(t));
}

}  // namespace

int run_app_nascar_tests(int &total_checks) {
  test_parse_ext();
  test_status_words();
  test_live();
  test_final_and_after();
  test_pre();
  test_set();
  test_shared_read();
  test_cues();
  test_feed_head();
  test_feed_flag();
  test_feed_finish();
  test_feed_espn_down();
  test_feed_espn_timing();
  test_espn_flag_ignored();
  app_env() = AppEnv{};
  total_checks += checks;
  printf("nascar display: %d checks, %d failures\n", checks, failures);
  return failures;
}
