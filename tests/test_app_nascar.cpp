// The NASCAR display: its parse extras, reads, picks and cards.
#include <ArduinoJson.h>

#include <cstdio>
#include <cstring>
#include <string>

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
std::string live_body(int lap) {
  JsonDocument doc;
  deserializeJson(doc, slurp("fixtures/racing_header_nascar_final.json"));
  JsonObject ev = doc["sports"][0]["leagues"][0]["events"][0];
  ev["fullStatus"]["period"] = lap;
  JsonObject type = ev["fullStatus"]["type"];
  type["name"] = "STATUS_IN_PROGRESS";
  type["state"] = "in";
  type["completed"] = false;
  type["shortDetail"] = "Lap " + std::to_string(lap);
  for (JsonObject c : ev["competitors"].as<JsonArray>())
    c["winner"] = false;
  std::string out;
  serializeJson(doc, out);
  return out;
}

Net nascar_net(const std::string &header) {
  Net n;
  n.bodies["scoreboard/header"] = header;
  n.bodies["dates="] = slurp("fixtures/racing_calendar_nascar_2026.json");
  return n;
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
  NCHECK(net.asked.size() == 1 && net.asked[0].find("league=nascar-premier") != std::string::npos, "one header read");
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
      own++;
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
  NCHECK(a.ext().follow_x[0].id == kDillon && a.poll_ms(t0 + 601) != 0, "their row, no read of its own");
  // A dropped share leaves it to read itself
  NCHECK(a.share(League::NASCAR) && !a.share(League::NASCAR), "one at a time");
  a.dropped();
  // Game Day stops: its own read within half a poll more
  int64_t t = t0 + 602;
  AppRequest rq;
  while (t < t0 + 700 && !a.request(t, rq))
    t++;
  NCHECK(t >= t0 + 601 + 30 && t <= t0 + 601 + 45, "own read %d s on", (int) (t - t0 - 601));
  a.apply(read_body(a, body_for(net, rq.url), t), t);
  NCHECK(a.poll_ms(t) == 30000, "back to its own poll: %u", a.poll_ms(t));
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
  app_env() = AppEnv{};
  total_checks += checks;
  printf("nascar display: %d checks, %d failures\n", checks, failures);
  return failures;
}
