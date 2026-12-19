// The Creator Stats display (app_creators.h).
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("Os")
#endif
#include "app_creators.h"

#include <algorithm>
#include <climits>
#include <cstdio>

#include "board_layout.h"
#include "flights.h"

namespace creators {

using espn::AppAlign;
using espn::AppFrame;
using esphome::gameday::BoardFont;
using esphome::gameday::TickerSpan;

namespace {

const uint32_t kWhite = 0xFFFFFF, kLabel = 0xA0A0A0, kDim = 0x808080, kSecond = 0xD0D0D0;
const uint32_t kSvc = 0x9CB8D8, kStale = 0x707070, kWarn = 0xFFB000, kBar = 0x203C8C;

// One label; out of line, so one copy.
__attribute__((noinline)) void add(AppFrame &f, int x, int y, int w, BoardFont font, AppAlign al, uint32_t color,
                                   std::string text) {
  espn::AppText t;
  t.x = (int16_t) x;
  t.y = (int16_t) y;
  t.w = (int16_t) w;
  t.font = font;
  t.align = al;
  t.color = color;
  t.text = std::move(text);
  f.texts.push_back(std::move(t));
}

bool key_state(St s) {
  return s == St::BADKEY || s == St::REFUSED || s == St::APIOFF || s == St::BLOCKED || s == St::QUOTA;
}

// Figures from before a problem, or two reads missed: gray.
bool gray(St st, int64_t age, int64_t every) {
  return (st != St::OK && st != St::WAIT) || age > std::max(CreatorsApp::kStaleS, 2 * every);
}

}  // namespace

void Host::fail(int64_t now, int64_t first, int64_t cap, uint32_t retry_after_ms, uint32_t rnd) {
  if (this->fails < 255)
    this->fails++;
  int64_t w = first;
  for (uint8_t i = 1; i < this->fails && w < cap; i++)
    w *= 2;
  w += rnd % (uint32_t) (w / 8 + 1);
  if (w > cap)
    w = cap;
  const int64_t ra = (retry_after_ms + 999) / 1000;
  if (ra > w)
    w = ra < 6 * 3600 ? ra : 6 * 3600;
  this->until = now + w;
}

// ---- Settings and state ------------------------------------------------------------

const char *const *CreatorsApp::hosts() const {
  // Mastodon's are the owner's own servers
  static const char *const kList[] = {"youtube.googleapis.com", "public.api.bsky.app", "api.github.com", nullptr};
  return kList;
}

void CreatorsApp::setup() {
  prefs_clean(this->prefs_);
  this->rematch_(false);
}

// Stats follow their accounts; new ones owe a check.
void CreatorsApp::rematch_(bool check) {
  Stat old[kSlots];
  bool used[kSlots]{};
  for (int i = 0; i < kSlots; i++)
    old[i] = this->stat_[i];
  const int n = this->count_();
  for (int i = 0; i < kSlots; i++) {
    Stat s;
    if (i < n) {
      const Slot &sl = this->prefs_.slots[i];
      s.id = slot_id(sl);
      s.check = check;
      for (int j = 0; j < kSlots; j++)
        if (!used[j] && old[j].id == s.id) {
          s = old[j];
          used[j] = true;
          break;
        }
      if (!slot_valid(sl)) {
        s.st = St::BAD;
      } else if (slot_svc(sl) == Svc::YOUTUBE && !this->has_key_()) {
        s.st = St::NOKEY;
      } else if (s.st == St::BAD || s.st == St::NOKEY) {
        s.st = St::WAIT;
        s.check = check;
      }
    }
    this->stat_[i] = s;
  }
}

espn::AppSet CreatorsApp::set(const std::string &key, const std::string &value) {
  char was[kKeyLen + 1];
  memcpy(was, this->prefs_.yt_key, sizeof was);
  const espn::AppSet r = creators_set(this->prefs_, key, value);
  // The same key again: YouTube's held accounts retry
  if (r == espn::AppSet::SAME && key == "crytkey" && this->has_key_()) {
    bool held = false;
    for (int i = 0; i < this->count_(); i++) {
      Stat &s = this->stat_[i];
      if (this->svc_(i) != Svc::YOUTUBE || !key_state(s.st))
        continue;
      held = true;
      s.st = St::WAIT;
      s.check = true;
      s.due = 0;
      s.fails = 0;
    }
    if (held)
      this->host_[HOST_YOUTUBE].ok();
    return held ? espn::AppSet::CHANGED : r;
  }
  if (r != espn::AppSet::CHANGED)
    return r;
  this->rematch_(true);
  // A new key: YouTube's accounts start over
  if (memcmp(was, this->prefs_.yt_key, sizeof was) != 0) {
    this->host_[HOST_YOUTUBE].ok();
    for (int i = 0; i < this->count_(); i++) {
      Stat &s = this->stat_[i];
      if (this->svc_(i) != Svc::YOUTUBE || s.st == St::BAD || s.st == St::NOKEY)
        continue;
      s.st = St::WAIT;
      s.check = true;
      s.due = 0;
      s.fails = 0;
    }
  }
  return r;
}

St CreatorsApp::status(int i, int64_t now) const {
  (void) now;
  return this->stat_[i].st;
}

espn::AppContent CreatorsApp::content(int64_t now) const {
  bool wait = false;
  for (int i = 0; i < this->count_(); i++) {
    if (this->fresh(i, now))
      return espn::AppContent::READY;
    wait = wait || this->stat_[i].st == St::WAIT;
  }
  return wait ? espn::AppContent::UNREAD : espn::AppContent::NONE;
}

bool CreatorsApp::fresh(int i, int64_t now) const {
  const Stat &s = this->stat_[i];
  if (s.n == 0 || s.st == St::NOTFOUND || s.st == St::BAD || s.st == St::NOKEY)
    return false;
  return this->svc_(i) != Svc::YOUTUBE || now - s.read_at < kYouTubeKeepS;
}

void CreatorsApp::state(JsonObject out, int64_t now) const {
  out["max"] = kSlots;
  JsonArray list = out["list"].to<JsonArray>();
  for (int i = 0; i < this->count_(); i++) {
    const Stat &s = this->stat_[i];
    JsonObject o = list.add<JsonObject>();
    o["slot"] = i + 1;
    o["svc"] = svc_key(this->svc_(i));
    o["handle"] = this->prefs_.slots[i].handle;
    o["st"] = st_key(this->status(i, now));
    if (!this->fresh(i, now))
      continue;
    static const char *const kKeys[] = {"main", "second", "third"};
    for (int k = 0; k < s.n && k < 3; k++)
      o[kKeys[k]] = s.v[k];
    if (s.hidden)
      o["hidden"] = true;
    o["ago"] = now - s.read_at;
  }
  // The key never leaves: its last four only
  JsonObject key = out["key"].to<JsonObject>();
  const size_t len = strlen(this->prefs_.yt_key);
  key["set"] = len > 0;
  if (len > 0 && this->has_key_())
    key["end"] = std::string(this->prefs_.yt_key + len - 4);
  else if (len > 0)
    key["ok"] = false;
}

// ---- Reads ---------------------------------------------------------------------------

Host &CreatorsApp::host_of_(int i) {
  const Svc v = this->svc_(i);
  return v == Svc::MASTODON ? this->stat_[i].server
         : v == Svc::YOUTUBE ? this->host_[HOST_YOUTUBE]
         : v == Svc::BLUESKY ? this->host_[HOST_BLUESKY]
                             : this->host_[HOST_GITHUB];
}

const Host &CreatorsApp::host_of_(int i) const { return const_cast<CreatorsApp *>(this)->host_of_(i); }

int64_t CreatorsApp::every_(int i) const {
  switch (this->svc_(i)) {
    case Svc::YOUTUBE:
      return kYouTubeS;
    case Svc::GITHUB: {
      int64_t n = 0;
      for (int j = 0; j < this->count_(); j++)
        n += this->svc_(j) == Svc::GITHUB ? 1 : 0;
      return n * kGitHubEachS > kGitHubMinS ? n * kGitHubEachS : kGitHubMinS;
    }
    case Svc::BLUESKY:
      return kBlueskyS;
    default:
      return kMastodonS;
  }
}

int64_t CreatorsApp::due_(int i) const {
  const Stat &s = this->stat_[i];
  if (s.st == St::BAD || s.st == St::NOKEY)
    return INT64_MAX;
  const int64_t h = this->host_of_(i).until;
  return s.due > h ? s.due : h;
}

int CreatorsApp::next_read(int64_t now, bool on, int64_t &at) const {
  (void) now;
  int best = -1;
  at = INT64_MAX;
  for (int i = 0; i < this->count_(); i++) {
    if (!on && !this->stat_[i].check)
      continue;
    const int64_t d = this->due_(i);
    if (d < at) {
      at = d;
      best = i;
    }
  }
  return best;
}

uint32_t CreatorsApp::poll_ms(int64_t now) const {
  int64_t at;
  if (this->next_read(now, true, at) < 0)
    return 60 * 1000;
  if (at <= now || at <= this->last_start_)
    return 0;
  const int64_t s = at - this->last_start_;
  return s > 6 * 3600 ? 6 * 3600 * 1000 : (uint32_t) (s * 1000);
}

uint32_t CreatorsApp::off_poll_ms_(int64_t now) const {
  int64_t at;
  if (this->next_read(now, false, at) < 0)
    return 0;
  // 0 here never reads: 1 ms is now
  if (at <= now || at <= this->last_start_)
    return 1;
  const int64_t s = at - this->last_start_;
  return s > 6 * 3600 ? 6 * 3600 * 1000 : (uint32_t) (s * 1000);
}

bool CreatorsApp::request(int64_t now, espn::AppRequest &out) {
  // A read given up on counts as failed.
  if (this->asked_.on) {
    this->result_ = espn::AppResult{};
    this->finish_(false, Read{}, now);
  }
  for (int i = 0; i < this->count_(); i++) {
    Stat &s = this->stat_[i];
    if (this->svc_(i) == Svc::YOUTUBE && s.n > 0 && now - s.read_at >= kYouTubeKeepS)
      s.n = 0;
  }
  int64_t at;
  const int i = this->next_read(now, this->on_, at);
  if (i < 0 || at > now)
    return false;
  const Slot &sl = this->prefs_.slots[i];
  const Svc v = slot_svc(sl);
  out.url = read_url(sl);
  out.body.clear();
  out.headers.clear();
  out.errors = v == Svc::YOUTUBE || v == Svc::BLUESKY;
  // The key and the owner's server go nowhere else
  out.no_redirect = v == Svc::YOUTUBE || v == Svc::MASTODON;
  out.own_host = v == Svc::MASTODON;
  espn::app_header(out, "User-Agent", ::flights::caller_agent(espn::app_env().version));
  // The key in a header, never the address
  if (v == Svc::YOUTUBE)
    espn::app_header(out, "X-Goog-Api-Key", this->prefs_.yt_key);
  if (v == Svc::GITHUB)
    espn::app_header(out, "Accept", "application/vnd.github+json");
  this->asked_ = Asked{true, this->stat_[i].id, v, slot_repo(sl), this->stat_[i].check, now};
  this->p_ = Read{};
  this->stat_[i].check = false;
  this->last_start_ = now;
  this->result_ = espn::AppResult{};
  return true;
}

bool CreatorsApp::filter(JsonDocument &f) {
  if (!this->asked_.on)
    return false;
  fill_filter(this->asked_.svc, f);
  return true;
}

bool CreatorsApp::parse_doc(JsonObjectConst root, int64_t now) {
  (void) now;
  return read_doc(this->asked_.svc, this->asked_.repo, root, this->p_);
}

void CreatorsApp::dropped() {
  // A check cut short is still owed
  for (int i = 0; i < this->count_() && this->asked_.on && this->asked_.check; i++)
    if (this->stat_[i].id == this->asked_.id)
      this->stat_[i].check = true;
  this->asked_.on = false;
  this->result_ = espn::AppResult{};
}

void CreatorsApp::apply(bool ok, int64_t now) { this->finish_(ok, this->p_, now); }

// Every YouTube account waits on the key.
void CreatorsApp::key_state_(St st, int64_t now) {
  Host &h = this->host_[HOST_YOUTUBE];
  h.fails = 0;
  h.until = st == St::QUOTA ? next_quota_reset(now) : now + (st == St::APIOFF ? 600 : 3600);
  for (int i = 0; i < this->count_(); i++)
    if (this->svc_(i) == Svc::YOUTUBE && this->stat_[i].st != St::BAD && this->stat_[i].st != St::NOKEY)
      this->stat_[i].st = st;
}

void CreatorsApp::finish_(bool ok, const Read &rd, int64_t now) {
  const espn::AppResult r = this->result_;
  this->result_ = espn::AppResult{};
  if (!this->asked_.on)
    return;
  this->asked_.on = false;
  int i = -1;
  for (int j = 0; j < this->count_() && i < 0; j++)
    if (this->stat_[j].id == this->asked_.id)
      i = j;
  if (i < 0)
    return;  // removed while it was read
  Stat &s = this->stat_[i];
  Host &h = this->host_of_(i);
  const Svc v = this->asked_.svc;
  this->rnd_ = this->rnd_ * 1664525u + 1013904223u;
  if (ok) {
    h.ok();
    memcpy(s.v, rd.v, sizeof s.v);
    s.n = rd.n;
    s.hidden = rd.hidden;
    s.read_at = now;
    s.st = St::OK;
    s.fails = 0;
    s.due = this->asked_.at + this->every_(i);
    for (int j = 0; j < this->count_() && v == Svc::YOUTUBE; j++)
      if (key_state(this->stat_[j].st))
        this->stat_[j].st = St::WAIT;
    return;
  }
  St why = rd.why;
  const int status = r.status;
  if (why == St::WAIT) {
    if (status == 404 || status == 410 || (v == Svc::BLUESKY && status == 400))
      why = St::NOTFOUND;
    else if (v == Svc::MASTODON && status == 401)
      why = St::SIGNIN;
    // Sent elsewhere: not this server's account
    else if (v == Svc::MASTODON && status >= 300 && status < 400)
      why = St::NOTFOUND;
    else if (v == Svc::GITHUB && (status == 403 || status == 429))
      why = St::LIMIT;
    else if (v == Svc::YOUTUBE && status >= 400 && status <= 403)
      why = St::REFUSED;
  }
  if (key_state(why)) {
    this->key_state_(why, now);
    return;
  }
  if (why == St::NOTFOUND || why == St::SIGNIN) {
    h.ok();
    s.st = why;
    s.n = 0;
    s.fails = 0;
    s.due = now + kNotFoundS;
    return;
  }
  if (why == St::LIMIT) {
    h.fail(now, 900, 3600, r.retry_after_ms, this->rnd_);
    s.st = St::LIMIT;
    s.due = 0;
    return;
  }
  // No answer, a server error or too fast
  const bool refused = r.refused || why == St::RATE;
  // GitHub's every try counts against the home
  h.fail(now, v == Svc::GITHUB ? 600 : refused ? 300 : 30, 3600, r.retry_after_ms, this->rnd_);
  s.due = 0;
  if (s.fails < 255)
    s.fails++;
  if (s.fails >= kNoDataFails)
    s.st = St::UNREACH;
  else if (this->asked_.check)
    s.check = true;  // still owed, after the host's wait
}

// ---- Frames --------------------------------------------------------------------------

int CreatorsApp::shown_slot(int64_t now) const {
  const int n = this->count_();
  if (n == 0)
    return -1;
  return (int) ((now > 0 ? now / kCardS : 0) % n);
}

void CreatorsApp::card_(int i, int x0, int cw, int64_t now, AppFrame &out) const {
  const Slot &sl = this->prefs_.slots[i];
  const Stat &s = this->stat_[i];
  const Svc v = slot_svc(sl);
  const bool wide = cw >= 128;
  const int n = this->count_();
  add(out, x0, 0, wide ? 60 : 40, BoardFont::S8, AppAlign::LEFT, kSvc, svc_name(v));
  if (n > 1) {
    char buf[24];
    snprintf(buf, sizeof buf, "%d/%d", i + 1, n);
    add(out, x0 + (wide ? 98 : 44), 0, wide ? 30 : 20, BoardFont::S8, AppAlign::RIGHT, kDim, buf);
  }
  add(out, x0, wide ? 8 : 9, cw, BoardFont::S8, AppAlign::LEFT, kWhite, short_handle(sl, (size_t) cw / 5));
  const St st = this->status(i, now);
  if (!this->fresh(i, now)) {
    const char *a, *b;
    st_lines(st, v, a, b);
    const uint32_t c = st == St::WAIT ? kLabel : kWarn;
    add(out, x0, 22, cw, BoardFont::S8, AppAlign::CENTER, c, a);
    if (*b != '\0')
      add(out, x0, 31, cw, BoardFont::S8, AppAlign::CENTER, c, b);
    return;
  }
  const bool grey = gray(st, now - s.read_at, this->every_(i));
  const uint32_t num = grey ? kStale : kWhite;
  const bool alt = now > 0 && (now / kAltS) % 2 == 1;
  if (!wide) {
    // One number, then the next, every 4 s
    const int k = alt && s.n > 1 ? 1 : 0;
    add(out, x0, 18, 64, BoardFont::S24, AppAlign::CENTER, num, count_short(s.v[k]));
    add(out, x0, 43, 64, BoardFont::S8, AppAlign::CENTER, kLabel, value_label(sl, s.hidden, k, s.v[k]));
    return;
  }
  add(out, x0, 15, 84, BoardFont::S32, AppAlign::LEFT, num, count_short(s.v[0]));
  add(out, x0, 46, 84, BoardFont::S8, AppAlign::LEFT, kLabel, value_label(sl, s.hidden, 0, s.v[0]));
  if (s.n < 2)
    return;
  const int k = alt && s.n > 2 ? 2 : 1;
  add(out, x0 + 86, 18, 42, BoardFont::S16, AppAlign::RIGHT, grey ? kStale : kSecond, count_short(s.v[k]));
  add(out, x0 + 86, 35, 42, BoardFont::S8, AppAlign::RIGHT, kLabel, value_label(sl, s.hidden, k, s.v[k]));
}

// Rows of S8: service, handle, figures or why.
void CreatorsApp::list_(const int *idx, int rows, int y0, int pitch, int w, int64_t now, AppFrame &out) const {
  const bool wide = w >= 190;
  const int fx = wide ? 114 : 83, fw = wide ? 35 : 45, ww = wide ? 76 : 45;
  for (int r = 0; r < rows; r++) {
    const int i = idx[r], y = y0 + r * pitch;
    const Slot &sl = this->prefs_.slots[i];
    const Stat &s = this->stat_[i];
    const bool figures = this->fresh(i, now);
    // A count leaves room before its five letters
    const int hw = wide ? 70 : figures ? 58 : 40;
    add(out, 0, y, 40, BoardFont::S8, AppAlign::LEFT, kSvc, svc_name(slot_svc(sl)));
    add(out, 42, y, hw, BoardFont::S8, AppAlign::LEFT, kWhite, short_handle(sl, (size_t) hw / 5));
    const St st = this->status(i, now);
    if (!figures) {
      add(out, fx, y, ww, BoardFont::S8, AppAlign::RIGHT, st == St::WAIT ? kLabel : kWarn, st_word(st));
      continue;
    }
    const bool grey = gray(st, now - s.read_at, this->every_(i));
    add(out, fx, y, fw, BoardFont::S8, AppAlign::RIGHT, grey ? kStale : kWhite, count_short(s.v[0]));
    if (wide && s.n > 1)
      add(out, 152, y, 38, BoardFont::S8, AppAlign::RIGHT, grey ? kStale : kLabel, count_short(s.v[1]));
  }
}

std::string CreatorsApp::ticker_(int64_t now, std::vector<TickerSpan> &spans) const {
  std::string line;
  for (int i = 0; i < this->count_(); i++) {
    const Slot &sl = this->prefs_.slots[i];
    const Stat &s = this->stat_[i];
    if (!line.empty())
      line += " | ";
    const char *name = svc_name(slot_svc(sl));
    espn::app_span(spans, name, kSvc);
    line += std::string(name) + " " + esphome::gameday::panel_text(full_handle(sl));
    if (!this->fresh(i, now)) {
      const St st = this->status(i, now);
      const std::string p = st_phrase(st, sl);
      line += ": " + p;
      if (st != St::WAIT)
        espn::app_span(spans, p, kWarn);
      continue;
    }
    for (int k = 0; k < s.n && k < 3; k++)
      line += std::string(k == 0 ? " " : ", ") + count_short(s.v[k]) + " " + value_label(sl, s.hidden, k, s.v[k]);
    const St st = this->status(i, now);
    if (st != St::OK && st != St::WAIT) {
      const std::string p = st_phrase(st, sl);
      line += " (" + p + ")";
      espn::app_span(spans, p, kWarn);
    }
  }
  return line;
}

void CreatorsApp::frame(int w, int h, int64_t now, AppFrame &out) const {
  const int n = this->count_();
  if (n == 0) {
    out.message = "Add channels on the device page";
    out.ticker = "Creator Stats: add your channels on the device page";
    return;
  }
  const int cur = this->shown_slot(now);
  int idx[kSlots];
  if (esphome::gameday::tall_board(w, h)) {
    // The card, then the rest in turn under it
    this->card_(cur, 0, 128, now, out);
    for (int k = 1; k < n; k++)
      idx[k - 1] = (cur + k) % n;
    this->list_(idx, n - 1, 58, 10, 128, now, out);
  } else if (w >= 192 && n > 1) {
    add(out, 0, 0, 120, BoardFont::S8, AppAlign::LEFT, kLabel, "Creator Stats");
    for (int k = 0; k < n; k++)
      idx[k] = k;
    this->list_(idx, n, 8, 8, 190, now, out);
    out.bar = espn::AppFill{0, (int16_t) (8 + 8 * cur), 190, 8, kBar};
    if (w >= 256)
      this->card_(cur, 192, 64, now, out);
  } else {
    const int cw = w >= 128 ? 128 : 64;
    this->card_(cur, (w - cw) / 2, cw, now, out);
  }
  out.ticker = this->ticker_(now, out.spans);
}

}  // namespace creators
