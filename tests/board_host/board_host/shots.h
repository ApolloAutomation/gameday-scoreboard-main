// Fixtures to board fields, as GamedayComponent::game_fields_ fills them
#pragma once

#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string>

#include "board_host.h"
#include "espn_parse.h"
#include "espn_parse_impl.h"
#include "idle.h"
#include "offseason.h"
#include "play_anim.h"

namespace esphome::board_host {

using ::espn::GameSnapshot;
using ::espn::GameState;
using ::espn::Sport;
using gameday::UpdateFields;

// Every picture's "now": Sun Nov 8 2026, 7:45 PM
constexpr int64_t kNow = 1794188700;
// Before a game: three hours to go
inline int64_t now_for(const GameSnapshot &g) {
  return g.valid && g.state == GameState::PRE && g.kickoff_epoch > 0 ? g.kickoff_epoch - 3 * 3600 : kNow;
}

inline std::string fixture(const char *name) {
  std::ifstream in(std::string(BOARD_HOST_TESTS) + "/fixtures/" + name, std::ios::binary);
  std::stringstream ss;
  ss << in.rdbuf();
  if (ss.str().empty())
    fprintf(stderr, "board_host: no fixture %s\n", name);
  return ss.str();
}

inline struct tm local(int64_t epoch) {
  struct tm t {};
  const time_t at = (time_t) epoch;
  localtime_r(&at, &t);
  return t;
}

inline GameSnapshot event(const char *name, Sport sport, uint32_t team) {
  GameSnapshot g;
  if (!::espn::parse_event_str(fixture(name), sport, team, g))
    fprintf(stderr, "board_host: %s did not parse\n", name);
  return g;
}

inline GameSnapshot leaderboard(const char *name, bool racing) {
  GameSnapshot g;
  std::string doc = fixture(name);
  const int n = racing ? ::espn::parse_racing(doc, g) : ::espn::parse_golf(doc, g);
  if (n != 1)
    fprintf(stderr, "board_host: %s did not parse\n", name);
  return g;
}

// game_fields_ minus standing, players, bets, props, Field view
// scene: the play animation first, else straight to the word
inline void game_fields(const GameSnapshot &g, const ::espn::Splash &splash, UpdateFields &f, int view_w,
                        bool scene = false) {
  f.game_state = g.valid ? ::espn::state_name(g.state) : "NOT_FOUND";
  f.team_abbr = g.team_abbr;
  f.team_score = g.team_score;
  f.opponent_abbr = g.opp_abbr;
  f.opponent_score = g.opp_score;
  f.team_logo = g.team_logo;
  f.opponent_logo = g.opp_logo;
  const bool brk = ::espn::football_break(g);
  f.possession = brk ? 0 : g.possession;
  f.team_timeouts = g.team_timeouts;
  f.opponent_timeouts = g.opp_timeouts;
  f.team_record = g.team_record;
  f.opponent_record = g.opp_record;
  f.team_rank = g.team_rank;
  f.opponent_rank = g.opp_rank;
  f.last_play = g.last_play;
  f.clock_text = ::espn::board_clock_text(g, false, kNow);
  if (g.valid && g.state == GameState::IN && !brk) {
    f.down_distance = g.short_down_distance;
    f.is_red_zone = ::espn::in_red_zone(g);
  }
  f.sport = (uint8_t) g.sport;
  if (g.valid && g.state == GameState::IN && g.sport == Sport::BASEBALL) {
    f.situation = ::espn::baseball_count(g);
    f.outs = g.mlb.outs;
    f.bases = g.mlb.bases;
    f.highlight = g.mlb.bases == (::espn::Baseball::FIRST | ::espn::Baseball::SECOND | ::espn::Baseball::THIRD);
  }
  if (g.valid && g.sport == Sport::SOCCER) {
    if (g.state == GameState::IN)
      f.situation = ::espn::soccer_situation(g);
    if (g.state != GameState::PRE) {
      f.team_marks = g.soc.team_reds;
      f.opp_marks = g.soc.opp_reds;
    }
    f.team_record = ::espn::soccer_board_record(g.team_record);
    f.opponent_record = ::espn::soccer_board_record(g.opp_record);
  }
  if (g.valid && g.state == GameState::IN && g.sport == Sport::BASKETBALL)
    f.situation = ::espn::basketball_series(g);
  f.team_color = ::espn::parse_color(g.team_color);
  f.opponent_color = ::espn::parse_color(g.opp_color);
  if (g.valid && g.sport == Sport::HOCKEY) {
    f.team_badge = !g.team_abbr.empty() && g.team_logo.empty();
    f.opponent_badge = !g.opp_abbr.empty() && g.opp_logo.empty();
  }
  f.splash_text = splash.text;
  f.splash_color = splash.color;
  if (!splash.text.empty()) {
    if (splash.both)
      f.splash_side = 2;
    else if (!splash.abbr.empty() && splash.abbr == g.team_abbr)
      f.splash_side = 0;
    else if (!splash.abbr.empty() && splash.abbr == g.opp_abbr)
      f.splash_side = 1;
    f.splash_lead = splash.lead;
    f.splash_points = splash.points;
    if (scene && (f.splash_side == 0 || f.splash_side == 1)) {
      f.splash_anim = splash.anim;
      f.splash_anim_dist = splash.anim_dist;
      f.splash_anim_flags = (uint8_t) ((splash.anim_flags & ~::espn::kAnimMirror) |
                                       (f.splash_side == 1 ? ::espn::kAnimMirror : 0));
      f.splash_say = splash.anim_say;
      f.splash_score = splash.anim_score;
      f.splash_seq = 1;
    }
  }
  ::espn::TickerOptions opts;
  opts.clock = false;
  opts.wide = view_w >= 128;
  std::string kickoff;
  if (g.valid && g.state == GameState::PRE && g.kickoff_epoch > 0)
    kickoff = ::espn::kickoff_label(local(g.kickoff_epoch), local(now_for(g)), g.time_tbd);
  if (g.valid && ::espn::is_board_sport(g.sport)) {
    // No event dates: the panel's calendar read
    kickoff.clear();
    const bool wide = view_w >= 128;
    ::espn::BoardLines l = ::espn::board_lines(g, wide);
    f.board = true;
    f.board_title = std::move(l.title);
    f.board_status = std::move(l.status);
    f.board_status_color = l.status_color;
    f.board_value_narrow = l.value_narrow;
    f.board_pos = std::move(l.pos);
    f.board_name = std::move(l.name);
    f.board_value = std::move(l.value);
    f.board_detail = std::move(l.detail);
    f.board_value_color = std::move(l.value_color);
    f.board_name_color = std::move(l.name_color);
    f.board_card = f.board_name.empty();
    if (f.board_card)
      f.next_line = ::espn::board_card_text(g, wide, "");
  }
  f.kickoff = kickoff;
  f.status_text = ::espn::status_text(g, opts, kickoff);
}

// The off-season clock card, next game under it
inline void clock_fields(const GameSnapshot &next, int64_t now, UpdateFields &f) {
  f.game_state = "NOT_FOUND";
  const std::string ours = gameday::panel_text(next.team_abbr), opp = gameday::panel_text(next.opp_abbr);
  f.next_line = ::espn::next_line(ours, opp, next.team_home, local(next.kickoff_epoch), local(now), "\n");
  f.status_text = ::espn::next_line(ours, opp, next.team_home, local(next.kickoff_epoch), local(now), " ");
  f.clock = true;
  f.team_color = ::espn::clock_color(true, ::espn::parse_color(next.team_color));
}

// Our team scores pts; the splash for it
inline ::espn::Splash score(GameSnapshot &g, int pts, bool wide) {
  const GameSnapshot before = g;
  g.team_score += pts;
  return ::espn::decide_splash(before, g, true, false, UINT32_MAX, wide);
}

}  // namespace esphome::board_host
