// Golf's and NASCAR's displays: shared reads, picks and cards; pure.
#pragma once

#include <cstdint>
#include <string>

#include "apps.h"

namespace espn {

// The cards a leaderboard display rotates.
enum class LbCard : uint8_t { LIVE = 0, FOLLOW, NEXT, FINAL, LAST };
const char *lb_card_key(LbCard c);
// "pre", "live", "break", "final" or "off".
const char *lb_phase_key(GolfPhase p);
// Drawn over the rows: a followed name, the strip.
static const uint32_t kLbFollowInk = 0xFFC800;

// A followed golfer or driver, saved.
struct FollowPick {
  uint32_t id{0};
  char num[4]{};
  char name[24]{};
};

// The saved blob; tour is golf's (0 PGA, 1 LPGA).
struct BoardPrefs {
  uint8_t ver{1};
  uint8_t tour{0};
  uint8_t anim_off{0};  // 0 on: older blobs held 0 here
  uint8_t pad{0};
  FollowPick follow[kFollowMax]{};
};
static_assert(sizeof(BoardPrefs) == 132, "a saved blob keeps its size");

// Drops bad entries, packs the rest; false: reset.
bool board_prefs_clean(BoardPrefs &p);
// "<id>" or "<id>:<name>"; the field names one left out.
AppSet board_follow(BoardPrefs &p, const std::string &value, const FieldName *field, size_t n);
AppSet board_unfollow(BoardPrefs &p, const std::string &value);
size_t board_follow_count(const BoardPrefs &p);

// The next event's card, as words.
struct LbNext {
  bool valid{false};
  std::string name, when, venue, count;
  uint32_t count_color{0xFFFFFF};
};
// The winner's card, kept through the week as text.
struct LbWin {
  bool valid{false};
  char event[40]{};
  char winner[24]{};
  char line[32]{};
  char top_l[4][24]{};  // places 2 to 5: "T2 Fleetwood"
  char top_r[4][8]{};   // the score or number: "-18", "#9"
  uint8_t n_top{0};
  // NASCAR's: the winner's number and makers, by nascar_make_of
  char num[4]{};
  uint8_t make{0};
  uint8_t top_make[4]{};
};

void lb_next_frame(const LbNext &n, int w, int h, AppFrame &out);
// The biggest box clear of the frame's words and art.
constexpr int kLbSceneMinW = 24, kLbSceneMinH = 16, kLbSceneMaxH = 48;
// max_h: Golf's 48; the racing track may take more
AppBox lb_free_box(const AppFrame &f, int w, int h, int max_h = kLbSceneMaxH);

// One read's sole leader, winner and followed, for cues.
struct CueRow {
  uint32_t id{0};
  uint8_t thru{0};
  int16_t to_par{0};
  bool known{false};
  char name[24]{};
  char score[5]{};
  uint32_t rgb{0};  // racing: the car's color
};
struct CueView {
  bool valid{false};
  uint8_t phase{0};  // 0 other, 1 on, 2 final
  bool held{false};  // racing: stopped or held up
  char flag{0};      // racing: 'Y' yellow, 'R' red
  uint16_t lap{0};
  uint32_t start{0};  // racing: the shown session's start
  CueRow lead;       // id 0: tied or none
  CueRow winner;
  CueRow follow[kFollowMax];
};
// prev to cur's cue; lead: the last sole leader
AnimKind golf_cue(const CueView &prev, const CueView &cur, uint32_t lead, AppCue *out);
AnimKind nascar_cue(const CueView &prev, const CueView &cur, uint32_t lead, AppCue *out);
// Racing's: win, start, flag, then a new leader. open: F1's
AnimKind race_cue(const CueView &prev, const CueView &cur, uint32_t lead, AppCue *out, bool open);
// A race session's cue phase; held: stopped
uint8_t race_cue_phase(RacePhase p);
bool race_held(GolfStatus s);

// A display's cues between reads, one pending at most.
struct CueTrack {
  CueView was;
  bool armed{false};
  bool pending{false};
  int64_t read{0}, last{0};
  uint32_t lead{0};
  uint32_t waved{0};  // the last yellow or green flag
  std::string event;
  AppCue cue;
  // The same event's next read, within 20 min
  bool fresh(const std::string &ev, int64_t now) const { return armed && ev == event && now - read <= 20 * 60; }
  // Kept unless another small cue played within 90 s
  void offer(AnimKind k, AppCue &&c, int64_t now);
  void after(const CueView &cur, const std::string &ev, int64_t now);
  bool take(AppCue &out);
  void played(AnimKind k);
  // One read: of(prev, cur, out) picks its cue while on
  template<class F> void step(const CueView &cur, const std::string &ev, int64_t now, bool on, F of) {
    this->pending = false;
    const bool f = this->fresh(ev, now);
    if (!f)
      this->lead = 0;
    if (f && on) {
      AppCue c;
      const AnimKind k = of(this->was, cur, &c);
      this->offer(k, std::move(c), now);
    }
    this->after(cur, ev, now);
  }
};
// head: "FINAL" or "LAST EVENT"; checker: a flag strip.
void lb_win_frame(const LbWin &x, const char *head, bool checker, int w, int h, AppFrame &out);

// A golf tour or racing series as a full-panel display.
class BoardApp : public App {
 public:
  enum class Read : uint8_t { HEADER, CALENDAR, NONE };
  static constexpr int kReads = (int) Read::NONE;
  // Out of line, built for size: its members are large.
  BoardApp();
  ~BoardApp() override;
  // A card's seconds on screen, by card.
  static uint32_t card_s(LbCard c, bool live);

  // ESPN's, waiting with Game Day: none of its own.
  const char *const *hosts() const override;
  void *prefs() override { return &this->prefs_; }
  size_t prefs_size() const override { return sizeof(BoardPrefs); }
  void setup() override;
  void state(JsonObject out, int64_t now) const override;
  uint32_t poll_ms(int64_t now) const override;
  bool request(int64_t now, AppRequest &out) override;
  bool filter(JsonDocument &f) override;
  bool parse_doc(JsonObjectConst root, int64_t now) override;
  bool reads_espn() const override { return true; }
  void apply(bool ok, int64_t now) override;
  void dropped() override { this->inflight_ = Read::NONE; }
  // Its league: filter, parse_doc and apply as a header read.
  bool share(League league) override;
  void frame(int w, int h, int64_t now, AppFrame &out) const override;
  uint32_t redraw_ms() const override { return this->redraw_; }
  void shown(bool on) override;
  AppContent content(int64_t now) const override;
  bool cue(AppCue &out) override;
  void cue_played(AnimKind k) override;
  bool anim_on() const { return this->prefs_.anim_off == 0; }
  // One read's view against the last; cue() takes its cue
  void cue_step(const CueView &cur, const std::string &event, int64_t now);

  size_t rotation(int64_t now, LbCard *out, size_t cap) const;
  LbCard card(int64_t now, uint32_t *left = nullptr) const;
  Read next_read(int64_t now, int64_t &at) const;
  const GameSnapshot &snap() const { return this->snap_; }
  const BoardPrefs &picks() const { return this->prefs_; }
  const LbWin &last() const { return this->won_; }
  const GolfNext &calendar_next() const { return this->next_; }
  uint8_t fails() const { return this->fails_; }

 protected:
  virtual League league_() const = 0;
  virtual const char *name_() const = 0;  // "PGA Tour", "NASCAR"
  virtual void header_filter_(JsonDocument &f) const = 0;
  virtual void calendar_filter_(JsonDocument &f) const = 0;
  // Fetch task: into p_snap_ and the derived's own extras.
  virtual int header_parse_(JsonObjectConst root) = 0;
  virtual int calendar_parse_(JsonObjectConst root, int64_t now) = 0;
  // Main loop: the read just parsed becomes the shown one.
  virtual void header_take_(int64_t now) = 0;
  virtual bool read_older_() const = 0;
  virtual uint32_t header_poll_ms_(int64_t now) const = 0;
  virtual bool has_board_() const = 0;
  virtual bool live_() const = 0;
  virtual bool final_recent_(int64_t now) const = 0;
  virtual bool needs_calendar_() const = 0;
  virtual size_t following_() const = 0;  // followed rows in this read
  virtual const FieldName *field_(size_t &n) const = 0;
  virtual void follow_state_(JsonObject /*o*/, size_t /*k*/) const {}
  virtual void phase_state_(JsonObject out) const = 0;
  // LIVE or FOLLOW rows into l; FOLLOW: the followed alone.
  virtual void lines_(size_t rows, bool wide, bool follow, BoardLines &l) const = 0;
  virtual std::string strip_line_(size_t k, size_t chars) const = 0;
  virtual void band_(LbCard /*c*/, int /*w*/, int /*h*/, AppFrame & /*out*/) const {}
  virtual LbNext next_card_(int64_t now, int w) const = 0;
  virtual const char *last_head_() const = 0;
  virtual bool checker_() const { return false; }
  virtual std::string ticker_(LbCard c, int64_t now) const = 0;
  virtual CueView cue_view_() const = 0;
  virtual AnimKind cue_of_(const CueView &prev, const CueView &cur, AppCue *out) const = 0;
  virtual uint8_t scene_() const = 0;  // kSkyGreen or kSkyTrack
  // LIVE drawn whole, track and all; false: the shared table
  virtual bool race_frame_(int /*w*/, int /*h*/, int64_t /*now*/, AppFrame & /*out*/) const { return false; }
  // The free box's scene: its venue and cars
  virtual void scene_fill_(LbCard /*c*/, AppSky & /*k*/) const {}
  // "0" or "1": its animations switch
  AppSet anim_key_(const std::string &value);
  // The next read starts the cues over
  void disarm_() { this->cues_.armed = false; }
  void cue_check_(int64_t now);
  void scene_box_(LbCard c, int w, int h, int64_t now, AppFrame &out) const;
  // Settings changed: every read from the start.
  void reset_reads_();
  bool followed_(uint32_t id) const;
  AppSet follow_key_(bool add, const std::string &value);

  BoardPrefs prefs_;
  GameSnapshot snap_, p_snap_;
  GolfNext next_, p_next_;
  LbWin won_;
  int found_{0};
  Read inflight_{Read::NONE};
  bool refresh_{false};
  bool shared_{false};  // the last header came from Game Day
  uint8_t cal_pass_{0};  // 1: next season's list
  uint8_t stale_reads_{0};
  uint8_t fails_{0};
  std::string cal_after_, cal_for_;
  int64_t cal_after_start_{0};
  int64_t last_[kReads]{};
  int64_t ok_[kReads]{};
  int64_t last_any_{0};
  mutable uint32_t redraw_{1000};
  mutable uint32_t turn_ms_{0};  // a 64 wide LIVE's track turn
  // Cues: the last read's view, the sole leader
  CueTrack cues_;
};

}  // namespace espn
