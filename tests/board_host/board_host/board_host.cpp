#include "board_host.h"

#include <cstdlib>
#include <cstring>

#include "esphome/components/lvgl/lvgl_esphome.h"
#include "esphome/core/hal.h"

#include "board_view.h"
#include "gif_write.h"
#include "png_write.h"
#include "shots.h"

namespace esphome::board_host {

namespace {

constexpr int kScale = 4;
constexpr uint32_t kFrameMs = 50;

int env_int(const char *name, int fallback) {
  const char *v = getenv(name);
  return v != nullptr && *v != 0 ? atoi(v) : fallback;
}

std::string env_str(const char *name) {
  const char *v = getenv(name);
  return v != nullptr ? v : "";
}

bool wide_area(int w, int h) { return w >= 192 || (w == 128 && h == 128); }

// Every picture the harness knows, by name
bool make_shot(const std::string &name, int w, int h, Shot &s, int64_t &clock_at) {
  const int cols = w / 64, rows = h / 64;
  const int main_w = ::espn::split_area(cols, rows, 0).main_w;
  clock_at = kNow;
  auto live_area = [&](::espn::SplitShow show, ::espn::AreaView view) {
    if (!wide_area(w, h))
      return false;
    s.show = (uint8_t) show;
    s.view = view;
    GameSnapshot g = event("event_nfl_live.json", Sport::FOOTBALL, 2);
    game_fields(g, {}, s.main, 128);
    return true;
  };
  if (name == "football") {
    game_fields(event("event_nfl_live.json", Sport::FOOTBALL, 2), {}, s.main, main_w);
  } else if (name == "football_pre") {
    GameSnapshot g = event("event_nfl_pre.json", Sport::FOOTBALL, 3);
    clock_at = now_for(g);
    game_fields(g, {}, s.main, main_w);
  } else if (name == "baseball") {
    game_fields(event("event_mlb_top.json", Sport::BASEBALL, 15), {}, s.main, main_w);
  } else if (name == "baseball_final") {
    game_fields(event("event_mlb_final.json", Sport::BASEBALL, 4), {}, s.main, main_w);
  } else if (name == "basketball") {
    game_fields(event("event_nba_live.json", Sport::BASKETBALL, 11), {}, s.main, main_w);
  } else if (name == "basketball_final") {
    game_fields(event("event_nba_final.json", Sport::BASKETBALL, 11), {}, s.main, main_w);
  } else if (name == "hockey") {
    game_fields(event("event_nhl_live.json", Sport::HOCKEY, 28), {}, s.main, main_w);
  } else if (name == "soccer") {
    game_fields(event("event_soccer_second_half.json", Sport::SOCCER, 6079), {}, s.main, main_w);
  } else if (name == "touchdown" || name == "field_goal" || name == "touchdown_anim") {
    GameSnapshot g = event("event_nfl_live.json", Sport::FOOTBALL, 2);
    const ::espn::Splash sp = score(g, name == "field_goal" ? 3 : 6, main_w >= 128);
    game_fields(g, sp, s.main, main_w, name == "touchdown_anim");
    if (name == "touchdown_anim") {
      // Fixture's last play scored nothing: a 6 yard run
      const ::espn::AnimArgs a{::espn::AnimKind::TD_RUN, 6, 0};
      s.main.splash_anim = (uint8_t) a.kind;
      s.main.splash_anim_dist = a.dist;
      s.main.splash_say = ::espn::say_words(a, ::espn::Say::PLAIN, "J.Cook", 6);
      s.main.splash_score = ::espn::say_score(g.team_abbr, g.team_score, 6);
      s.main.splash_seq = 1;
      s.frames = 140;
    }
  } else if (name == "baseball_run") {
    GameSnapshot g = event("event_mlb_top.json", Sport::BASEBALL, 15);
    const ::espn::Splash sp = score(g, 1, main_w >= 128);
    game_fields(g, sp, s.main, main_w);
  } else if (name == "goal") {
    GameSnapshot g = event("event_nhl_live.json", Sport::HOCKEY, 28);
    const ::espn::Splash sp = score(g, 1, main_w >= 128);
    game_fields(g, sp, s.main, main_w);
  } else if (name == "clock") {
    GameSnapshot next = event("event_nfl_pre.json", Sport::FOOTBALL, 3);
    clock_at = next.kickoff_epoch - 2 * 86400 - 5 * 3600;
    clock_fields(next, clock_at, s.main);
  } else if (name == "golf") {
    game_fields(leaderboard("golf_header_lpga_live.json", false), {}, s.main, main_w);
  } else if (name == "racing") {
    game_fields(leaderboard("racing_header_f1_live.json", true), {}, s.main, main_w);
  } else if (name == "ticker") {
    game_fields(event("event_nfl_live.json", Sport::FOOTBALL, 2), {}, s.main, main_w);
    s.frames = 240;
  } else if (name == "area_clock") {
    if (!live_area(::espn::SplitShow::CLOCK, ::espn::AreaView::CLOCK))
      return false;
    GameSnapshot next = event("event_nfl_pre.json", Sport::FOOTBALL, 3);
    clock_at = next.kickoff_epoch - 2 * 86400 - 5 * 3600;
    s.area.status_text = ::espn::next_line(next.team_abbr, next.opp_abbr, next.team_home, local(next.kickoff_epoch),
                                           local(clock_at), " ");
  } else if (name == "area_scores") {
    if (!live_area(::espn::SplitShow::SCORES, ::espn::AreaView::SCORES))
      return false;
    const ::espn::SplitArea a = ::espn::split_area(cols, rows, s.show);
    game_fields(event("event_nba_final.json", Sport::BASKETBALL, 11), {}, s.area, a.w);
    s.area.status_text = "Today's NBA | Final";
  } else if (name == "area_team") {
    if (!live_area(::espn::SplitShow::TEAM, ::espn::AreaView::TEAM))
      return false;
    const ::espn::SplitArea a = ::espn::split_area(cols, rows, s.show);
    game_fields(event("event_nhl_live.json", Sport::HOCKEY, 28), {}, s.area, a.w);
  } else {
    return false;
  }
  return true;
}

}  // namespace

MemDisplay::MemDisplay() {
  this->w_ = env_int("BOARD_W", 128);
  this->h_ = env_int("BOARD_H", 64);
  this->px_.assign((size_t) this->w_ * this->h_, 0);
}

void MemDisplay::setup() {}

void MemDisplay::draw_absolute_pixel_internal(int x, int y, Color color) {
  if (x < 0 || y < 0 || x >= this->w_ || y >= this->h_)
    return;
  this->px_[(size_t) y * this->w_ + x] = display::ColorUtil::color_to_565(color, display::COLOR_ORDER_RGB);
}

void MemDisplay::draw_pixels_at(int x_start, int y_start, int w, int h, const uint8_t *ptr,
                                display::ColorOrder order, display::ColorBitness bitness, bool big_endian,
                                int x_offset, int y_offset, int x_pad) {
  const bool copyable = bitness == display::COLOR_BITNESS_565 && !big_endian && x_start >= 0 && y_start >= 0 &&
                        x_start + w <= this->w_ && y_start + h <= this->h_;
  if (!copyable) {
    Display::draw_pixels_at(x_start, y_start, w, h, ptr, order, bitness, big_endian, x_offset, y_offset, x_pad);
    return;
  }
  const size_t stride = (size_t) x_offset + w + x_pad;
  const uint8_t *src = ptr + (stride * y_offset + x_offset) * 2;
  for (int y = 0; y < h; y++)
    memcpy(&this->px_[(size_t) (y_start + y) * this->w_ + x_start], src + y * stride * 2, (size_t) w * 2);
}

void BoardHost::setup() {
  setenv("TZ", "CST6CDT,M3.2.0,M11.1.0", 1);
  tzset();
  this->name_ = env_str("BOARD_SHOT");
  this->out_ = env_str("BOARD_OUT");
}

void BoardHost::redraw_area() {
  gameday::AreaView *av = gameday::area_view();
  if (av == nullptr || this->shot_.view == ::espn::AreaView::NONE)
    return;
  const bool clock = this->shot_.view == ::espn::AreaView::CLOCK || this->shot_.view == ::espn::AreaView::DATE;
  gameday::area_ticker_tag(*av, this->shot_.view, (::espn::SplitShow) this->shot_.show);
  const gameday::UpdateFields &m = this->shot_.main;
  gameday::area_draw(*av, this->shot_.area, clock, m.clock,
                     gameday::clock_card_date(this->area_.main_w, !m.next_line.empty()));
  const bool badge[2] = {this->shot_.area.team_badge, this->shot_.area.opponent_badge};
  gameday::board_logos(av->game, nullptr, nullptr, badge);
}

void BoardHost::show_logos() {
  if (gameday::BoardView *v = gameday::board_view()) {
    const bool badge[2] = {this->shot_.main.team_badge, this->shot_.main.opponent_badge};
    gameday::board_logos(*v, nullptr, nullptr, badge);
  }
}

// The gameday component's on_update, as gameday-common.yaml runs it
void BoardHost::draw_() {
  gameday::BoardView *v = gameday::board_view();
  if (v == nullptr) {
    fprintf(stderr, "board_host: the page never bound its view\n");
    exit(2);
  }
  const gameday::DrawResult r = gameday::board_draw(*v, this->shot_.main);
  if (r.ticker_changed)
    this->run_("ticker_timing");
  if (r.clock_card)
    this->run_(r.clock_date ? "clock_date_on" : "clock_date_off");
  this->run_("board");
  this->show_logos();
}

bool BoardHost::save_(const std::string &path) {
  return png_save(path, this->display_->pixels(), this->display_->width(), this->display_->height(), kScale);
}

void BoardHost::loop() {
  // LVGL loads the page and binds the view first
  if (++this->loops_ < 5)
    return;
  static GifWriter gif;
  static uint32_t last_ms = 0;
  static int taken = 0;
  const int w = this->display_->width(), h = this->display_->height();
  const std::string base = this->out_ + "/" + this->name_ + "_" + std::to_string(w) + "x" + std::to_string(h);
  if (this->loops_ == 5) {
    int64_t clock_at = kNow;
    if (!make_shot(this->name_, w, h, this->shot_, clock_at)) {
      printf("board_host: no %s at %dx%d\n", this->name_.c_str(), w, h);
      exit(0);
    }
    this->area_ = ::espn::split_area(w / 64, h / 64, this->shot_.show);
    // A 2x2's bottom half defaults to the clock
    if (this->area_.on && this->shot_.view == ::espn::AreaView::NONE)
      this->shot_.view = ::espn::AreaView::CLOCK;
    this->run_("apply_layout");
    // The next poll's redraw reads positions LVGL has laid out
    this->draw_();
    lv_obj_update_layout(lv_screen_active());
    this->draw_();
    this->redraw_area();
    gameday::clock_tick(local(clock_at), gameday::clock_card_date(this->area_.main_w,
                                                                  !this->shot_.main.next_line.empty()));
    lv_refr_now(nullptr);
    if (this->shot_.frames <= 1) {
      const bool ok = this->save_(base + ".png");
      printf("%s%s\n", ok ? "" : "can't write ", (base + ".png").c_str());
      exit(ok ? 0 : 1);
    }
    gif.w = w;
    gif.h = h;
    gif.scale = kScale;
    last_ms = millis();
    gif.add(this->display_->pixels(), w, kFrameMs / 10);
    taken = 1;
    return;
  }
  // Real-time frames; LVGL's timers run between them
  if (millis() - last_ms < kFrameMs)
    return;
  last_ms = millis();
  lv_refr_now(nullptr);
  gif.add(this->display_->pixels(), w, kFrameMs / 10);
  if (++taken < this->shot_.frames)
    return;
  const bool ok = gif.save(base + ".gif");
  printf("%s%s\n", ok ? "" : "can't write ", (base + ".gif").c_str());
  exit(ok ? 0 : 1);
}

}  // namespace esphome::board_host
