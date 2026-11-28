// Baseball's ticker and clock row; no ESPHome includes.
#include "espn_parse.h"

namespace espn {

using detail::add_last_play;
using detail::add_odds;
using detail::add_part;
using detail::records_line;

static std::string hits_line(const GameSnapshot &s) {
  const Baseball &b = s.mlb;
  return s.team_abbr + " " + std::to_string(b.team_hits) + " H " + std::to_string(b.team_errors) + " E, " +
         s.opp_abbr + " " + std::to_string(b.opp_hits) + " H " + std::to_string(b.opp_errors) + " E";
}

std::string baseball_count(const GameSnapshot &s) {
  const Baseball &b = s.mlb;
  if (s.state != GameState::IN || b.balls < 0 || b.strikes < 0)
    return "";
  return std::to_string(b.balls) + "-" + std::to_string(b.strikes);
}

std::string baseball_status_text(const GameSnapshot &s, const TickerOptions &o, const std::string &kickoff_local) {
  const Baseball &b = s.mlb;
  std::string out;
  switch (s.state) {
    case GameState::NOT_FOUND:
      return "No upcoming game";
    case GameState::PRE:
      add_part(out, kickoff_local.empty() ? s.short_detail : kickoff_local);
      add_part(out, b.series);
      if (!b.team_probable.empty() && !b.opp_probable.empty())
        add_part(out, s.team_abbr + " " + b.team_probable + " vs " + s.opp_abbr + " " + b.opp_probable);
      add_odds(out, s, o);
      add_part(out, s.venue);
      return out;
    case GameState::POST:
      // Postponed, Canceled or Suspended: ESPN's post state without a result.
      if (!s.completed && !s.short_detail.empty())
        return s.short_detail;
      // "Final/10" after extra innings
      out = s.short_detail.rfind("Final", 0) == 0 ? s.short_detail : "Final";
      add_part(out, hits_line(s));
      add_part(out, b.series.empty() ? records_line(s, o.team_standing) : b.series);
      return out;
    case GameState::IN:
      break;
  }
  if (b.half != Half::TOP && b.half != Half::BOTTOM) {
    // Between half innings, or a delay: the clock row says which.
    out = hits_line(s);
    add_part(out, b.series);
    return out;
  }
  if (o.baseball_count) {
    // A wide board draws the count and outs
    std::string count = o.wide ? std::string() : baseball_count(s);
    if (b.outs >= 0 && !o.wide)
      count += (count.empty() ? "" : ", ") + std::to_string(b.outs) + (b.outs == 1 ? " out" : " outs");
    add_part(out, count);
    if (!b.pitcher.empty() && !b.batter.empty())
      add_part(out, "P " + b.pitcher + ", AB " + b.batter);
  }
  if (o.clock)
    add_part(out, s.short_detail);
  if (o.last_play)
    add_last_play(out, s.last_play);
  detail::add_live_extras(out, s, o, b.series);
  if (out.empty())
    out = s.short_detail.empty() ? "In Progress" : s.short_detail;
  return out;
}

// "Top 5th", "Mid 5th", "Rain Delay": ESPN's own words, there is no clock.
std::string baseball_clock_text(const GameSnapshot &s) { return s.short_detail; }

}  // namespace espn
