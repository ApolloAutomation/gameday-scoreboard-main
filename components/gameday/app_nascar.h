// The NASCAR display: the Cup Series' order, whole panel; pure.
#pragma once

#include "app_board.h"

namespace espn {

// The band's words: "Lap 143/400", "White flag", "Checkered".
std::string nascar_status_text(const GameSnapshot &s);
// "#24 Byron P12, led 40 laps, started 8th"
std::string nascar_follow_text(const RaceRow &r, const RaceRowExt &x);

class NascarApp final : public BoardApp {
 public:
  NascarApp();
  ~NascarApp() override;
  Display id() const override { return Display::NASCAR; }
  const char *const *set_keys() const override;
  // keys: nascarfollow, nascarunfollow, nascaranim
  AppSet set(const std::string &key, const std::string &value) override;
  // While a race runs, as a game on
  bool busy(int64_t now) const override;
  // Through a race's hours behind the night clock
  uint32_t night_poll_ms(int64_t now) const override;
  const RaceExt &ext() const { return this->ext_; }

 protected:
  League league_() const override { return League::NASCAR; }
  const char *name_() const override { return "NASCAR"; }
  void header_filter_(JsonDocument &f) const override;
  void calendar_filter_(JsonDocument &f) const override;
  int header_parse_(JsonObjectConst root) override;
  int calendar_parse_(JsonObjectConst root, int64_t now) override;
  void header_take_(int64_t now) override;
  bool read_older_() const override;
  uint32_t header_poll_ms_(int64_t now) const override;
  bool has_board_() const override;
  bool live_() const override;
  bool final_recent_(int64_t now) const override;
  bool needs_calendar_() const override;
  size_t following_() const override;
  const FieldName *field_(size_t &n) const override;
  void follow_state_(JsonObject o, size_t k) const override;
  void phase_state_(JsonObject out) const override;
  void lines_(size_t rows, bool wide, bool follow, BoardLines &l) const override;
  std::string strip_line_(size_t k, size_t chars) const override;
  void band_(LbCard c, int w, int h, AppFrame &out) const override;
  LbNext next_card_(int64_t now, int w) const override;
  const char *last_head_() const override { return "LAST RACE"; }
  bool checker_() const override { return true; }
  std::string ticker_(LbCard c, int64_t now) const override;
  CueView cue_view_() const override;
  AnimKind cue_of_(const CueView &prev, const CueView &cur, AppCue *out) const override;
  uint8_t scene_() const override;
  bool race_frame_(int w, int h, int64_t now, AppFrame &out) const override;
  void scene_fill_(LbCard c, AppSky &k) const override;
  // The track's cars: makers, followed bits; their count
  size_t track_cars_(uint32_t *colors, uint16_t &follow) const;

 private:
  bool race_window_(int64_t now) const;
  RaceExt ext_, p_ext_;
};

}  // namespace espn
