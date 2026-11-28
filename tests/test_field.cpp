// Field view: the model from real documents, picture and frames
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "ArduinoJson.h"
#include "espn_parse.h"
#include "espn_parse_impl.h"
#include "field.h"
#include "field_render.h"
#include "idle.h"
#include "set_request.h"

using namespace espn;
using esphome::gameday::BoardFont;
using esphome::gameday::font_desc_bottom;
using esphome::gameday::font_ink_top;
using esphome::gameday::font_px;
using esphome::gameday::font_rows;
using esphome::gameday::kBoardRows;

namespace {

int checks = 0;
int failures = 0;

#define FCHECK(cond)                                         \
  do {                                                       \
    checks++;                                                \
    if (!(cond)) {                                           \
      failures++;                                            \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    }                                                        \
  } while (0)

std::string slurp(const std::string &path) {
  std::ifstream f(path, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

GameSnapshot event(const char *file, uint32_t team) {
  GameSnapshot g;
  FCHECK(parse_event_str(slurp(std::string("fixtures/") + file), Sport::FOOTBALL, team, g, "", nullptr, true));
  return g;
}

std::string day_event(int i) {
  JsonDocument doc;
  deserializeJson(doc, slurp("fixtures/scoreboard_ncaa_live.json"), DeserializationOption::NestingLimit(40));
  std::string out;
  serializeJson(doc["events"][i], out);
  return out;
}

GameSnapshot day(int i, uint32_t team) {
  GameSnapshot g;
  FCHECK(parse_event_str(day_event(i), Sport::FOOTBALL, team, g, "", nullptr, true));
  return g;
}

void test_parse() {
  // BUF, away, at its own 6 (ESPN's 94)
  const GameSnapshot buf = event("event_nfl_live.json", 2);
  const Football &f = buf.fb;
  FCHECK(f.yard_line == 94 && f.down == 2 && f.distance == 5);
  FCHECK(f.play_start == 99 && f.play_end == 94 && f.drive_start == 99);
  FCHECK(f.drive_side == 1 && !f.drive_over);
  FCHECK(f.drive_plays == 1 && f.drive_yards == 5 && f.drive_secs == 0);
  FCHECK(buf.home_win == 31);
  FCHECK(f.periods == 2 && f.line[0][0] == 3 && f.line[0][1] == 0 && f.line[1][0] == 0);
  FCHECK(tops_text(buf).find("ALLEN 5/12, 43 YDS, 1 INT | COOK III 13 CAR, 23 YDS") == 0);
  // The other side reads the same document
  const GameSnapshot min = event("event_nfl_live.json", 16);
  FCHECK(min.fb.drive_side == 2 && min.fb.line[1][0] == 3);
  // A drive's words
  Football d;
  espn::detail::drive_numbers("7 plays, 38 yards, 1:36", d);
  FCHECK(d.drive_plays == 7 && d.drive_yards == 38 && d.drive_secs == 96);
  d = Football();
  espn::detail::drive_numbers("1 play, -1 yard, 0:14", d);
  FCHECK(d.drive_plays == 1 && d.drive_yards == -1 && d.drive_secs == 14);
  d = Football();
  espn::detail::drive_numbers("", d);
  FCHECK(d.drive_plays == 0 && d.drive_secs == -1);
  d = Football();
  espn::detail::drive_numbers("no numbers here", d);
  FCHECK(d.drive_plays == 0);
  // A day's scoreboard read carries no field
  GameSnapshot sb;
  std::string day_json = slurp("fixtures/scoreboard_ncaa_live.json");
  FCHECK(parse_scoreboard(day_json, std::string("401858433"), 68, sb));
  FCHECK(sb.fb.yard_line < 0 && !field_ready(sb));
  // Nor does the big-play watcher's event read
  GameSnapshot watched;
  const std::string nfl = slurp("fixtures/event_nfl_live.json");
  FCHECK(parse_event(nfl, Sport::FOOTBALL, 2, watched, "", nullptr, false));
  FCHECK(watched.valid && watched.fb.yard_line < 0 && watched.tops.empty() && !field_ready(watched));
  // Other sports never read it
  GameSnapshot nba;
  FCHECK(parse_event_str(slurp("fixtures/event_nba_live.json"), Sport::BASKETBALL, 0, nba) || true);
  FCHECK(nba.fb.yard_line < 0);
}

void test_model() {
  // BUF on the left, attacking right from its own 6
  FieldModel m = field_model(event("event_nfl_live.json", 2));
  FCHECK(m.on && m.spot && !m.brk && m.side == 0 && m.ball == 6 && m.gain == 11 && !m.goal && !m.red);
  FCHECK(m.drive == 1 && m.play0 == 1 && m.play1 == 6 && m.win == 69);
  FCHECK(std::string(m.abbr[0]) == "BUF" && m.score[0] == 3 && m.score[1] == 0);
  // MIN's board: BUF on the right, attacking left
  m = field_model(event("event_nfl_live.json", 16));
  FCHECK(m.spot && m.side == 1 && m.ball == 94 && m.gain == 89 && m.drive == 99 && m.win == 31);
  // FIU away at its own 31, 3rd and 4
  m = field_model(event("event_ncaa_live.json", 2229));
  FCHECK(m.spot && m.side == 0 && m.ball == 31 && m.gain == 35 && m.drive == 25 && m.win == 4);
  FCHECK(m.play0 == 25 && m.play1 == 31);
  // DUKE home, 3rd and goal at TULN 10: red zone
  m = field_model(day(6, 150));
  FCHECK(m.spot && m.side == 0 && m.ball == 90 && m.goal && m.gain == -1 && m.red && m.drive == 52);
  // TULN's board: the same play, mirrored
  m = field_model(day(6, 2655));
  FCHECK(m.spot && m.side == 1 && m.ball == 10 && m.goal && m.red && m.drive == 48);
  // A red zone's edge: the 20 counts, the 21 doesn't
  GameSnapshot g = event("event_ncaa_live.json", 2229);
  g.fb.yard_line = 20;
  FCHECK(field_model(g).red && field_model(g).ball == 80);
  g.fb.yard_line = 21;
  FCHECK(!field_model(g).red);
  // A gain past the goal line is goal to go
  g.fb.yard_line = 8;
  g.fb.distance = 10;
  FCHECK(field_model(g).goal && field_model(g).gain == -1);
  // A touchdown: no down, no spot
  m = field_model(day(11, 2026));
  FCHECK(m.on && !m.spot && m.gain == -1);
  // Halftime: the line score
  m = field_model(day(7, 2429));
  FCHECK(m.on && m.brk && !m.spot && m.periods == 2 && m.line[0][0] == 7 && m.line[0][1] == 7 && m.line[1][1] == 0);
  // A drive ESPN starts at 0 has no start
  m = field_model(day(2, 276));
  FCHECK(m.spot && m.side == 0 && m.ball == 3 && m.drive == -1 && m.play0 == 1 && m.play1 == 3);
  // An interception: new side has it, old drive over
  m = field_model(day(5, 2132));
  FCHECK(m.spot && m.side == 0 && m.ball == 62 && m.drive == -1);
  // The other side's play: no arrow, no drive
  g = event("event_nfl_live.json", 2);
  g.fb.drive_side = 2;
  m = field_model(g);
  FCHECK(m.spot && m.drive == -1 && m.play0 == -1);
  // Possession changes sides with the ball
  g = event("event_nfl_live.json", 2);
  g.possession = 2;
  m = field_model(g);
  FCHECK(m.spot && m.side == 1 && m.gain == 1 && m.red && m.drive == -1);
  // Missing data hides the spot, or the field
  g = event("event_nfl_live.json", 2);
  g.possession = 0;
  g.play_side = 0;
  FCHECK(field_model(g).on && !field_model(g).spot);
  // After a kickoff return ESPN leaves out possession
  g = event("event_nfl_kickoff_return.json", 17);
  FCHECK(g.possession == 0 && g.play_side == 1);
  m = field_model(g);
  FCHECK(m.spot && m.side == 0 && m.ball == 30 && m.gain == 40 && m.down == 1 && m.dist == 10);
  FCHECK(field_down(m, false) == "1st & 10" && field_spot(g, false) == "NE 30");
  m = field_model(event("event_nfl_kickoff_return.json", 8));
  FCHECK(m.spot && m.side == 1 && m.ball == 70 && m.gain == 60);
  g = event("event_nfl_live.json", 2);
  g.fb.down = 0;
  FCHECK(!field_model(g).spot);
  g.fb.yard_line = -1;
  FCHECK(!field_ready(g) && !field_model(g).on);
  g = event("event_nfl_live.json", 2);
  g.state = GameState::POST;
  FCHECK(!field_model(g).on);
  g = event("event_nfl_pre.json", 1);
  FCHECK(!field_ready(g));
  // Overtime: the fifth period on, in the OT column
  g = event("event_ncaa_live.json", 2229);
  g.period = 5;
  g.fb.periods = 6;
  g.fb.line[0][4] = 14;
  m = field_model(g);
  FCHECK(m.spot && m.periods == 6 && m.line[0][4] == 14);
  FCHECK(field_down(m, false) == "3rd & 4");
}

void test_words() {
  const GameSnapshot buf = event("event_nfl_live.json", 2);
  FieldModel m = field_model(buf);
  FCHECK(field_down(m, false) == "2nd & 5" && field_down(m, true) == "2&5");
  FCHECK(field_spot(buf, false) == "BUF 6" && field_spot(buf, true) == "BUF6");
  FCHECK(field_drive(buf.fb, false) == "1 play, 5 yards, 0:00" && field_drive(buf.fb, true) == "1P 5Y 0:00");
  FCHECK(field_win(buf) == "BUF 69%");
  const GameSnapshot duke = day(6, 150);
  m = field_model(duke);
  FCHECK(field_down(m, false) == "3rd & Goal" && field_down(m, true) == "3&G");
  FCHECK(field_spot(duke, false) == "TULN 10" && field_win(duke) == "DUKE 84%");
  FCHECK(field_drive(duke.fb, false) == "7 plays, 38 yards, 1:36");
  GameSnapshot mid = buf;
  mid.fb.yard_line = 50;
  FCHECK(field_spot(mid, false) == "50");
  // The ticker: last play, leaders, the drive, the chance
  TickerOptions o;
  const std::string t = field_ticker(duke, o);
  FCHECK(t.find("W.Eget") != std::string::npos);
  FCHECK(t.find(" | Drive: 7 plays, 38 yards, 1:36 | DUKE 84% to win") != std::string::npos);
  FCHECK(!duke.tops.empty() && t.find(tops_text(duke)) != std::string::npos);
  // The Game leaders switch drops them here too
  o.leaders = false;
  FCHECK(!duke.tops.empty() && field_ticker(duke, o).find(duke.tops[0].stat) == std::string::npos);
  o.leaders = true;
  // And Live odds the chance to win
  o.live_odds = false;
  FCHECK(field_ticker(duke, o).find("to win") == std::string::npos);
  o.live_odds = true;
  o.last_play = false;
  FCHECK(field_ticker(duke, o).find("W.Eget pass") == std::string::npos);
  o.last_play = true;
  // No drive after a turnover, nor at a break
  FCHECK(field_ticker(day(5, 2132), o).find("Drive") == std::string::npos);
  FCHECK(field_ticker(day(7, 2429), o).find("Drive") == std::string::npos);
}

// Labels and picture stay on the board, above the ticker
void check_frame(const SportFrame &fr, int w, bool large, const char *what) {
  const int ty = kBoardRows - (large ? 12 : 8);
  bool ok = fr.pic.w == w && fr.pic.h == ty && fr.pic.x == 0 && fr.pic.y == 0;
  ok = ok && fr.pic.fx >= 0 && fr.pic.fx + fr.pic.fw <= w && fr.pic.fy >= 0 && fr.pic.fy + fr.pic.fh <= ty;
  ok = ok && fr.pic.fh >= 16;
  for (const AppText &t : fr.texts) {
    const bool in = t.x >= 0 && t.x + t.w <= w && t.y >= 0 && t.y + font_rows(t.font) <= ty;
    if (!in)
      printf("  %s %d: \"%s\" at %d,%d w %d\n", what, w, t.text.c_str(), t.x, t.y, t.w);
    ok = ok && in;
    // Big digits only where spleen_24 has them
    if (t.font == BoardFont::S24 || t.font == BoardFont::S32)
      for (char c : t.text)
        ok = ok && ((c >= '0' && c <= '9') || c == ' ' || c == ':');
  }
  FCHECK(ok);
}

void test_frames() {
  std::vector<GameSnapshot> games = {event("event_nfl_live.json", 2), event("event_nfl_live.json", 16),
                                     event("event_ncaa_live.json", 2229), day(6, 150), day(11, 2026),
                                     day(7, 2429), day(2, 276), field_sample("", 0, "", 0),
                                     event("event_nfl_kickoff_return.json", 17)};
  for (const GameSnapshot &g : games) {
    const std::string clock = board_clock_text(g, false, 0);
    for (int large = 0; large < 2; large++) {
      for (int w : {64, 128, 192, 256}) {
        SportFrame fr;
        sport_frame(g, clock, w, large, fr);
        check_frame(fr, w, large, "board");
        FCHECK(fr.texts.size() <= kAppTexts);
      }
      for (int w : {64, 128}) {
        SportFrame fr;
        detail_frame(g, clock, w, large, fr);
        check_frame(fr, w, large, "area");
        FCHECK(fr.pic.win_y < 0 || fr.pic.win_y + 2 <= fr.pic.h);
      }
    }
  }
  // The down row says it, red in the red zone
  SportFrame fr;
  const GameSnapshot duke = day(6, 150);
  sport_frame(duke, board_clock_text(duke, false, 0), 128, false, fr);
  bool red = false;
  for (const AppText &t : fr.texts)
    red = red || (t.text.find("3rd & Goal") == 0 && t.color == 0xFF3030);
  FCHECK(red);
  // Possession's gold bar under the side with the ball
  FCHECK(fr.pic.poss_y >= 0 && fr.pic.poss_x < 64);
  // After a kickoff return: down, spot and returner's bar
  const GameSnapshot ret = event("event_nfl_kickoff_return.json", 17);
  sport_frame(ret, board_clock_text(ret, false, 0), 128, false, fr);
  bool down = false, kick = false;
  for (const AppText &t : fr.texts) {
    down = down || t.text.find("1st & 10") == 0;
    kick = kick || t.text == "Kickoff";
  }
  FCHECK(down && !kick && fr.pic.poss_y >= 0 && fr.pic.poss_x < 64);
  // Halftime shows each period's points, no bar
  const GameSnapshot half = day(7, 2429);
  sport_frame(half, board_clock_text(half, false, 0), 256, false, fr);
  int periods = 0;
  for (const AppText &t : fr.texts)
    periods += t.text == "1" || t.text == "2" || t.text == "T";
  FCHECK(periods >= 3 && fr.pic.poss_y < 0);
  // Two same frames compare same; a moved ball doesn't
  SportFrame a, b;
  const GameSnapshot buf = event("event_nfl_live.json", 2);
  sport_frame(buf, "8:44 2nd", 128, false, a);
  sport_frame(buf, "8:44 2nd", 128, false, b);
  FCHECK(field_same(a.pic, b.pic));
  GameSnapshot moved = buf;
  moved.fb.yard_line = 80;
  sport_frame(moved, "8:44 2nd", 128, false, b);
  FCHECK(!field_same(a.pic, b.pic));
}

// A label's inked box, where LVGL puts it
struct Box {
  int x0, y0, x1, y1;
};

Box ink(const AppText &t) {
  const int tw = std::min<int>(t.w, (int) t.text.size() * font_px(t.font));
  const int x = t.align == AppAlign::LEFT    ? t.x
                : t.align == AppAlign::RIGHT ? t.x + t.w - tw
                                             : t.x + (t.w - tw) / 2;
  return {x, t.y + font_ink_top(t.font), x + tw, t.y + font_desc_bottom(t.font) + 1};
}

bool meet(const Box &a, const Box &b) { return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1; }

// Each label fits its width, clear of the rest
bool clear(const SportFrame &fr, const std::string &what) {
  const FieldPic &p = fr.pic;
  std::vector<Box> marks;
  if (p.m.on && !(p.m.brk && p.m.periods > 0))
    marks.push_back({p.fx, p.fy, p.fx + p.fw, p.fy + p.fh});
  if (p.poss_y >= 0)
    marks.push_back({p.poss_x, p.poss_y, p.poss_x + p.poss_w, p.poss_y + p.poss_h});
  if (p.win_y >= 0 && p.m.win >= 0)
    marks.push_back({p.fx, p.win_y, p.fx + p.fw, p.win_y + 2});
  if (p.pip_y >= 0 && p.to[0] >= 0)
    marks.push_back({p.pip_x[0], p.pip_y, p.pip_x[0] + 16, p.pip_y + 2});
  if (p.pip_y >= 0 && p.to[1] >= 0)
    marks.push_back({p.pip_x[1] - 15, p.pip_y, p.pip_x[1] + 1, p.pip_y + 2});
  bool ok = true;
  for (size_t i = 0; i < fr.texts.size(); i++) {
    const AppText &t = fr.texts[i];
    const Box b = ink(t);
    bool fine = (int) t.text.size() * font_px(t.font) <= t.w;
    for (size_t k = 0; k < i; k++)
      fine = fine && !meet(b, ink(fr.texts[k]));
    for (const Box &m : marks)
      fine = fine && !meet(b, m);
    if (!fine)
      printf("  %s: \"%s\" at %d,%d w %d\n", what.c_str(), t.text.c_str(), t.x, t.y, t.w);
    ok = ok && fine;
  }
  return ok;
}

// Long clocks, long names, two-digit scores, breaks
void test_fit() {
  const char *const clocks[] = {"12:36 4th", "End of 3rd", "Halftime", "10:00 OT", "15:00 2OT", "0:09 2nd",
                                "Delayed",   "End of 4th", "4th",      ""};
  const char *const teams[][2] = {{"DUKE", "TULN"}, {"BUF", "MIA"}, {"GB", "NO"}, {"UCLA", "GB"}};
  const int scores[][2] = {{21, 17}, {7, 0}, {3, 24}, {44, 45}};
  int bad = 0;
  for (const auto &tm : teams)
    for (const auto &sc : scores)
      for (int brk = 0; brk < 2; brk++)
        for (int side = 1; side <= 2; side++) {
          GameSnapshot g = field_sample(tm[0], 0x003087, tm[1], 0xC8102E);
          g.team_score = sc[0];
          g.opp_score = sc[1];
          g.possession = side;
          g.held = brk == 1;
          if (side == 2) {
            // A long drive's words; a sure thing
            g.fb.drive_side = 2;
            g.fb.drive_plays = 12;
            g.fb.drive_yards = -12;
            g.fb.drive_secs = 636;
            g.home_win = 100;
            g.fb.periods = 5;
          }
          for (const char *clock : clocks)
            for (int large = 0; large < 2; large++) {
              const std::string what = std::string(tm[0]) + " " + std::to_string(sc[0]) + " " + tm[1] + " " +
                                       std::to_string(sc[1]) + " '" + clock + "'" + (brk ? " break" : "") +
                                       (large ? " large" : "");
              for (int w : {64, 128, 192, 256}) {
                SportFrame fr;
                sport_frame(g, clock, w, large, fr);
                bad += !clear(fr, "board " + std::to_string(w) + " " + what);
              }
              for (int w : {64, 128}) {
                SportFrame fr;
                detail_frame(g, clock, w, large, fr);
                bad += !clear(fr, "area " + std::to_string(w) + " " + what);
              }
            }
        }
  FCHECK(bad == 0);
  // The clock keeps its period where it can
  GameSnapshot g = field_sample("DUKE", 0x003087, "TULN", 0x006747);
  g.team_score = 21;
  g.opp_score = 17;
  for (int w : {64, 128}) {
    SportFrame fr;
    sport_frame(g, "12:36 4th", w, false, fr);
    bool time = false, period = false;
    for (const AppText &t : fr.texts) {
      time = time || t.text == "12:36";
      period = period || t.text == "4th";
    }
    FCHECK(time && period);
    sport_frame(g, "End of 3rd", w, false, fr);
    bool end = false;
    for (const AppText &t : fr.texts)
      end = end || t.text == "End";
    FCHECK(end);
  }
}

uint32_t at(const std::vector<uint16_t> &buf, const FieldPic &p, int x, int y) {
  const uint16_t c = buf[(size_t) y * p.w + x];
  return ((uint32_t) (c >> 11) << 19) | ((uint32_t) ((c >> 5) & 63) << 10) | ((uint32_t) (c & 31) << 3);
}

std::vector<uint16_t> paint(const FieldPic &pic) {
  std::vector<uint16_t> buf((size_t) pic.w * pic.h, 0x1234);
  Px565 p;
  p.px = buf.data();
  p.w = p.stride = pic.w;
  p.h = pic.h;
  p.clip = PxBox{0, 0, pic.w, pic.h};
  field_paint(p, pic);
  return buf;
}

void test_picture() {
  const GameSnapshot fiu = event("event_ncaa_live.json", 2229);
  for (int w : {64, 128, 192, 256}) {
    SportFrame fr;
    sport_frame(fiu, "0:33 4th", w, false, fr);
    const FieldPic &p = fr.pic;
    const std::vector<uint16_t> buf = paint(p);
    // Every pixel painted; black outside the field
    bool all = true;
    for (uint16_t c : buf)
      all = all && c != 0x1234;
    FCHECK(all);
    const int top = p.fy + 1, mid = p.fy + p.fh / 2;
    // Scrimmage blue, the line to gain yellow, the ball brown
    FCHECK(at(buf, p, field_x(p, 31), top) == 0x3070F8);
    FCHECK(at(buf, p, field_x(p, 35), top) == 0xF8D000);
    FCHECK((at(buf, p, field_x(p, 31), mid - 1) >> 16) == 0xB0);
    // End zones in each side's color, field green between
    FCHECK(at(buf, p, p.fx + 1, mid) != at(buf, p, p.fx + p.fw - 2, mid));
    FCHECK(((at(buf, p, field_x(p, 60), mid + 1) >> 8) & 255) > (at(buf, p, field_x(p, 60), mid + 1) >> 16));
    // The yards map in order, inside the goal lines
    FCHECK(field_x(p, 0) > p.fx && field_x(p, 100) < p.fx + p.fw - 1 && field_x(p, 50) > field_x(p, 49));
  }
  // The red zone is tinted, the rest isn't
  const GameSnapshot duke = day(6, 150);
  SportFrame fr;
  sport_frame(duke, "", 128, false, fr);
  const std::vector<uint16_t> buf = paint(fr.pic);
  const int y = fr.pic.fy + fr.pic.fh / 2 + 3;
  const uint32_t in = at(buf, fr.pic, field_x(fr.pic, 85), y), out = at(buf, fr.pic, field_x(fr.pic, 45), y);
  FCHECK((in >> 16) > ((in >> 8) & 255) && ((out >> 8) & 255) > (out >> 16));
  // Same inputs, same bytes
  FCHECK(buf == paint(fr.pic));
  // No field: all black
  SportFrame none;
  GameSnapshot g = duke;
  g.state = GameState::POST;
  sport_frame(g, "", 128, false, none);
  bool black = true;
  for (uint16_t c : paint(none.pic))
    black = black && c == 0;
  FCHECK(black);
}

void test_sample() {
  const GameSnapshot g = field_sample("BUF", 0x00338D, "MIA", 0x008E97);
  const FieldModel m = field_model(g);
  FCHECK(field_ready(g) && m.spot && m.side == 0 && m.ball == 66 && m.gain == 73 && m.drive == 25 && m.win == 64);
  FCHECK(std::string(m.abbr[1]) == "MIA");
  // No teams on the board: made-up ones, never twins
  const GameSnapshot none = field_sample("", 0, "", 0);
  FCHECK(none.team_abbr == "HOME" && none.opp_abbr == "AWAY");
  FCHECK(field_sample("BUF", 0, "BUF", 0).opp_abbr == "AWAY");
}

// The panel's Try it pick; empty: the scoreboard
SportFrame try_frame(const GameSnapshot &board, int w, bool large, bool demo = false) {
  SportFrame fr;
  if (field_ready(board) && !demo)
    sport_frame(board, board_clock_text(board, false, 0), w, large, fr);
  else if (!field_try_live(board, demo))
    sport_frame(field_try_sample(), kFieldSampleClock, w, large, fr);
  return fr;
}

bool says(const SportFrame &fr, const std::string &want) {
  for (const AppText &t : fr.texts)
    if (t.text == want || t.text.find(want) != std::string::npos)
      return true;
  return false;
}

// Made-up teams, SAMPLE for the clock, nothing of the board's
void check_sample(const SportFrame &fr, int w, const GameSnapshot &board, const std::string &what) {
  bool home = false, away = false, word = false, board_abbr = false;
  for (const AppText &t : fr.texts) {
    home = home || t.text == "HOME";
    away = away || t.text == "AWAY";
    word = word || t.text == kFieldSampleClock;
    for (const std::string &a : {board.team_abbr, board.opp_abbr})
      board_abbr = board_abbr || (!a.empty() && t.text.find(a) != std::string::npos);
  }
  if (!(home && away && word && !board_abbr))
    printf("  sample %d %s: home %d away %d word %d board %d\n", w, what.c_str(), home, away, word, board_abbr);
  FCHECK(home && away && word && !board_abbr);
  FCHECK(fr.pic.m.color[0] == field_color(kFieldSampleHome) && fr.pic.m.color[1] == field_color(kFieldSampleAway));
}

void test_try() {
  // The sample: fixed made-up teams, colors far apart
  const GameSnapshot s = field_try_sample();
  FCHECK(s.team_abbr == "HOME" && s.opp_abbr == "AWAY" && field_ready(s));
  FCHECK(parse_color(s.team_color) == kFieldSampleHome && parse_color(s.opp_color) == kFieldSampleAway);
  const FieldModel sm = field_model(s);
  const int dr = (int) (sm.color[0] >> 16) - (int) (sm.color[1] >> 16);
  const int db = (int) (sm.color[0] & 0xFF) - (int) (sm.color[1] & 0xFF);
  FCHECK(dr * dr + db * db > 100 * 100);
  // A live NFL game: its own score, clock and down
  const GameSnapshot nfl = event("event_nfl_live.json", 2);
  FCHECK(field_try_live(nfl, false));
  const std::string clock = board_clock_text(nfl, false, 0);
  FCHECK(!clock.empty() && clock != kFieldSampleClock);
  for (int large = 0; large < 2; large++)
    for (int w : {64, 128, 192, 256}) {
      const SportFrame fr = try_frame(nfl, w, large);
      bool scores[2] = {false, false};
      for (const AppText &t : fr.texts) {
        scores[0] = scores[0] || t.text == std::to_string(nfl.team_score);
        scores[1] = scores[1] || t.text == std::to_string(nfl.opp_score);
      }
      FCHECK(says(fr, "BUF") && says(fr, "MIN") && scores[0] && scores[1]);
      FCHECK(!says(fr, "HOME") && !says(fr, "AWAY") && !says(fr, kFieldSampleClock));
      FCHECK(fr.pic.m.score[0] == nfl.team_score && fr.pic.m.score[1] == nfl.opp_score);
      FCHECK(fr.pic.m.down == nfl.fb.down && fr.pic.m.spot);
      bool time = false;
      for (const AppText &t : fr.texts)
        time = time || (!t.text.empty() && clock.find(t.text) != std::string::npos && t.text.find(':') != std::string::npos);
      FCHECK(time);
      FCHECK(says(fr, "2nd"));
    }
  // Halftime with a spot: the game's own field
  GameSnapshot ht = nfl;
  ht.status_name = "STATUS_HALFTIME";
  ht.period = 2;
  ht.display_clock = "0:00";
  ht.short_detail = "Halftime";
  FCHECK(field_try_live(ht, false) && field_ready(ht));
  for (int w : {64, 128, 192, 256}) {
    const SportFrame fr = try_frame(ht, w, false);
    FCHECK(says(fr, "BUF") && says(fr, "Half") && !says(fr, kFieldSampleClock) && fr.pic.m.brk);
    FCHECK(fr.pic.m.score[0] == nfl.team_score && fr.pic.m.score[1] == nfl.opp_score);
  }
  // Halftime, no spot yet: the board's own scoreboard
  JsonDocument doc;
  FCHECK(!deserializeJson(doc, slurp("fixtures/event_nfl_halftime.json"), DeserializationOption::NestingLimit(40)));
  std::string first;
  serializeJson(doc[0], first);
  GameSnapshot half;
  FCHECK(parse_event_str(first, Sport::FOOTBALL, 9, half, "401873060"));
  FCHECK(field_try_live(half, false) && !field_ready(half));
  FCHECK(try_frame(half, 128, false).texts.empty());
  // Final football, pregame, live basketball, nothing: the sample
  GameSnapshot fin;
  FCHECK(parse_event_str(slurp("fixtures/event_nfl_super_bowl.json"), Sport::FOOTBALL, 26, fin, "401772988"));
  FCHECK(fin.state == GameState::POST);
  GameSnapshot pre;
  FCHECK(parse_event_str(slurp("fixtures/event_nfl_pre.json"), Sport::FOOTBALL, 3, pre, "401872999"));
  FCHECK(pre.state == GameState::PRE);
  GameSnapshot nba;
  FCHECK(parse_event_str(slurp("fixtures/event_nba_live.json"), Sport::BASKETBALL, 11, nba));
  FCHECK(nba.state == GameState::IN && nba.team_abbr == "IND");
  const std::pair<const char *, GameSnapshot> others[] = {
      {"final", fin}, {"pre", pre}, {"nba", nba}, {"none", GameSnapshot()}};
  for (const auto &[what, board] : others) {
    FCHECK(!field_try_live(board, false));
    for (int large = 0; large < 2; large++)
      for (int w : {64, 128, 192, 256}) {
        const SportFrame fr = try_frame(board, w, large);
        check_sample(fr, w, board, what);
        // Not the old sample's real teams either
        check_sample(fr, w, nfl, what);
      }
  }
  // The demo's live football: the sample, not its game
  FCHECK(!field_try_live(nfl, true));
  for (int w : {64, 128, 192, 256})
    check_sample(try_frame(nfl, w, false, true), w, nfl, "demo");
}

// The review pictures read labels as UTF-8, like LVGL
void test_review_text() {
  const std::vector<int> deg = utf8_codes("31\xC2\xB0" "F");
  FCHECK(deg.size() == 4 && deg[0] == '3' && deg[2] == 0xB0 && deg[3] == 'F');
  const std::vector<int> e = utf8_codes("S\xC3\xA3o");
  FCHECK(e.size() == 3 && e[1] == 0xE3);
  BdfFont f;
  for (int c : {(int) '3', (int) '1', (int) 'F', 0xB0, 0xC2}) {
    BdfGlyph g;
    g.dw = 6;
    f.g[c] = g;
  }
  FCHECK(bdf_width(f, "31\xC2\xB0" "F") == 24);
  // The degree sign alone, no stray letter before it
  Canvas cv;
  cv.w = 40;
  cv.h = 8;
  cv.px.assign(320, 0);
  BdfGlyph a;
  a.dw = 6;
  a.w = 1;
  a.h = 1;
  a.yo = -1;
  a.rows = {0x80};
  f.g[0xC2] = a;
  ReviewFonts fonts;
  fonts.f[0] = f;
  AppText t;
  t.w = 40;
  t.text = "\xC2\xB0";
  review_text(cv, fonts, t);
  int lit = 0;
  for (uint16_t v : cv.px)
    lit += v != 0;
  FCHECK(lit == 0);
  // Its own code point, written as UTF-8, does light
  t.text = "\xC3\x82";
  review_text(cv, fonts, t);
  lit = 0;
  for (uint16_t v : cv.px)
    lit += v != 0;
  FCHECK(lit == 1);
}

}  // namespace

int run_field_tests(int &total_checks) {
  test_review_text();
  test_parse();
  test_model();
  test_words();
  test_frames();
  test_fit();
  test_picture();
  test_sample();
  test_try();
  total_checks += checks;
  return failures;
}
