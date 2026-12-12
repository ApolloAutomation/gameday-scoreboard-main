// The board's fields, apart from the component
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "esphome/components/image/image.h"

#include "apps.h"
#include "field.h"
#include "panel_text.h"

namespace esphome {
namespace gameday {

// Exactly the fields the Home Assistant blueprint used to push to the page.
struct UpdateFields {
  std::string game_state;
  std::string team_abbr;
  int team_score{0};
  std::string opponent_abbr;
  int opponent_score{0};
  std::string status_text;
  std::vector<TickerSpan> ticker_spans;  // bets and props, in color
  std::string team_logo;
  std::string opponent_logo;
  int possession{0};
  int team_timeouts{0};
  int opponent_timeouts{0};
  std::string team_record;  // or seed or place, per the Standing setting
  std::string opponent_record;
  // College rank, 0 when unranked.
  uint8_t team_rank{0};
  uint8_t opponent_rank{0};
  std::string splash_text;
  uint32_t splash_color{0};
  // Logo side: -1 none, 0 team, 1 opponent, 2 both.
  int8_t splash_side{-1};
  uint8_t splash_lead{0};
  std::string splash_points;
  // The play animation before it (scene.h); seq: the splash's millis()
  uint8_t splash_anim{0};
  int16_t splash_anim_dist{0};
  uint8_t splash_anim_flags{0};
  uint32_t splash_seq{0};
  std::string splash_say, splash_score;  // its caption, Splash's anim_say and anim_score
  std::string last_play;
  std::string clock_text;  // "5:36 - 3rd" while the game is live, else empty
  std::string down_distance;  // "3rd & 10" while live, else empty
  bool is_red_zone{false};
  uint32_t team_color{0xFFFFFF};
  uint32_t opponent_color{0xFFFFFF};
  // A side with no logo shows its abbreviation badge in the logo slot (badge.h):
  // the fill is its color above, the ring this second color. Only the demo
  // build's made-up teams set these; release firmware leaves them false.
  bool team_badge{false};
  bool opponent_badge{false};
  uint32_t team_ring{0};
  uint32_t opponent_ring{0};
  std::string kickoff;  // "Sun 3:25 PM" style label while PRE, else empty
  // Other sports (football leaves these at their defaults).
  uint8_t sport{0};        // ::espn::Sport
  std::string situation;   // baseball: the count "2-1" while a half inning is on
                           // basketball: the playoff series "NY lead 2-1"
  int outs{-1};            // baseball: outs in the half inning, -1 when none
  uint8_t bases{0};        // baseball: 1 first, 2 second, 4 third
  bool highlight{false};   // the situation row stands out (bases loaded)
  int team_marks{0};       // soccer: red cards, drawn under each side's logo
  int opp_marks{0};
  std::string message;  // the no-game screen's text; empty leaves the page's default
  // For Home Assistant's Game Status and Last Play. They follow one game and
  // leave out the ticker's per-play parts (espn::ha_status_text), so the
  // recorder isn't writing a row every poll or every playlist card.
  std::string ha_status_text;
  std::string ha_last_play;
  bool quiet{false};  // a timed redraw: nothing to publish
  // The off-season clock (offseason.h) on the no-game screen, in team_color.
  // next_line is the next game for a wide board, its kickoff on a second
  // line; empty when none is known, and the page shows the date instead.
  bool clock{false};
  std::string next_line;
  // A leaderboard sport (golf, sport 5; racing, 6): the board cut to its columns
  // (espn::board_lines), which gd_board (pages/gameday-live.yaml) draws when
  // board is set. board_card: no leaderboard to show (before the event,
  // canceled, the tour's name while it loads): the no-game message carries
  // next_line (the event name, a line break, the dates). Neither is set under
  // the off-season clock. board_value_narrow: one panel shows the value
  // column (golf's score); false gives its room to the names.
  bool board{false};
  bool board_card{false};
  // Post-join address line leads the status text.
  bool join_line{false};
  // Team logo screen; next_line: opponent, when, short when
  bool logo_screen{false};
  std::string board_title, board_status;
  uint32_t board_status_color{0xFFFFFF};
  bool board_value_narrow{true};
  std::vector<std::string> board_pos, board_name, board_value, board_detail;
  std::vector<int> board_value_color, board_name_color;
  // Another display's cell colors and columns (espn::BoardLines)
  std::vector<int> board_pos_color, board_detail_color;
  std::vector<int16_t> board_cols;
  // Another display's polyline over the board: x, y pairs.
  std::vector<int16_t> line;
  uint32_t line_color{0xFFFFFF};
  // Another display's own labels over the board.
  std::vector<::espn::AppText> texts;
  // Another display's filled box, under the rows.
  ::espn::AppFill bar;
  // Another display's loaded logos, with x, y pairs.
  image::Image *icon_img[::espn::kAppIcons]{};
  int16_t icon_xy[2 * ::espn::kAppIcons]{};
  uint8_t icon_n{0};
  std::vector<::espn::AppArt> art;  // and its picture
  image::Image *photo_img{nullptr};  // or its loaded photo
  int16_t photo_xy[2]{};
  // Football's field under the labels (field.h)
  bool field{false};
  ::espn::FieldPic field_pic;
};

}  // namespace gameday
}  // namespace esphome
