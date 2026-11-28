// The live ticker's game leaders, live odds and other scores.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "ArduinoJson.h"
#include "espn_parse.h"
#include "players.h"
#include "split.h"
#include "ticker_hold.h"

using namespace espn;

namespace {

int checks = 0;
int failures = 0;

#define LCHECK(cond)                                         \
  do {                                                       \
    checks++;                                                \
    if (!(cond)) {                                           \
      failures++;                                            \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    }                                                        \
  } while (0)

#define LCHECK_EQ(a, b)                                                                              \
  do {                                                                                               \
    checks++;                                                                                        \
    const std::string va = (a), vb = (b);                                                            \
    if (va != vb) {                                                                                  \
      failures++;                                                                                    \
      printf("FAIL %s:%d: %s\n  got  \"%s\"\n  want \"%s\"\n", __FILE__, __LINE__, #a, va.c_str(), \
             vb.c_str());                                                                            \
    }                                                                                                \
  } while (0)

std::string slurp(const char *name) {
  std::ifstream f(std::string("fixtures/") + name, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

// The board's own read: field, leaders, odds
GameSnapshot board(const char *name, Sport sport, uint32_t team, bool tops = true) {
  GameSnapshot g;
  LCHECK(parse_event_str(slurp(name), sport, team, g, "", nullptr, tops));
  return g;
}

// The panel's ticker: no clock, as gameday.cpp sets it
TickerOptions opts() {
  TickerOptions o;
  o.clock = false;
  return o;
}

std::string line_of(const GameSnapshot &g) {
  std::string out;
  for (const TopLine &t : g.tops)
    out += (out.empty() ? "" : " | ") + std::string(t.name) + " " + t.stat;
  return out;
}

void test_names() {
  LCHECK_EQ(leader_name("J. Allen"), "ALLEN");
  LCHECK_EQ(leader_name("T.J. Hockenson"), "HOCKENSON");
  LCHECK_EQ(leader_name("J. Cook III"), "COOK III");
  LCHECK_EQ(leader_name("A. St. Brown"), "ST. BROWN");
  LCHECK_EQ(leader_name("S. Gilgeous-Alexander"), "GILGEOUS-ALEXANDER");
  LCHECK_EQ(leader_name("J. Jaquez Jr."), "JAQUEZ JR.");
  LCHECK_EQ(leader_name("L. Dončić"), "DONCIC");
  LCHECK_EQ(leader_name("Neymar"), "NEYMAR");
  // Longer than 18: at a space or hyphen
  LCHECK_EQ(leader_name("A. Abcdefghij Klmnopqrstu"), "ABCDEFGHIJ");
  LCHECK_EQ(leader_name("A. Abcdefghijklmnopqrstuvw"), "ABCDEFGHIJKLMNOPQR");
  LCHECK_EQ(leader_name(""), "");
}

void test_tops_parse() {
  // Football: the passer, rusher and receiver, ESPN's order
  const GameSnapshot buf = board("event_nfl_live.json", Sport::FOOTBALL, 2);
  LCHECK_EQ(line_of(buf), "ALLEN 5/12, 43 YDS, 1 INT | COOK III 13 CAR, 23 YDS | HOCKENSON 2 REC, 17 YDS");
  LCHECK(buf.tops.size() == 3 && buf.tops[0].athlete == 3918298);
  // Basketball: each side's summary, then a different top scorer
  const GameSnapshot min = board("event_nba_live.json", Sport::BASKETBALL, 16);
  LCHECK_EQ(line_of(min), "BALL 14 PTS, 7 AST | EDWARDS 19 PTS | NESMITH 19 PTS");
  const GameSnapshot ind = board("event_nba_live.json", Sport::BASKETBALL, 11);
  LCHECK_EQ(line_of(ind), "NESMITH 19 PTS | BALL 14 PTS, 7 AST | EDWARDS 19 PTS");
  const GameSnapshot ny = board("event_wnba_live.json", Sport::BASKETBALL, 9);
  LCHECK_EQ(line_of(ny), "STEWART 25 PTS | CANADA 14 PTS");
  // Baseball: the two MLB ratings, a player once
  const GameSnapshot atl = board("event_mlb_top.json", Sport::BASEBALL, 15);
  LCHECK_EQ(line_of(atl), "MAHLE 6.1 IP, 0 ER, 3 H, 4 K, BB | HARRIS II 1-2, R, BB, SB, K | TUCKER 1-2");
  // Hockey: points as goals when they match
  const GameSnapshot wsh = board("event_nhl_end.json", Sport::HOCKEY, 23);
  LCHECK_EQ(line_of(wsh), "WILSON 1 PT | BEAUVILLIER 1 G | RUST 1 G");
  // None before anyone scores, nor in soccer
  LCHECK(board("event_nhl_live.json", Sport::HOCKEY, 17).tops.empty());
  LCHECK(board("event_soccer_first_half.json", Sport::SOCCER, 2022).tops.empty());
  // At most four
  for (const GameSnapshot *g : {&buf, &min, &ind, &ny, &atl, &wsh})
    LCHECK(g->tops.size() <= kTopMax);
  // Live only: a final, pre-game, the watcher's read
  LCHECK(board("event_nba_final.json", Sport::BASKETBALL, 16).tops.empty());
  LCHECK(board("event_nfl_pre.json", Sport::FOOTBALL, 1).tops.empty());
  LCHECK(board("event_mlb_final.json", Sport::BASEBALL, 4).tops.empty());
  LCHECK(board("event_nba_live.json", Sport::BASKETBALL, 16, false).tops.empty());
  GameSnapshot w;
  const std::string nfl = slurp("event_nfl_live.json");
  LCHECK(parse_event(nfl, Sport::FOOTBALL, 2, w, "", nullptr, false));
  LCHECK(w.tops.empty() && w.home_win < 0);
}

void test_live_odds() {
  // ESPN drops US lines once play starts
  LCHECK(board("event_nfl_live.json", Sport::FOOTBALL, 2).odds.empty());
  LCHECK(board("event_nba_live.json", Sport::BASKETBALL, 16).odds.empty());
  LCHECK(board("event_mlb_top.json", Sport::BASEBALL, 15).over_under.empty());
  LCHECK(board("event_nhl_end.json", Sport::HOCKEY, 23).odds.empty());
  // The chance to win stands in
  LCHECK_EQ(live_odds_text(board("event_nfl_live.json", Sport::FOOTBALL, 2)), "BUF 69% to win");
  LCHECK_EQ(live_odds_text(board("event_nba_live.json", Sport::BASKETBALL, 16)), "MIN 56% to win");
  LCHECK_EQ(live_odds_text(board("event_wnba_live.json", Sport::BASKETBALL, 9)), "ATL 65% to win");
  LCHECK_EQ(live_odds_text(board("event_mlb_top.json", Sport::BASEBALL, 15)), "");
  LCHECK_EQ(live_odds_text(board("event_nhl_end.json", Sport::HOCKEY, 23)), "");
  // Soccer's in-play line, not the frozen pre-match one
  const GameSnapshot cru = board("event_soccer_first_half.json", Sport::SOCCER, 2022);
  LCHECK_EQ(cru.odds, "CRU -115");
  LCHECK_EQ(live_odds_text(cru), "Live odds CRU +100, draw +200, SAO +330 | O/U 1.5");
  const GameSnapshot sao = board("event_soccer_first_half.json", Sport::SOCCER, 2026);
  LCHECK_EQ(live_odds_text(sao), "Live odds SAO +330, draw +200, CRU +100 | O/U 1.5");
  LCHECK_EQ(live_odds_text(board("event_soccer_first_half.json", Sport::SOCCER, 2022, false)), "");
  LCHECK_EQ(live_odds_text(board("event_soccer_stoppage.json", Sport::SOCCER, 1936)),
            "Live odds INT -1200, draw +650, COR +9000 | O/U 3.5");
  // Pre-game soccer keeps its line, no live one
  const GameSnapshot pre = board("event_epl_pre.json", Sport::SOCCER, 359);
  LCHECK(pre.soc.live_team[0] == 0 && pre.soc.live_total[0] == 0);
  LCHECK(!pre.soc.team_line.empty());
}

void test_order() {
  GameSnapshot g = board("event_nba_live.json", Sport::BASKETBALL, 16);
  g.game_name = "Cup Final";
  g.venue = "Target Center";
  g.tv = "ESPN";
  g.last_play = "Edwards makes layup";
  g.nba.series = "MIN leads series 1-0";
  TickerOptions o = opts();
  o.others = "KC 14 LV 10";
  LCHECK_EQ(status_text(g, o, ""),
            "Edwards makes layup | BALL 14 PTS, 7 AST | EDWARDS 19 PTS | NESMITH 19 PTS | MIN 56% to win | "
            "Scores: KC 14 LV 10 | Cup Final | MIN leads series 1-0 | Target Center | ESPN");
  // Each switch drops its part alone
  TickerOptions off = o;
  off.leaders = false;
  LCHECK_EQ(status_text(g, off, ""),
            "Edwards makes layup | MIN 56% to win | Scores: KC 14 LV 10 | Cup Final | MIN leads series 1-0 | "
            "Target Center | ESPN");
  off = o;
  off.live_odds = false;
  LCHECK(status_text(g, off, "").find("to win") == std::string::npos);
  LCHECK(status_text(g, off, "").find("NESMITH 19 PTS | Scores: KC 14 LV 10") != std::string::npos);
  off = o;
  off.others.clear();
  LCHECK(status_text(g, off, "").find("to win | Cup Final") != std::string::npos);
  // A favorite who leads keeps the leader's place
  FavPlayer list[kPlayerSlots]{};
  list[0].athlete = 4594268;
  list[0].league = (uint8_t) League::NBA;
  snprintf(list[0].name, sizeof list[0].name, "EDWARDS");
  PlayerWatch pw;
  pw.ids[pw.n++] = 4594268;
  GameSnapshot fg;
  LCHECK(parse_event_str(slurp("event_nba_live.json"), Sport::BASKETBALL, 16, fg, "", &pw, true));
  const std::vector<std::string> fav = player_lines(fg, (uint8_t) League::NBA, list);
  LCHECK(fav.size() == 1 && fav[0] == "EDWARDS 19 PTS");
  const std::string with = status_text(fg, o, "");
  LCHECK(with.find("BALL 14 PTS, 7 AST | EDWARDS 19 PTS | NESMITH") != std::string::npos);
  LCHECK(top_shown(with, fg, 4594268));
  LCHECK(player_lines(fg, (uint8_t) League::NBA, list, &with).empty());
  // Leaders off: the favorite gets their own line
  off = o;
  off.leaders = false;
  const std::string without = status_text(fg, off, "");
  LCHECK(!top_shown(without, fg, 4594268));
  LCHECK(player_lines(fg, (uint8_t) League::NBA, list, &without).size() == 1);
  LCHECK(!top_shown(with, fg, 0));
  // Hockey has no favorite lines: the leader stays
  FavPlayer rust[kPlayerSlots]{};
  rust[0].athlete = 2591155;
  rust[0].league = (uint8_t) League::NHL;
  snprintf(rust[0].name, sizeof rust[0].name, "RUST");
  GameSnapshot hk = board("event_nhl_end.json", Sport::HOCKEY, 23);
  hk.short_detail = "10:00 - 2nd";
  hk.display_clock = "10:00";
  const std::string hl = status_text(hk, opts(), "");
  LCHECK(hl.find("RUST 1 G") != std::string::npos);
  LCHECK(player_lines(hk, (uint8_t) League::NHL, rust, &hl).empty());
  // Football: down, last play, leaders, chance, extras
  GameSnapshot f = board("event_nfl_live.json", Sport::FOOTBALL, 2);
  f.venue = "Stadium";
  f.tv = "CBS";
  const std::string fl = status_text(f, opts(), "");
  const size_t a = fl.find("ALLEN"), w = fl.find("BUF 69% to win"), v = fl.find("Stadium | CBS");
  LCHECK(a != std::string::npos && w != std::string::npos && v != std::string::npos && a < w && w < v);
  // Baseball and hockey call the same seam
  GameSnapshot b = board("event_mlb_top.json", Sport::BASEBALL, 15);
  LCHECK(status_text(b, opts(), "").find("MAHLE 6.1 IP") != std::string::npos);
  off = opts();
  off.leaders = false;
  LCHECK(status_text(b, off, "").find("MAHLE") == std::string::npos);
  GameSnapshot h = board("event_nhl_end.json", Sport::HOCKEY, 23);
  h.short_detail = "10:00 - 2nd";
  h.display_clock = "10:00";
  LCHECK(status_text(h, opts(), "").find("WILSON 1 PT") != std::string::npos);
  // Soccer's line with the rest
  const GameSnapshot s = board("event_soccer_first_half.json", Sport::SOCCER, 2022);
  LCHECK(status_text(s, opts(), "").find("Live odds CRU +100") != std::string::npos);
  off = opts();
  off.live_odds = false;
  LCHECK(status_text(s, off, "").find("Live odds") == std::string::npos);
  // Not at halftime or between periods
  GameSnapshot half = board("event_wnba_half.json", Sport::BASKETBALL, 9);
  LCHECK(status_text(half, opts(), "").find("to win") == std::string::npos);
}

void test_narrow_and_steady() {
  // A narrow area still swaps the down
  GameSnapshot f = board("event_ncaa_live.json", Sport::FOOTBALL, 2229);
  TickerOptions o = opts();
  o.wide = true;
  o.others = "KC 14 LV 10";
  o.team_standing = "Seed 4";
  const std::string wide = status_text(f, o, "");
  LCHECK(wide.rfind("Ball on FIU 31", 0) == 0);
  const std::string narrow = narrow_ticker(wide + " | Bet", f, o);
  LCHECK(narrow.rfind("3rd & 4 at FIU 31 | ", 0) == 0);
  LCHECK(narrow.find("KOHL 21/34, 241 YDS, 2 TD") != std::string::npos);
  LCHECK(narrow.size() > 6 && narrow.compare(narrow.size() - 6, 6, " | Bet") == 0);
  // Only the clock differs: the same words
  GameSnapshot later = f;
  later.display_clock = "0:21";
  later.short_detail = "0:21 - 4th";
  LCHECK_EQ(status_text(later, o, ""), wide);
}

// ESPN's document with n made-up leader categories added
std::string many_leaders(int n) {
  JsonDocument doc;
  LCHECK(!deserializeJson(doc, slurp("event_nfl_live.json"), DeserializationOption::NestingLimit(40)));
  JsonArray cats = doc["competitions"][0]["leaders"].as<JsonArray>();
  for (int i = 0; i < n; i++) {
    JsonObject c = cats.add<JsonObject>();
    c["name"] = "extra" + std::to_string(i);
    JsonObject l = c["leaders"].to<JsonArray>().add<JsonObject>();
    l["displayValue"] = "1234567890, 1234567890, 1234567890";
    l["athlete"]["id"] = std::to_string(9000 + i);
    l["athlete"]["shortName"] = "A. Abcdefghijklmnopqrstuvw" + std::to_string(i);
  }
  std::string out;
  serializeJson(doc, out);
  return out;
}

void test_bounded() {
  // Leaders stop at four, each name and stat cut
  GameSnapshot big;
  LCHECK(parse_event_str(many_leaders(8), Sport::FOOTBALL, 2, big, "", nullptr, true));
  LCHECK(big.tops.size() == kTopMax);
  for (const TopLine &t : big.tops)
    LCHECK(strlen(t.name) <= 18 && strlen(t.stat) <= 28);
  // The live parts stay within kLiveMax: scores go first
  TickerOptions o = opts();
  o.others = "KC 14 LV 10 | BUF 7 MIA 3 | GB 0 CHI 7 | NO 0 TB 0";
  const std::string line = status_text(big, o, "");
  const std::string tops = tops_text(big), odds = live_odds_text(big);
  LCHECK(tops.size() + odds.size() > kLiveMax);
  LCHECK(line.find("Scores:") == std::string::npos);
  LCHECK(line.find(tops_text(big, 3)) != std::string::npos);
  LCHECK(line.find(big.tops[3].name) == std::string::npos);
  // Then down to two leaders, never fewer
  GameSnapshot longer = big;
  for (TopLine &t : longer.tops)
    snprintf(t.stat, sizeof t.stat, "%s", "1234567890123456789012345678");
  const std::string two = status_text(longer, o, "");
  LCHECK(two.find(tops_text(longer, 2)) != std::string::npos);
  LCHECK(two.find(tops_text(longer, 3)) == std::string::npos);
  // Room left: some scores stay, whole games only
  GameSnapshot buf = board("event_nfl_live.json", Sport::FOOTBALL, 2);
  o.others = "KC 14 LV 10 | BUF 7 MIA 3 | GB 0 CHI 7 | NO 0 TB 0 | LAR 0 ARI 0 | SF 3 SEA 0";
  const std::string some = status_text(buf, o, "");
  LCHECK(some.find("Scores: KC 14 LV 10") != std::string::npos);
  LCHECK(some.find("SF 3 SEA 0") == std::string::npos);
  LCHECK(some.find(tops_text(buf)) != std::string::npos);
  // A leader without an id is kept once, by name
  JsonDocument doc;
  LCHECK(!deserializeJson(doc, slurp("event_nhl_end.json"), DeserializationOption::NestingLimit(40)));
  for (JsonObject c : doc["competitions"][0]["competitors"].as<JsonArray>())
    for (JsonObject cat : c["leaders"].as<JsonArray>())
      for (JsonObject l : cat["leaders"].as<JsonArray>())
        l["athlete"].remove("id");
  std::string noid;
  serializeJson(doc, noid);
  GameSnapshot h;
  LCHECK(parse_event_str(noid, Sport::HOCKEY, 23, h, "", nullptr, true));
  std::string names;
  for (const TopLine &t : h.tops)
    names += std::string(t.name) + ",";
  LCHECK(names.find("WILSON") == names.rfind("WILSON") && names.find("RUST") == names.rfind("RUST"));
  // Huge counts are left out
  LCHECK(!deserializeJson(doc, slurp("event_nhl_end.json"), DeserializationOption::NestingLimit(40)));
  for (JsonObject c : doc["competitions"][0]["competitors"].as<JsonArray>())
    for (JsonObject cat : c["leaders"].as<JsonArray>())
      for (JsonObject l : cat["leaders"].as<JsonArray>())
        l["displayValue"] = "2147483647";
  std::string huge;
  serializeJson(doc, huge);
  GameSnapshot hh;
  LCHECK(parse_event_str(huge, Sport::HOCKEY, 23, hh, "", nullptr, true));
  LCHECK(hh.tops.empty());
}

void test_hold() {
  TickerHold h;
  TickerPass p;
  p.pass_ms = 60000;
  p.early_ms = 4000;
  uint32_t wait = 1;
  std::string a = "Ball on BUF 31 | ALLEN 5/12 | BUF 69% to win";
  LCHECK(!h.take(true, "1", a, 1000, p, wait) && wait == 0 && h.text == a);
  // Near the start a change goes straight up
  std::string b = "Ball on BUF 31 | ALLEN 5/12 | BUF 70% to win";
  LCHECK(!h.take(true, "1", b, 3000, p, wait) && h.text == b && h.since == 3000);
  // Mid-pass a new chance, stat or score waits
  std::string c = "Ball on BUF 31 | ALLEN 6/13 | BUF 71% to win";
  LCHECK(h.take(true, "1", c, 23000, p, wait) && c == b && wait == 40000);
  std::string c2 = "Ball on BUF 40 | ALLEN 6/13 | BUF 72% to win";
  LCHECK(h.take(true, "1", c2, 33000, p, wait) && c2 == b && wait == 30000);
  // The same line never restarts it
  std::string same = b;
  LCHECK(!h.take(true, "1", same, 40000, p, wait) && h.since == 3000);
  // At the pass's end the newest goes up
  std::string d = "Ball on BUF 45 | ALLEN 7/14 | BUF 73% to win";
  LCHECK(!h.take(true, "1", d, 63000, p, wait) && h.text == d && h.since == 63000);
  // A splash, a break, another game: at once
  std::string e = "Halftime | 7-3, 5-5";
  LCHECK(!h.take(false, "1", e, 70000, p, wait) && h.text == e);
  std::string f = "Ball on KC 20";
  LCHECK(!h.take(true, "1", f, 80000, p, wait) && h.text == f);
  std::string g = "Ball on LV 20";
  LCHECK(!h.take(true, "2", g, 90000, p, wait) && h.text == g);
  // A line that fits never waits
  TickerPass fits;
  std::string i = "Ball on LV 30";
  LCHECK(!h.take(true, "2", i, 95000, fits, wait) && h.text == i);
  // millis() wrapping keeps the hold
  TickerHold w;
  std::string x = "x", y = "y";
  w.take(true, "1", x, 0xFFFFF000u, p, wait);
  LCHECK(w.take(true, "1", y, 0x00001000u, p, wait) && wait == 60000 - 0x2000);
}

WatchGame live_game(uint8_t league, const char *id, const char *away, int as, const char *home, int hs,
                    uint32_t cycle) {
  WatchGame g;
  g.league = league;
  snprintf(g.event_id, sizeof g.event_id, "%s", id);
  snprintf(g.away_abbr, sizeof g.away_abbr, "%s", away);
  snprintf(g.home_abbr, sizeof g.home_abbr, "%s", home);
  g.team_score = (int16_t) as;
  g.opp_score = (int16_t) hs;
  g.state = GameState::IN;
  g.read_cycle = cycle;
  return g;
}

void test_other_scores() {
  const uint8_t nfl = (uint8_t) League::NFL, nba = (uint8_t) League::NBA;
  std::vector<WatchGame> games = {
      live_game(nfl, "1", "KC", 14, "LV", 10, 9),  live_game(nfl, "2", "BUF", 7, "MIA", 3, 10),
      live_game(nba, "3", "BOS", 50, "NY", 48, 10), live_game(nfl, "4", "DAL", 0, "PHI", 0, 10),
      live_game(nfl, "5", "SF", 3, "SEA", 0, 6),   live_game(nfl, "6", "GB", 0, "CHI", 7, 10),
      live_game(nfl, "7", "NO", 0, "TB", 0, 10),   live_game(nfl, "8", "LAR", 0, "ARI", 0, 10),
  };
  games[3].state = GameState::POST;
  // Live league games; board's and stale ones out
  LCHECK_EQ(other_scores(games, nfl, "2", 10), "KC 14 LV 10 | GB 0 CHI 7 | NO 0 TB 0 | LAR 0 ARI 0");
  LCHECK_EQ(other_scores(games, nfl, "2", 10, "", 2), "KC 14 LV 10 | GB 0 CHI 7");
  // The second area's game is left out too
  LCHECK_EQ(other_scores(games, nfl, "2", 10, "6"), "KC 14 LV 10 | NO 0 TB 0 | LAR 0 ARI 0");
  LCHECK_EQ(other_scores(games, nba, "", 10), "BOS 50 NY 48");
  LCHECK_EQ(other_scores(games, nba, "3", 10), "");
  LCHECK_EQ(other_scores({}, nfl, "2", 10), "");
  // The rotation's words unchanged
  LCHECK_EQ(rot_ticker(games, nfl, "1", nfl, "2"), "BOS 50 NY 48 | SF 3 SEA 0 | GB 0 CHI 7 | NO 0 TB 0 | LAR 0 ARI 0");
  LCHECK_EQ(rot_score(games[0]), "KC 14 LV 10");
}

}  // namespace

int run_live_part_tests(int &total) {
  test_names();
  test_tops_parse();
  test_live_odds();
  test_order();
  test_narrow_and_steady();
  test_bounded();
  test_hold();
  test_other_scores();
  printf("live parts: %d checks, %d failures\n", checks, failures);
  total += checks;
  return failures;
}
