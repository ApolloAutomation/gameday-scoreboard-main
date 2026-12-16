// The Golf display: a tour's leaderboard, whole panel; pure.
#pragma once

#include "app_board.h"

namespace espn {

// "Fowler T14 -5, today -2 thru 11, up 4"
std::string golf_follow_text(const GolfRow &r, const GolfRowExt &x, GolfPhase phase);

class GolfApp final : public BoardApp {
 public:
  GolfApp();
  ~GolfApp() override;
  Display id() const override { return Display::GOLF; }
  const char *const *set_keys() const override;
  // golftour pga or lpga; golffollow, golfunfollow, golfanim
  AppSet set(const std::string &key, const std::string &value) override;
  void state(JsonObject out, int64_t now) const override;
  const GolfExt &ext() const { return this->ext_; }

 protected:
  League league_() const override { return this->prefs_.tour == 1 ? League::LPGA : League::PGA; }
  const char *name_() const override { return this->prefs_.tour == 1 ? "LPGA Tour" : "PGA Tour"; }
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
  LbNext next_card_(int64_t now, int w) const override;
  const char *last_head_() const override { return "LAST EVENT"; }
  std::string ticker_(LbCard c, int64_t now) const override;
  CueView cue_view_() const override;
  AnimKind cue_of_(const CueView &prev, const CueView &cur, AppCue *out) const override;
  uint8_t scene_() const override;

 private:
  GolfExt ext_, p_ext_;
};

}  // namespace espn
