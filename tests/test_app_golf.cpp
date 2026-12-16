// The Golf display: its parse extras, reads, picks and cards.
#include <ArduinoJson.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "app_golf.h"
#include "board_app_check.h"
#include "espn_parse_impl.h"

using namespace espn;
using namespace board_check;

namespace {

int checks = 0;
int failures = 0;

#define GCHECK(cond, ...)                         \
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

const uint32_t kWannasaen = 4832026;  // T15: outside the kept ten
const uint32_t kIwai = 5129950;

Net golf_net(const char *header) {
  Net n;
  n.bodies["scoreboard/header"] = slurp(header);
  n.bodies["dates=2027"] = slurp("fixtures/golf_calendar_pga_2027.json");
  n.bodies["dates=2026"] = slurp("fixtures/golf_calendar_pga_2026.json");
  return n;
}

// Every card on every layout keeps to the frame's limits.
void check_cards(const GolfApp &a, int64_t now, const char *what) {
  const std::vector<Drawn> all = every_card(a, now);
  print_cards(what, all);
  GCHECK(!all.empty(), "%s: some card", what);
  for (const Drawn &d : all) {
    GCHECK(d.f.texts.size() <= kAppTexts, "%s %s %dx%d: %d labels before the trim", what, lb_card_key(d.card), d.w,
           d.h, (int) d.f.texts.size());
    GCHECK(d.f.art.size() <= kAppArt, "%s: art", what);
    GCHECK(d.f.rows.name.size() <= (size_t) kAppRows, "%s: %d rows", what, (int) d.f.rows.name.size());
    GCHECK(app_frame_board(d.f), "%s %s %dx%d: draws something", what, lb_card_key(d.card), d.w, d.h);
    GCHECK(!d.f.ticker.empty(), "%s %s: a ticker", what, lb_card_key(d.card));
    AppFrame f = d.f;
    app_frame_trim(f);
    for (const std::string &p : app_frame_problems(f, d.w, d.h))
      GCHECK(false, "%s %s %dx%d: %s", what, lb_card_key(d.card), d.w, d.h, p.c_str());
  }
}

void test_parse_ext() {
  const std::string body = slurp("fixtures/golf_header_lpga_live.json");
  // The team board's read: no ids, nothing new
  GameSnapshot team;
  GCHECK(parse_golf(body, team) == 1 && team.golf.rows.size() == kGolfRows, "team read");
  GCHECK(sizeof(GolfRow) == 56, "golf rows keep their size: %d", (int) sizeof(GolfRow));
  // The display's read: same rows, and the extras
  JsonDocument filter, doc;
  espn::detail::fill_golf_filter_ext(filter);
  GCHECK(!deserializeJson(doc, body, DeserializationOption::Filter(filter)), "ext doc");
  GolfExt ext;
  ext.want[0] = kWannasaen;
  ext.want[2] = kIwai;
  GameSnapshot g;
  GCHECK(espn::detail::golf_from_doc(doc.as<JsonObjectConst>(), g, &ext) == 1, "ext read");
  GCHECK(g.golf.rows.size() == team.golf.rows.size(), "same rows");
  for (size_t i = 0; i < g.golf.rows.size() && i < team.golf.rows.size(); i++)
    GCHECK(strcmp(g.golf.rows[i].name, team.golf.rows[i].name) == 0 && g.golf.rows[i].place == team.golf.rows[i].place,
           "row %d", (int) i);
  const GolfRowExt &top = ext.rows_x[0];
  GCHECK(top.id == kIwai && top.today_known && top.today == -3 && top.move == -4 && top.start_hole == 1, "Iwai's extras");
  GCHECK(ext.rows_x[1].today_known && ext.rows_x[1].today == 0, "E(4) is even today");
  GCHECK(ext.rows_x[9].start_hole == 10, "a back-nine start");
  const GolfRow &w = ext.follow[0];
  const GolfRowExt &wx = ext.follow_x[0];
  GCHECK(wx.id == kWannasaen && std::string(w.name) == "Wannasaen" && w.place == 15 && w.tie, "followed at T15");
  GCHECK(w.to_par == -8 && wx.today == -4 && w.thru == 14 && wx.move == -16, "her numbers");
  GCHECK(ext.follow_x[1].id == 0 && ext.follow_x[2].id == kIwai, "want order kept, none for 0");
  GCHECK(ext.n_field == 21 && ext.field[0].id == kIwai && std::string(ext.field[0].name) == "Aki Iwai", "field: %d",
         (int) ext.n_field);
  // The field stops at its cap
  const std::string big = slurp("fixtures/golf_header_pga_suspended.json");
  JsonDocument d2;
  deserializeJson(d2, big, DeserializationOption::Filter(filter));
  GolfExt e2;
  espn::detail::golf_from_doc(d2.as<JsonObjectConst>(), g, &e2);
  GCHECK(e2.n_field == 25, "the whole 25 listed: %d", (int) e2.n_field);
  // read_today's edges and odd ids
  GolfExt e3;
  JsonDocument d3;
  deserializeJson(d3, R"J({"sports":[{"leagues":[{"events":[{"id":"1","date":"2026-11-05T05:00:00Z",
    "fullStatus":{"type":{"name":"STATUS_IN_PROGRESS","state":"in"}},"competitors":[
    {"id":"7","order":1,"place":1,"lastName":"A","score":"-1","status":{"todayDetail":"+12(9)"},"movement":300},
    {"id":"x8","order":2,"place":2,"lastName":"B","score":"E","status":{"todayDetail":"(F)"}}]}]}]}]})J");
  e3.want[0] = 7;
  e3.want[1] = 8;
  GameSnapshot g3;
  GCHECK(espn::detail::golf_from_doc(d3.as<JsonObjectConst>(), g3, &e3) == 1, "small doc");
  GCHECK(e3.follow_x[0].today == 12 && e3.follow_x[0].move == 99 && e3.follow_x[1].id == 0, "edges");
  GCHECK(!e3.rows_x[1].today_known && e3.n_field == 1, "odd today, odd id");
}

void test_live() {
  GolfApp a;
  Net net = golf_net("fixtures/golf_header_lpga_live.json");
  a.set("golftour", "lpga");
  int64_t now = at("2026-11-07T03:00:00Z");
  settle(a, now, net);
  GCHECK(net.asked.size() == 1 && net.asked[0].find("league=lpga") != std::string::npos, "one header read: %s",
         net.asked.empty() ? "" : net.asked[0].c_str());
  GCHECK(!a.busy(now), "golf never keeps the panel up at night");
  GCHECK(a.poll_ms(now) == 0 || a.poll_ms(now) >= 60000, "a minute in a round");
  LbCard list[5];
  GCHECK(a.rotation(now, list, 5) == 1 && list[0] == LbCard::LIVE, "live alone with nobody followed");
  check_cards(a, now, "golf live");
  // Follow from the field, outside the top ten
  GCHECK(a.set("golffollow", std::to_string(kWannasaen)) == AppSet::CHANGED, "follow by id");
  GCHECK(std::string(a.picks().follow[0].name) == "Chanettee Wannasaen", "named from the field: %s",
         a.picks().follow[0].name);
  GCHECK(a.poll_ms(now) == 0, "reads again for their row");
  settle(a, now, net);
  GCHECK(a.ext().follow_x[0].id == kWannasaen, "their row");
  GCHECK(a.rotation(now, list, 5) == 2 && list[1] == LbCard::FOLLOW, "follow card");
  GCHECK(BoardApp::card_s(LbCard::LIVE, true) == 20 && BoardApp::card_s(LbCard::FOLLOW, true) == 8, "durations");
  check_cards(a, now, "golf live followed");
  for (const Drawn &d : every_card(a, now)) {
    const std::string words = frame_words(d.f);
    GCHECK(words.find("Wannas") != std::string::npos, "%s %dx%d shows her: %s", lb_card_key(d.card), d.w, d.h,
           words.c_str());
    if (d.card == LbCard::LIVE && d.h == 64)
      GCHECK(d.f.rows.pos.size() == 6 && d.f.rows.pos[5] == "15" && d.f.rows.name_color[5] == (int) kLbFollowInk,
             "takes the last row: %s", d.f.rows.pos.empty() ? "" : d.f.rows.pos.back().c_str());
    if (d.card == LbCard::LIVE && d.h == 128)
      GCHECK(words.find("T15 Wannasaen -8 thru 14") != std::string::npos, "the strip: %s", words.c_str());
    if (d.card == LbCard::FOLLOW)
      GCHECK(d.f.ticker.find("Wannasaen T15 -8, today -4 thru 14, up 16") != std::string::npos, "ticker: %s",
             d.f.ticker.c_str());
  }
  // Followed inside the shown rows: gold, no swap
  a.set("golffollow", std::to_string(kIwai));
  settle(a, now, net);
  AppFrame f;
  int64_t t = now;
  while (a.card(t) != LbCard::LIVE)
    t++;
  a.frame(128, 64, t, f);
  GCHECK(f.rows.name_color[0] == (int) kLbFollowInk && f.rows.name[0] == "Iwai", "gold in place");
  // The state the page reads
  JsonDocument doc;
  a.state(doc.to<JsonObject>(), now);
  GCHECK(doc["tour"] == "lpga" && doc["max"] == 4 && doc["phase"] == "live", "state basics");
  GCHECK(doc["follow"].size() == 2 && doc["follow"][0]["id"] == kWannasaen && doc["follow"][0]["pos"] == "T15" &&
             doc["follow"][0]["score"] == "-8" && doc["follow"][0]["thru"] == "14",
         "follow state");
  GCHECK(doc["field"].size() == 21 && doc["field"][0]["name"] == "Aki Iwai" && doc["field"][0]["num"].isNull(),
         "field state");
  GCHECK(doc["event"] == "TOTO Japan Classic" && doc["status"] == "Round 3" && doc["read"] == now, "event state");
  GCHECK(doc["card"] == "live" || doc["card"] == "follow", "card state");
}

void test_final_and_after() {
  GolfApp a;
  Net net = golf_net("fixtures/golf_header_kft_final.json");
  int64_t now = at("2026-10-12T02:00:00Z");
  settle(a, now, net);
  LbCard list[5];
  GCHECK(a.rotation(now, list, 5) == 2 && list[0] == LbCard::FINAL && list[1] == LbCard::LIVE, "final, then order");
  GCHECK(a.last().valid && std::string(a.last().winner) == "Hitt" && std::string(a.last().line) == "Won at -20" &&
             a.last().n_top == 4,
         "the winner kept: %s", a.last().line);
  // The calendar after a final
  GCHECK(net.asked.size() == 2 && net.asked[1].find("dates=2026") != std::string::npos, "calendar after the final");
  GCHECK(a.calendar_next().valid, "next known");
  check_cards(a, now, "golf final");
  for (const Drawn &d : every_card(a, now))
    if (d.card == LbCard::FINAL)
      GCHECK(frame_words(d.f).find("HITT") != std::string::npos, "the winner big");
  // Three days on: next and last
  const int64_t later = now + 3 * 86400;
  GCHECK(a.rotation(later, list, 5) == 2 && list[0] == LbCard::NEXT && list[1] == LbCard::LAST, "next and last");
  check_cards(a, later, "golf after");
  // The calendar at most every 6 hours
  int cal = 0;
  for (int64_t t = later; t < later + 12 * 3600; t += 60) {
    int64_t when;
    if (a.next_read(t, when) == BoardApp::Read::NONE || when > t)
      continue;
    serve(a, t, net);
  }
  for (const std::string &u : net.asked)
    cal += u.find("dates=") != std::string::npos ? 1 : 0;
  GCHECK(cal <= 3, "calendar reads in 12 hours: %d", cal);
}

void test_pre_and_none() {
  GolfApp a;
  Net net = golf_net("fixtures/golf_header_champions_pre.json");
  int64_t now = at("2026-11-10T15:00:00Z");
  settle(a, now, net);
  LbCard list[5];
  GCHECK(a.rotation(now, list, 5) == 1 && list[0] == LbCard::NEXT, "next before the event");
  check_cards(a, now, "golf pre");
  AppFrame f;
  a.frame(128, 64, now, f);
  const std::string w = frame_words(f);
  GCHECK(w.find("Phoenix Country Club") != std::string::npos && w.find("Nov 12-15") != std::string::npos &&
             w.find("Thu") != std::string::npos,
         "venue, dates, day: %s", w.c_str());
  GCHECK(net.asked.size() == 1, "no calendar before the event");
  // Nothing listed, the season over: next season's list
  GolfApp b;
  Net none = golf_net("fixtures/golf_header_none.json");
  now = at("2026-12-20T15:00:00Z");
  settle(b, now, none);
  GCHECK(none.asked.size() == 3 && none.asked[2].find("dates=2027") != std::string::npos, "two calendar passes: %d",
         (int) none.asked.size());
  GCHECK(b.calendar_next().valid && b.calendar_next().name == "The American Express", "next season's first");
  check_cards(b, now, "golf none");
  // Under way with nobody listed: the event's words
  {
    JsonDocument d;
    deserializeJson(d, slurp("fixtures/golf_header_champions_pre.json"));
    JsonObject type = d["sports"][0]["leagues"][0]["events"][0]["fullStatus"]["type"];
    type["name"] = "STATUS_IN_PROGRESS";
    type["state"] = "in";
    std::string body;
    serializeJson(d, body);
    GolfApp e;
    Net on;
    on.bodies["scoreboard/header"] = body;
    const int64_t t = at("2026-11-12T20:00:00Z");
    settle(e, t, on);
    AppFrame f;
    e.frame(128, 64, t, f);
    GCHECK(f.message == "Golf" && f.ticker.find("Charles Schwab Cup Championship") == 0, "says the event: %s",
           f.ticker.c_str());
  }
  // Never read: the message
  GolfApp c;
  AppFrame m;
  c.frame(64, 64, now, m);
  GCHECK(!app_frame_board(m) && m.message == "Golf" && m.ticker == "Reading the PGA Tour schedule", "says so: %s",
         m.ticker.c_str());
}

void test_refused_and_failing() {
  GolfApp a;
  Net net = golf_net("fixtures/golf_header_lpga_live.json");
  const int64_t now = at("2026-11-07T03:00:00Z");
  HostWait w;
  // Game Day's ESPN wait holds the read
  GCHECK(a.reads_espn(), "reads ESPN");
  GCHECK(!app_read_due(a, true, false, w, 30000, 0, 1000, now), "waits with Game Day");
  GCHECK(app_read_due(a, true, false, w, 0, 0, 1000, now), "reads without it");
  GCHECK(app_refused_espn(header_url(League::PGA), 429) && !app_refused_espn(header_url(League::PGA), 500),
         "its 429 starts Game Day's wait");
  GCHECK(a.hosts()[0] == nullptr, "no host of its own");
  net.down = true;
  for (int i = 0; i < 3; i++)
    serve(a, now + i, net);
  GCHECK(a.fails() == 3, "three failures");
  AppFrame f;
  a.frame(64, 64, now, f);
  GCHECK(f.message == "Golf" && f.ticker == "Can't reach the PGA Tour schedule", "says so: %s", f.ticker.c_str());
  JsonDocument doc;
  a.state(doc.to<JsonObject>(), now);
  GCHECK(doc["failing"] == true && doc["phase"] == "none", "state says so");
}

void test_set_and_prefs() {
  GolfApp a;
  a.setup();
  GCHECK(a.set("golftour", "pga") == AppSet::SAME && a.set("golftour", "PGA") == AppSet::REFUSED &&
             a.set("golftour", "") == AppSet::REFUSED && a.set("golftour", "both") == AppSet::REFUSED,
         "tour values");
  GCHECK(a.set("golftour", "lpga") == AppSet::CHANGED && a.picks().tour == 1, "lpga");
  for (const char *bad : {"", "abc", "0", "007", "-5", "12345678901", "4294967296", "1 2", ":Name"})
    GCHECK(a.set("golffollow", bad) == AppSet::REFUSED, "refused id \"%s\"", bad);
  GCHECK(a.set("golffollow", "4294967295") == AppSet::REFUSED, "unnamed and not in the field");
  GCHECK(a.set("golffollow", "11:Nelly Korda") == AppSet::CHANGED, "named");
  GCHECK(a.set("golffollow", "11:Nelly Korda") == AppSet::SAME && a.set("golffollow", "11") == AppSet::SAME, "same");
  GCHECK(a.set("golffollow", "11:  N\xC3\xA9lly  ") == AppSet::CHANGED && std::string(a.picks().follow[0].name) == "Nelly",
         "folded, trimmed: %s", a.picks().follow[0].name);
  GCHECK(a.set("golffollow", "12:A\x01" "B") == AppSet::CHANGED && std::string(a.picks().follow[1].name) == "AB",
         "no control characters");
  GCHECK(a.set("golffollow", "13:" + std::string(40, 'x')) == AppSet::CHANGED &&
             strlen(a.picks().follow[2].name) == 23,
         "cut to fit");
  GCHECK(a.set("golffollow", "14:D") == AppSet::CHANGED && a.set("golffollow", "15:E") == AppSet::REFUSED,
         "four at most");
  GCHECK(a.set("golfunfollow", "12") == AppSet::CHANGED && a.picks().follow[1].id == 13 && a.picks().follow[3].id == 0,
         "unfollow packs");
  GCHECK(a.set("golfunfollow", "12") == AppSet::SAME && a.set("golfunfollow", "x") == AppSet::REFUSED, "unfollow edges");
  GCHECK(a.set("nascarfollow", "1:A") == AppSet::REFUSED && a.set("mkt", "1") == AppSet::REFUSED, "not its keys");
  GCHECK(std::string(a.set_keys()[0]) == "golftour" && std::string(a.set_keys()[1]) == "golffollow" &&
             std::string(a.set_keys()[2]) == "golfunfollow" && std::string(a.set_keys()[3]) == "golfanim" &&
             a.set_keys()[4] == nullptr,
         "keys");
  // Animations: on by default, a switch saved in the blob
  GCHECK(a.anim_on() && a.set("golfanim", "1") == AppSet::SAME && a.set("golfanim", "yes") == AppSet::REFUSED,
         "animations on");
  GCHECK(a.set("golfanim", "0") == AppSet::CHANGED && !a.anim_on() && a.picks().anim_off == 1, "animations off");
  // The blob saved and loaded
  GolfApp b;
  GCHECK(b.prefs_size() == sizeof(BoardPrefs), "blob size");
  memcpy(b.prefs(), a.prefs(), a.prefs_size());
  b.setup();
  GCHECK(b.picks().tour == 1 && b.picks().follow[0].id == 11 && b.picks().follow[1].id == 13 &&
             b.picks().follow[2].id == 14 && std::string(b.picks().follow[0].name) == "Nelly" && !b.anim_on(),
         "round trip");
  {
    // A blob saved before the switch had 0 there
    BoardPrefs old{};
    old.tour = 1;
    old.follow[0].id = 5;
    memcpy(old.follow[0].name, "Ko", 3);
    GolfApp o;
    memcpy(o.prefs(), &old, sizeof old);
    o.setup();
    GCHECK(o.anim_on() && o.picks().tour == 1 && o.picks().follow[0].id == 5, "older blob: animations on");
    JsonDocument doc;
    o.state(doc.to<JsonObject>(), 0);
    GCHECK(doc["anim"] == true, "state says anim");
    GCHECK(a.set("golfanim", "1") == AppSet::CHANGED && a.anim_on(), "animations back on");
  }
  BoardPrefs junk;
  memset(&junk, 0xAB, sizeof junk);
  junk.ver = 1;
  junk.follow[1] = junk.follow[0];
  junk.follow[2].id = 0;
  junk.follow[3].id = 77;
  GolfApp c;
  memcpy(c.prefs(), &junk, sizeof junk);
  c.setup();
  GCHECK(c.picks().tour == 0 && c.anim_on() && board_follow_count(c.picks()) == 2 &&
             strlen(c.picks().follow[0].name) == 23,
         "junk cleaned: %d", (int) board_follow_count(c.picks()));
  junk.ver = 9;
  memcpy(c.prefs(), &junk, sizeof junk);
  c.setup();
  GCHECK(board_follow_count(c.picks()) == 0 && c.picks().ver == 1, "another version: defaults");
  // A tour change starts over
  GolfApp d;
  Net net = golf_net("fixtures/golf_header_lpga_live.json");
  const int64_t now = at("2026-11-07T03:00:00Z");
  settle(d, now, net);
  GCHECK(d.snap().valid && d.ext().n_field == 21, "read");
  GCHECK(d.set("golftour", "lpga") == AppSet::CHANGED && !d.snap().valid && d.ext().n_field == 0 &&
             d.poll_ms(now) == 0,
         "cleared");
}

void test_between_events_field() {
  GolfApp a;
  Net net = golf_net("fixtures/golf_header_lpga_live.json");
  int64_t now = at("2026-11-07T03:00:00Z");
  settle(a, now, net);
  // The next event's header lists nobody yet
  net.bodies["scoreboard/header"] = slurp("fixtures/golf_header_champions_pre.json");
  now += 4 * 86400;
  a.set("golffollow", "4832026");
  settle(a, now, net);
  GCHECK(a.snap().golf.phase == GolfPhase::PRE && a.ext().n_field == 21, "the last field stays for the search");
  LbCard list[5];
  GCHECK(a.ext().follow_x[0].id == 0 && a.rotation(now, list, 5) == 1 && list[0] == LbCard::NEXT, "nobody to show");
}

// The board's header serves the display's tour alone.
void test_share_tour() {
  GolfApp a;
  GCHECK(!a.share(League::LPGA) && !a.share(League::NASCAR), "PGA by default");
  GCHECK(a.share(League::PGA), "its tour");
  a.dropped();
  a.set("golftour", "lpga");
  GCHECK(!a.share(League::PGA) && a.share(League::LPGA), "the LPGA once picked");
  Net net = golf_net("fixtures/golf_header_lpga_live.json");
  const int64_t now = at("2026-11-07T03:00:00Z");
  GCHECK(read_body(a, body_for(net, "scoreboard/header"), now), "parsed");
  a.apply(true, now);
  GCHECK(a.snap().valid && a.ext().n_field == 21 && a.poll_ms(now) != 0, "taken, no read of its own now");
}

}  // namespace

int run_app_golf_tests(int &total_checks) {
  test_parse_ext();
  test_live();
  test_final_and_after();
  test_pre_and_none();
  test_refused_and_failing();
  test_set_and_prefs();
  test_between_events_field();
  test_share_tour();
  app_env() = AppEnv{};
  total_checks += checks;
  printf("golf display: %d checks, %d failures\n", checks, failures);
  return failures;
}
