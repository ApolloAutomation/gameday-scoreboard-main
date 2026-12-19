// The Creator Stats display: reads, waits and frames; pure.
#pragma once

#include <cstdint>
#include <string>

#include "apps.h"
#include "creators.h"

namespace creators {

// One host's own wait, or one Mastodon server's.
struct Host {
  uint8_t fails{0};
  int64_t until{0};
  void ok() { *this = Host{}; }
  bool may(int64_t now) const { return now >= this->until; }
  // Doubles from first to at most cap seconds.
  void fail(int64_t now, int64_t first, int64_t cap, uint32_t retry_after_ms, uint32_t rnd);
};

// What the panel knows of one saved account.
struct Stat {
  uint32_t id{0};  // slot_id of the account it's for
  uint64_t v[3]{};
  uint8_t n{0};
  bool hidden{false};
  St st{St::WAIT};
  uint8_t fails{0};  // in a row
  bool check{false};  // one read owed after a change
  int64_t read_at{0};
  int64_t due{0};
  Host server;  // a Mastodon account's server
};

class CreatorsApp final : public espn::App {
 public:
  enum HostId : uint8_t { HOST_YOUTUBE = 0, HOST_BLUESKY, HOST_GITHUB, kHosts };
  // Seconds between one account's reads while on screen.
  static constexpr int64_t kYouTubeS = 600, kBlueskyS = 300, kMastodonS = 300;
  // GitHub's 60 an hour is the whole home's
  static constexpr int64_t kGitHubMinS = 1800, kGitHubEachS = 600;
  static constexpr int64_t kNotFoundS = 3600;
  // YouTube's figures go unshown after a day.
  static constexpr int64_t kYouTubeKeepS = 86400;
  static constexpr int64_t kStaleS = 1800;
  static constexpr int64_t kCardS = 8, kAltS = 4;
  static constexpr uint8_t kNoDataFails = 3;

  espn::Display id() const override { return espn::Display::CREATORS; }
  const char *const *hosts() const override;
  void *prefs() override { return &this->prefs_; }
  size_t prefs_size() const override { return sizeof(Prefs); }
  void setup() override;
  const char *const *set_keys() const override { return kCreatorSetKeys; }
  espn::AppSet set(const std::string &key, const std::string &value) override;
  bool secret(const std::string &key) const override { return key == "crytkey"; }
  void state(JsonObject out, int64_t now) const override;
  void shown(bool on) override { this->on_ = on; }
  espn::AppContent content(int64_t now) const override;
  uint32_t poll_ms(int64_t now) const override;
  uint32_t night_poll_ms(int64_t now) const override { return this->off_poll_ms_(now); }
  uint32_t idle_poll_ms(int64_t now) const override { return this->off_poll_ms_(now); }
  bool request(int64_t now, espn::AppRequest &out) override;
  bool filter(JsonDocument &f) override;
  bool parse_doc(JsonObjectConst root, int64_t now) override;
  void ended(const espn::AppResult &r) override { this->result_ = r; }
  bool own_backoff() const override { return true; }
  void apply(bool ok, int64_t now) override;
  void dropped() override;
  void frame(int w, int h, int64_t now, espn::AppFrame &out) const override;
  uint32_t redraw_ms() const override { return 1000; }

  const Prefs &saved() const { return this->prefs_; }
  const Stat &stat(int i) const { return this->stat_[i]; }
  const Host &host(HostId h) const { return this->host_[h]; }
  // The next account to read and when; -1 none.
  int next_read(int64_t now, bool on, int64_t &at) const;
  // The account on the card now.
  int shown_slot(int64_t now) const;
  // What the page and panel say of slot i.
  St status(int i, int64_t now) const;
  // Its figures may show: read, and YouTube's under a day.
  bool fresh(int i, int64_t now) const;

 private:
  int count_() const { return slot_count(this->prefs_); }
  Svc svc_(int i) const { return slot_svc(this->prefs_.slots[i]); }
  bool has_key_() const { return key_ok(this->prefs_.yt_key); }
  Host &host_of_(int i);
  const Host &host_of_(int i) const;
  int64_t every_(int i) const;
  int64_t due_(int i) const;
  uint32_t off_poll_ms_(int64_t now) const;
  void rematch_(bool check);
  void key_state_(St st, int64_t now);
  void finish_(bool ok, const Read &rd, int64_t now);
  void card_(int i, int x0, int w, int64_t now, espn::AppFrame &out) const;
  void list_(const int *idx, int rows, int y0, int pitch, int w, int64_t now, espn::AppFrame &out) const;
  std::string ticker_(int64_t now, std::vector<esphome::gameday::TickerSpan> &spans) const;

  Prefs prefs_;
  Stat stat_[kSlots];
  Host host_[kHosts];
  // The read in flight, kept apart from prefs_
  struct Asked {
    bool on{false};
    uint32_t id{0};
    Svc svc{Svc::NONE};
    bool repo{false};
    bool check{false};  // the read was one owed
    int64_t at{0};
  } asked_;
  Read p_;  // written by parse on the fetch task
  espn::AppResult result_;
  int64_t last_start_{0};
  uint32_t rnd_{0x2545F491};
  bool on_{false};
};

}  // namespace creators
