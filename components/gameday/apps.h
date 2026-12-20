// Displays an area can show; pure, for host tests.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <new>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <ArduinoJson.h>

#include "board_layout.h"
#include "captive.h"
#include "espn_parse.h"
#include "health.h"
#include "idle.h"
#include "leagues.h"
#include "panel_text.h"
#include "anim_kind.h"
#include "poll_timing.h"
#include "recap.h"
#include "source_hockeytech.h"
#include "source_mlbstats.h"
#include "timezones.h"
#include "turns.h"

namespace espn {

// Saved as a byte: append only, never renumber.
enum class Display : uint8_t { GAMEDAY = 0, F1 = 1, MARKETS = 2, FLIGHTS = 3, WEATHER = 4, GOLF = 5, NASCAR = 6, CREATORS = 7 };
constexpr int kDisplayCount = 8;
static_assert(kGameSourceCount + kDisplayCount - 1 == kSourceCount, "a Source per display but Game Day");
static_assert(kHealthApps == kDisplayCount - 1, "the health block has a slot per display but Game Day");
static_assert(kDisplayCount <= kTurnSlots, "the saved turn times hold 8");

// The state document's and the set keys' names.
inline const char *display_key(Display d) {
  switch (d) {
    case Display::F1:
      return "f1";
    case Display::MARKETS:
      return "markets";
    case Display::FLIGHTS:
      return "flights";
    case Display::WEATHER:
      return "weather";
    case Display::GOLF:
      return "golf";
    case Display::NASCAR:
      return "nascar";
    case Display::CREATORS:
      return "creators";
    default:
      return "gameday";
  }
}

// What the device page calls it.
inline const char *display_name(Display d) {
  switch (d) {
    case Display::F1:
      return "F1";
    case Display::MARKETS:
      return "Stocks & Crypto";
    case Display::FLIGHTS:
      return "Flight Tracker";
    case Display::WEATHER:
      return "Weather";
    case Display::GOLF:
      return "Golf";
    case Display::NASCAR:
      return "NASCAR";
    case Display::CREATORS:
      return "Creator Stats";
    default:
      return "Scoreboard";
  }
}

// Bit per display the firmware has; Game Day's always.
constexpr uint16_t kGameDayOnly = 1;
static_assert(kDisplayCount <= 16, "the display mask holds 16");
inline bool display_has(uint16_t mask, int d) { return d >= 0 && d < kDisplayCount && ((mask >> d) & 1) != 0; }

// A saved byte the firmware lacks shows Game Day.
inline Display display_effective(uint8_t saved, uint16_t mask) {
  return display_has(mask, saved) ? (Display) saved : Display::GAMEDAY;
}

// Each other display reads and backs off on its own.
inline Source display_source(Display d) {
  return d == Display::GAMEDAY ? Source::ESPN : (Source) (kGameSourceCount + (int) d - 1);
}

// ---- What the main area shows --------------------------------------------------

enum class MainView : uint8_t { GAMEDAY = 0, APP, CLOCK };

// At night the clock, unless the display is busy.
inline MainView main_view(Display d, bool demo, bool night, bool busy) {
  if (d == Display::GAMEDAY || demo)
    return MainView::GAMEDAY;
  return night && !busy ? MainView::CLOCK : MainView::APP;
}

// Off or dim with a display on the main area.
inline bool app_main_dim(uint8_t idle_show, bool clock_valid, bool connected, bool busy, bool area_busy) {
  return idle_show == (uint8_t) IdleShow::OFF && clock_valid && connected && !busy && !area_busy;
}

// ---- The frame a display draws ---------------------------------------------------

constexpr int kAppRows = 6;
// Most points one polyline draws (the views' buffers).
constexpr size_t kAppLinePoints = 48;

struct AppPoint {
  int16_t x{0}, y{0};
  bool operator==(const AppPoint &o) const { return x == o.x && y == o.y; }
};

// Area-local pixels; fewer than two points draws nothing.
struct AppLine {
  std::vector<AppPoint> pts;
  uint32_t color{0xFFFFFF};
};

// Most labels a frame places itself (the views' pool).
constexpr size_t kAppTexts = 44;

enum class AppAlign : uint8_t { LEFT = 0, CENTER, RIGHT };

// A label at an area-local spot, clipped to w.
struct AppText {
  int16_t x{0}, y{0}, w{0};
  esphome::gameday::BoardFont font{esphome::gameday::BoardFont::S8};
  AppAlign align{AppAlign::LEFT};
  uint32_t color{0xFFFFFF};
  std::string text;
};

// Most logos a frame places (the views' pool).
constexpr size_t kAppIcons = 8;

// Source k's URL for key into out; 0: no more.
using AppIconUrl = size_t (*)(const char *key, uint8_t kind, uint8_t k, char *out, size_t n);

// A logo at an area-local spot; first source that loads.
struct AppIcon {
  int16_t x{0}, y{0};
  uint8_t px{7};
  uint8_t kind{0};
  char key[16]{};
  AppIconUrl url{nullptr};
  int8_t alt{-1};    // texts index shown only while no logo draws
  int8_t with{-1};   // texts index shown only while it draws
  bool mark{false};  // white edges cleared; unreadable counts as missing
};

// A filled box, area-local, under the rows; w 0: none.
struct AppFill {
  int16_t x{0}, y{0}, w{0}, h{0};
  uint32_t color{0};
};

// Most backdrop boxes a frame paints (the view's copy).
constexpr size_t kAppFills = 40;

// A 2-bit picture: 0 clear, 1-3 ink.
struct AppArt {
  int16_t x{0}, y{0};
  uint8_t w{0}, h{0};  // the bits' size, before scale
  const uint8_t *bits{nullptr};  // in flash, row by row, low bits first
  bool flip{false};              // mirrored left to right
  uint8_t scale{1};              // each bit drawn scale by scale
  uint32_t ink[3]{};
};
constexpr size_t kAppArt = 8;
// Drawn size, scale included.
constexpr int kAppArtMaxW = 128, kAppArtMaxH = 48;

// A boxed PNG map under the art, over black.
struct AppPhoto {
  int16_t x{0}, y{0};
  uint8_t w{0}, h{0};
  std::string url;  // empty when there is none
  std::string hold;  // drawn while url loads, if loaded
  int8_t alt{-1};    // texts index shown only while none draws
};
constexpr int kAppPhotoMaxW = 128, kAppPhotoMaxH = 120;

// Landmarks under a radar (landmarks.h); compared as bytes.
struct AppMapKeep {
  int16_t x{0}, y{0}, w{0}, h{0};
};
// A plane on the radar, in canvas pixels.
enum : uint8_t { kBlipPlane = 0, kBlipCard, kBlipAlert, kBlipGround };
enum : uint8_t { kBlipTrack = 1, kBlipOnGround = 2, kBlipIsCard = 4 };
struct AppBlip {
  int16_t x{0}, y{0}, track{0};  // track in degrees
  uint8_t ink{kBlipPlane};
  uint8_t flags{0};
  uint8_t number{0};  // its list row; 0 none
  uint8_t pad{0};
};
constexpr int kAppBlips = 8;
struct AppMap {
  int16_t x{0}, y{0}, w{0}, h{0};  // area-local; w 0: none
  int32_t lat_e4{0}, lon_e4{0};    // the map's middle
  int32_t scale_q16{0};            // canvas px per zoom-7 world px
  uint32_t set_id{0};              // the component fills it
  AppMapKeep keep[4]{};            // boxes no place label covers
  uint8_t roads{0};
  uint8_t ring{0};  // a circle's radius labels stay off; 0 none
  // The plane radar's rings, home and planes over the map
  uint8_t radar{0};
  uint8_t inner{0};  // dotted inner ring's radius; 0 none
  char ring_text[6]{};
  char tag[9]{};  // the nearest plane's name
  int8_t tag_of{-1};  // its blip; -1 none
  uint8_t n_blips{0};
  uint8_t wide{0};  // read past the owner's distance
  char inner_text[4]{};  // the inner ring's label
  uint8_t pad[2]{};
  AppBlip blips[kAppBlips]{};
};
static_assert(std::has_unique_object_representations_v<AppMap>, "AppMap compares as bytes");
// The view's canvas buffers' cap.
constexpr int kAppMapMaxW = 128, kAppMapMaxH = 120;

// The sky a display knows now (Weather's).
struct SkyNow {
  bool day{true};
  uint8_t cover{0};  // 0 clear to 3 overcast
  uint8_t fall{0};   // 0 none, 1 rain, 2 snow, 3 sleet
  uint8_t fog{0}, wind{0};
  uint8_t storm{0};   // thunder, so lightning strikes
  uint8_t rate{1};    // 0 light, 1 moderate, 2 heavy
  uint8_t ground{0};  // 0 dry, 1 wet, 2 snow
};
// kSkyAm: the sun rising; kSkyFade: right edge to black
enum : uint8_t { kSkyDay = 1, kSkyWx = 2, kSkyStill = 4, kSkyAm = 8, kSkyFade = 16, kSkyLandShift = 5 };
// A drawn plane over a scene (sky.h); compared as bytes.
struct AppSky {
  int16_t x{0}, y{0};  // area-local
  uint8_t w{0}, h{0};  // w 0: none
  uint8_t kind{0};     // a flights::PlaneKind; 0 the sky alone
  uint8_t flip{0}, scale{1}, flags{0};
  uint8_t cover{0}, fall{0}, fog{0}, wind{0}, moon{0};
  int8_t elev{45};  // the sun's, degrees, -30 to 60
  uint32_t tail{0};
  uint32_t seed{0};  // the plane's: clouds and stars
  uint32_t home{0};  // the home's: its land
  uint8_t scene{0};  // kSkyPlane, kSkyGreen, kSkyTrack or kSkyWeather
  uint8_t storm{0}, rate{0};
  uint8_t ground{0};  // SkyNow's, the season in the top 2 bits
  // kSkyTrack's venue, cars and race (track.h)
  uint8_t track{0}, cars{0}, race{0};
  uint8_t haze{0};  // kSkyWeather's smog 1 to 5; 6 heat
  uint16_t car[10]{};  // RGB565, the leader first
  uint8_t gap[10]{};   // behind the car ahead, 1/256 lap
  uint16_t follow{0};  // followed cars, a bit each
};
// The plane's sky, a golf green, a racing track, Weather's
enum : uint8_t { kSkyPlane = 0, kSkyGreen = 1, kSkyTrack = 2, kSkyWeather = 3 };
// kSkyWeather's tail: the calm box under the number
constexpr uint32_t sky_calm(int x, int y, int w, int h) {
  return (uint32_t) (x & 255) | (uint32_t) (y & 255) << 8 | (uint32_t) (w & 255) << 16 | (uint32_t) (h & 255) << 24;
}
static_assert(std::has_unique_object_representations_v<AppSky>, "AppSky compares as bytes");
constexpr int kAppSkyMaxW = 128, kAppSkyMaxH = 80;

// RGB565 then alpha, as runtime_image lays logos out.
inline void app_art_paint(const AppArt &a, uint8_t *out) {
  const int s = a.scale < 1 ? 1 : a.scale, ow = a.w * s, n = ow * a.h * s;
  for (int y = 0; y < a.h * s; y++)
    for (int x = 0; x < ow; x++) {
      const int bx = x / s, src = (y / s) * a.w + (a.flip ? a.w - 1 - bx : bx), i = y * ow + x;
      const uint8_t v = (uint8_t) ((a.bits[src / 4] >> (2 * (src % 4))) & 3);
      const uint32_t c = v == 0 ? 0 : a.ink[v - 1];
      const uint16_t rgb = (uint16_t) (((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F));
      out[2 * i] = (uint8_t) (rgb & 0xFF);
      out[2 * i + 1] = (uint8_t) (rgb >> 8);
      out[2 * n + i] = v == 0 ? 0 : 0xFF;
    }
}

// The leaderboard's shape: title, status, up to kAppRows rows.
struct AppFrame {
  BoardLines rows;
  std::string message;  // with no rows and no line, the centered words
  std::string ticker;
  std::vector<esphome::gameday::TickerSpan> spans;
  AppLine line;
  std::vector<AppText> texts;  // drawn over the rows
  std::vector<AppIcon> icons;
  std::vector<AppArt> art;
  AppFill bar;
  std::vector<AppFill> fills;  // painted under everything, in order
  AppPhoto photo;
  AppMap map;
  AppSky sky;
};

// Full screen: the rows as labels, pitch apart from y0.
inline void app_rows_texts(AppFrame &f, int w, int y0, int pitch) {
  using esphome::gameday::Spot;
  const BoardLines &b = f.rows;
  auto add = [&f](const Spot &at, int y, AppAlign al, uint32_t color, const std::string &s) {
    if (s.empty() || at.w <= 0)
      return;
    AppText t;
    t.x = at.x;
    t.y = (int16_t) y;
    t.w = at.w;
    t.align = al;
    t.color = color;
    t.text = s;
    f.texts.push_back(std::move(t));
  };
  // The leaderboard's look: its labels' opacities
  auto dim = [](uint32_t c, int opa) {
    return ((((c >> 16) & 0xFF) * opa / 255) << 16) | ((((c >> 8) & 0xFF) * opa / 255) << 8) | ((c & 0xFF) * opa / 255);
  };
  const esphome::gameday::RowsGeom g = esphome::gameday::rows_geom(w);
  add(g.title, 0, AppAlign::LEFT, dim(0xFFFFFF, 230), b.title);
  add(g.status, 0, g.wide ? AppAlign::RIGHT : AppAlign::CENTER, b.status_color, b.status);
  const esphome::gameday::RowsCells c = esphome::gameday::rows_cells(w, b.value_narrow, b.cols);
  static const int kOpa[4] = {191, 230, 255, 191};
  auto tint = [](const std::vector<int> &v, size_t i, uint32_t none) { return i < v.size() ? (uint32_t) v[i] : none; };
  for (size_t i = 0; i < b.name.size(); i++) {
    const int y = y0 + pitch * (int) i;
    const uint32_t col[4] = {tint(b.pos_color, i, 0xA0A0A0), tint(b.name_color, i, 0xFFFFFF),
                             tint(b.value_color, i, 0xFFFFFF), tint(b.detail_color, i, 0xA0A0A0)};
    const std::string *cell[4] = {i < b.pos.size() ? &b.pos[i] : nullptr, &b.name[i],
                                  i < b.value.size() ? &b.value[i] : nullptr, i < b.detail.size() ? &b.detail[i] : nullptr};
    for (int k = 0; k < 4; k++)
      if (cell[k] != nullptr)
        add(c.cell[k], y, k == 1 ? AppAlign::LEFT : AppAlign::RIGHT, c.own ? col[k] : dim(col[k], kOpa[k]), *cell[k]);
  }
  f.rows = BoardLines{};
}

// Rows, labels, a line, logos or art, else the message.
inline bool app_frame_board(const AppFrame &f) {
  return !f.rows.name.empty() || !f.texts.empty() || f.line.pts.size() >= 2 || !f.icons.empty() || !f.art.empty() ||
         f.sky.w > 0;
}

// Keeps the first and last, evenly between.
inline std::vector<AppPoint> app_line_thin(const std::vector<AppPoint> &pts, size_t max) {
  if (max < 2)
    return {};
  if (pts.size() <= max)
    return pts;
  std::vector<AppPoint> out;
  out.reserve(max);
  for (size_t i = 0; i < max; i++)
    out.push_back(pts[i * (pts.size() - 1) / (max - 1)]);
  return out;
}

// Cuts every column to kAppRows, the line to its buffer.
inline void app_frame_trim(AppFrame &f) {
  auto cut = [](auto &v) {
    if (v.size() > (size_t) kAppRows)
      v.resize(kAppRows);
  };
  cut(f.rows.pos);
  cut(f.rows.name);
  cut(f.rows.value);
  cut(f.rows.detail);
  cut(f.rows.value_color);
  cut(f.rows.name_color);
  cut(f.rows.pos_color);
  cut(f.rows.detail_color);
  if (f.rows.cols.size() != 8)
    f.rows.cols.clear();
  f.line.pts = app_line_thin(f.line.pts, kAppLinePoints);
  if (f.texts.size() > kAppTexts)
    f.texts.resize(kAppTexts);
  if (f.icons.size() > kAppIcons)
    f.icons.resize(kAppIcons);
  if (f.art.size() > kAppArt)
    f.art.resize(kAppArt);
  if (f.fills.size() > kAppFills)
    f.fills.resize(kAppFills);
  // One that can't be drawn goes
  for (size_t i = f.art.size(); i-- > 0;) {
    const AppArt &a = f.art[i];
    if (a.bits == nullptr || a.w == 0 || a.h == 0 || a.scale < 1 || a.w * a.scale > kAppArtMaxW ||
        a.h * a.scale > kAppArtMaxH)
      f.art.erase(f.art.begin() + i);
  }
  AppPhoto &p = f.photo;
  if (p.url.empty() || p.w == 0 || p.h == 0 || p.w > kAppPhotoMaxW || p.h > kAppPhotoMaxH)
    f.photo = AppPhoto();
  const AppMap &m = f.map;
  if (m.x < 0 || m.y < 0 || m.w < 16 || m.h < 16 || m.w > kAppMapMaxW || m.h > kAppMapMaxH || m.scale_q16 <= 0)
    f.map = AppMap();
  const AppSky &k = f.sky;
  if (k.x < 0 || k.y < 0 || k.w > kAppSkyMaxW || k.h > kAppSkyMaxH || k.scale < 1 || k.w < k.scale || k.h < k.scale)
    f.sky = AppSky();
}

// Flat x, y pairs clipped to the area.
inline std::vector<int16_t> app_line_xy(const AppLine &line, int w, int h) {
  std::vector<int16_t> out;
  if (line.pts.size() < 2 || w < 1 || h < 1)
    return out;
  const std::vector<AppPoint> pts = app_line_thin(line.pts, kAppLinePoints);
  out.reserve(pts.size() * 2);
  for (const AppPoint &p : pts) {
    out.push_back((int16_t) std::max(0, std::min<int>(p.x, w - 1)));
    out.push_back((int16_t) std::max(0, std::min<int>(p.y, h - 1)));
  }
  return out;
}

struct AppBox {
  int16_t x{0}, y{0}, w{0}, h{0};
};

// Raw points, y up, scaled into box.
inline std::vector<AppPoint> app_line_fit(const std::vector<float> &xs, const std::vector<float> &ys, AppBox box,
                                          bool keep_aspect) {
  std::vector<AppPoint> out;
  const size_t n = std::min(xs.size(), ys.size());
  if (n < 2 || box.w < 2 || box.h < 2)
    return out;
  float x0 = xs[0], x1 = xs[0], y0 = ys[0], y1 = ys[0];
  for (size_t i = 1; i < n; i++) {
    x0 = std::min(x0, xs[i]);
    x1 = std::max(x1, xs[i]);
    y0 = std::min(y0, ys[i]);
    y1 = std::max(y1, ys[i]);
  }
  const float spanx = x1 - x0, spany = y1 - y0;
  float sx = spanx > 0 ? (float) (box.w - 1) / spanx : 0.0f;
  float sy = spany > 0 ? (float) (box.h - 1) / spany : 0.0f;
  if (keep_aspect) {
    const float s = spanx <= 0 ? sy : spany <= 0 ? sx : std::min(sx, sy);
    sx = sy = s;
  }
  // Centered in what the scale leaves over.
  const float ox = box.x + ((box.w - 1) - spanx * sx) / 2.0f;
  const float oy = box.y + ((box.h - 1) - spany * sy) / 2.0f;
  out.reserve(n);
  for (size_t i = 0; i < n; i++) {
    AppPoint p;
    p.x = (int16_t) std::lround(ox + (xs[i] - x0) * sx);
    p.y = (int16_t) std::lround(oy + (y1 - ys[i]) * sy);
    if (out.empty() || !(out.back() == p))
      out.push_back(p);
  }
  return app_line_thin(out, kAppLinePoints);
}

// A price series left to right, highest at the top.
inline std::vector<AppPoint> app_sparkline(const std::vector<float> &values, AppBox box) {
  std::vector<float> xs(values.size());
  for (size_t i = 0; i < xs.size(); i++)
    xs[i] = (float) i;
  return app_line_fit(xs, values, box, false);
}

// ---- Reads ----------------------------------------------------------------------

struct AppHeader {
  std::string name, value;
};

// A User-Agent header replaces the panel's curl/8.0.
struct AppRequest {
  std::string url;
  std::string body;  // POST when set
  std::vector<AppHeader> headers;
  bool errors{false};  // 400 to 404 bodies parsed too
  bool no_redirect{false};  // a redirect is the answer
  // A host the owner named: short, capped, untimed
  bool own_host{false};
  // Another host's small read: untimed, no host wait
  bool side{false};
};

// One copy of each, shared by every display.
__attribute__((noinline)) inline void app_header(AppRequest &r, const char *name, std::string value) {
  r.headers.push_back(AppHeader{name, std::move(value)});
}
__attribute__((noinline)) inline void app_span(std::vector<esphome::gameday::TickerSpan> &v, std::string text,
                                               uint32_t rgb) {
  v.push_back({std::move(text), rgb});
}

// One response body, read once on the fetch task.
class AppStream {
 public:
  virtual ~AppStream() = default;
  virtual int read() = 0;
  virtual size_t readBytes(char *dst, size_t n) = 0;
  // The next character, left unread; -1 at the end.
  virtual int peek() = 0;
  // One value from here, through the board's JSON reader.
  virtual DeserializationError json(JsonDocument &doc, JsonDocument &filter, uint8_t nesting) = 0;
};

// A whole body in memory, for host tests.
class AppTextStream final : public AppStream {
 public:
  explicit AppTextStream(std::string text) : text_(std::move(text)) {}
  int read() override { return this->at_ < this->text_.size() ? (unsigned char) this->text_[this->at_++] : -1; }
  size_t readBytes(char *dst, size_t n) override {
    const size_t take = std::min(n, this->text_.size() - this->at_);
    memcpy(dst, this->text_.data() + this->at_, take);
    this->at_ += take;
    return take;
  }
  int peek() override { return this->at_ < this->text_.size() ? (unsigned char) this->text_[this->at_] : -1; }
  DeserializationError json(JsonDocument &doc, JsonDocument &filter, uint8_t nesting) override {
    return deserializeJson(doc, *this, DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(nesting));
  }

 private:
  std::string text_;
  size_t at_{0};
};

// "https://api.example.com:443/v1" to "api.example.com"
inline std::string url_host(const std::string &url) {
  const size_t scheme = url.find("://");
  const size_t from = scheme == std::string::npos ? 0 : scheme + 3;
  size_t end = url.find_first_of(":/?#", from);
  if (end == std::string::npos)
    end = url.size();
  std::string host = url.substr(from, end - from);
  for (char &c : host)
    if (c >= 'A' && c <= 'Z')
      c = (char) (c - 'A' + 'a');
  return host;
}

// A Game Day read's host accounting; displays use display_source.
inline Source url_source(const std::string &url) {
  if (is_mlb_url(url))
    return Source::MLB_STATS;
  if (is_ht_url(url))
    return Source::HOCKEYTECH;
  return Source::ESPN;
}

// Never read, or its wait since the last start passed.
inline bool app_due(uint32_t now, uint32_t last_ms, uint32_t wait_ms) {
  return last_ms == 0 || now - last_ms >= wait_ms;
}

// How long each display's reads take, as BoxTimes does.
struct AppTimes {
  static constexpr uint32_t kFirstMs = 5000, kMarginMs = 1000, kMaxMs = 60000;
  uint16_t ms[kDisplayCount]{};
  uint16_t skipped{0};
  uint32_t expect(Display d) const {
    const uint16_t m = this->ms[(int) d];
    return m != 0 ? m + kMarginMs : kFirstMs;
  }
  void skip(Display d) { this->skipped |= (uint16_t) (1u << (int) d); }
  void started(Display d) { this->skipped &= (uint16_t) ~(1u << (int) d); }
  // Failures slower than expected count too.
  void took(Display d, uint32_t took_ms, bool ok) {
    const uint16_t t = (uint16_t) std::min(took_ms, kMaxMs);
    if (ok || t > this->expect(d))
      this->ms[(int) d] = t;
  }
  // Skipped kinds shrink so they aren't starved.
  void cycle() {
    for (int k = 0; k < kDisplayCount; k++)
      if ((this->skipped >> k) & 1)
        this->ms[k] -= this->ms[k] / 8;
    this->skipped = 0;
  }
};

// ---- A display ------------------------------------------------------------------

enum class AppSet : uint8_t { REFUSED = 0, SAME, CHANGED };

// How one read ended: its host's answer, if read.
struct AppResult {
  int status{0};  // HTTP status, 0 unread or no answer
  bool refused{false};  // 403 or 429
  uint32_t retry_after_ms{0};
};

// What displays need from the panel; the component sets it.
struct LandSet;

struct AppEnv {
  struct tm (*local)(int64_t epoch){nullptr};  // null reads UTC
  uint8_t tz{0};  // index into kTimezones
  std::string version;  // the firmware's, "2026.11.2"
  uint32_t (*ms)(){nullptr};  // millis(), for animations; null is 0
  const LandSet *land{nullptr};  // the map landmarks, main loop only
  bool still{false};  // night hours or Off or dim: no motion
  uint32_t espn_wait_ms{0};  // Game Day's ESPN wait left; 0 none
};

inline AppEnv &app_env() {
  static AppEnv e;
  return e;
}

inline uint32_t app_ms() { return app_env().ms != nullptr ? app_env().ms() : 0; }

// US and UK zones: miles, mph and feet.
inline bool tz_miles(int tz) {
  if (tz < 0 || (size_t) tz >= kTimezoneCount)
    return false;
  return strncmp(kTimezones[tz].name, "US ", 3) == 0 || strncmp(kTimezones[tz].name, "UK ", 3) == 0;
}

// US zones alone: Fahrenheit.
inline bool tz_fahrenheit(int tz) {
  return tz >= 0 && (size_t) tz < kTimezoneCount && strncmp(kTimezones[tz].name, "US ", 3) == 0;
}

// Panel-local time; UTC until the component sets it.
inline struct tm app_local(int64_t epoch) {
  if (app_env().local != nullptr)
    return app_env().local(epoch);
  const time_t t = (time_t) epoch;
  struct tm out {};
  gmtime_r(&t, &out);
  return out;
}

// A celebration a display asks to play once.
struct AppCue {
  AnimArgs args;
  std::string say, score;  // the caption's lines; say holds '|' choices
  uint32_t color{0}, other{0};  // racing's cars; 0 the scene's own
};

// What decides whether a display's cue plays now.
struct CueGate {
  bool main{false};        // it fills the main area
  bool dim{false};         // Off or dim
  bool area2_live{false};  // the second area shows a live game
  bool busy{false};        // a scene or splash is up
};
// All must hold, else the cue is dropped.
inline bool app_cue_ok(const CueGate &g) { return g.main && !g.dim && !g.area2_live && !g.busy; }

// Main loop only, except parse (the fetch task).
class App {
 public:
  virtual ~App() = default;
  virtual Display id() const = 0;
  // Hosts its reads go to, nullptr-ended.
  virtual const char *const *hosts() const = 0;

  // A fixed-size blob, loaded before setup; none by default.
  virtual void *prefs() { return nullptr; }
  virtual size_t prefs_size() const { return 0; }
  virtual void setup() {}

  // Its own set keys, nullptr-ended, taken after kSetKeys.
  virtual const char *const *set_keys() const { return nullptr; }
  // CHANGED saves prefs and drops a read in flight.
  virtual AppSet set(const std::string & /*key*/, const std::string & /*value*/) { return AppSet::REFUSED; }
  // A key whose value is never logged.
  virtual bool secret(const std::string & /*key*/) const { return false; }
  // Its object in the state document, under display_key.
  virtual void state(JsonObject /*out*/, int64_t /*now*/) const {}

  // On screen in some area now, or not.
  virtual void shown(bool /*on*/) {}
  // Keeps it up through night hours and Off or dim.
  virtual bool busy(int64_t /*now*/) const { return false; }
  // Off or dim alone; busy unless overridden.
  virtual bool lit(int64_t now) const { return this->busy(now); }
  // Rotate displays skips one with nothing to show.
  virtual AppContent content(int64_t /*now*/) const { return AppContent::READY; }

  // From one read's start to the next; 0 is now.
  virtual uint32_t poll_ms(int64_t now) const = 0;
  // Picked, but the night clock shows: 0 never reads.
  virtual uint32_t night_poll_ms(int64_t /*now*/) const { return 0; }
  // Neither on screen nor behind the clock: 0 never reads.
  virtual uint32_t idle_poll_ms(int64_t /*now*/) const { return 0; }
  // A home it keeps for others; false for none.
  virtual bool home(int32_t & /*lat_e4*/, int32_t & /*lon_e4*/, std::string * /*place*/) const { return false; }
  // A warning for every display's ticker; "" for none.
  virtual std::string ticker_warning(int64_t /*now*/, uint32_t & /*color*/) const { return ""; }
  // The next read; false for none now.
  virtual bool request(int64_t now, AppRequest &out) = 0;
  // Fetch task: into its own result, in PSRAM.
  virtual bool parse(AppStream & /*in*/, int64_t /*now*/) { return false; }
  // Fetch task: a filter for one document; false streams it.
  virtual bool filter(JsonDocument & /*f*/) { return false; }
  // Fetch task: that document, in place of parse.
  virtual bool parse_doc(JsonObjectConst /*root*/, int64_t /*now*/) { return false; }
  // Once per read, before apply; status 0 unread.
  virtual void ended(const AppResult & /*r*/) {}
  // True: it backs off each host itself.
  virtual bool own_backoff() const { return false; }
  // True: every read is ESPN's, so waits with Game Day.
  virtual bool reads_espn() const { return false; }
  // After a read under the current settings.
  virtual void apply(bool ok, int64_t now) = 0;
  // A read dropped by a settings change instead.
  virtual void dropped() {}
  // Takes Game Day's read of league's header as its own.
  virtual bool share(League /*league*/) { return false; }
  // Refused is 403 or 429; true reads another host now.
  virtual bool failed(bool /*refused*/) { return false; }
  // A w by h area's frame.
  virtual void frame(int w, int h, int64_t now, AppFrame &out) const = 0;
  // Redraws this often on its own; 0 after reads only.
  virtual uint32_t redraw_ms() const { return 0; }
  // Its boxed photo failed, its stand-in too.
  virtual void photo_failed(int64_t /*now*/) {}
  // The sky at home now, if it knows; false for none.
  virtual bool sky(int64_t /*now*/, SkyNow & /*out*/) const { return false; }
  // After apply: a celebration to play, taken once.
  virtual bool cue(AppCue & /*out*/) { return false; }
  // The cue it took played
  virtual void cue_played(AnimKind /*k*/) {}
};

// The displays this firmware has, by Display.
struct AppSlots {
  App *app[kDisplayCount]{};
  App *get(Display d) const { return (int) d < kDisplayCount ? this->app[(int) d] : nullptr; }
  uint16_t mask() const {
    uint16_t m = kGameDayOnly;
    for (int d = 1; d < kDisplayCount; d++)
      if (this->app[d] != nullptr)
        m |= (uint16_t) (1u << d);
    return m;
  }
};

inline AppSlots &app_slots() {
  static AppSlots s;
  return s;
}

// start_app_job_'s test: now is millis(), epoch the display's clock.
inline bool app_read_due(const App &a, bool on, bool night, const HostWait &w, uint32_t espn_wait_ms,
                         uint32_t last_ms, uint32_t now, int64_t epoch) {
  if (espn_wait_ms != 0 && a.reads_espn())
    return false;
  const uint32_t every = on ? a.poll_ms(epoch) : night ? a.night_poll_ms(epoch) : a.idle_poll_ms(epoch);
  return (on || every != 0) && !w.waiting(now) && app_due(now, last_ms, every);
}

// A failed read: the host's wait, 0 for none.
inline uint32_t app_read_failed(App *a, HostWait &w, bool refused, uint32_t retry_after_ms, uint32_t rnd,
                                uint32_t now) {
  if (a != nullptr && a->own_backoff())
    return 0;
  const bool other = a != nullptr && a->failed(refused);
  const uint32_t ms = w.fail(refused, retry_after_ms, rnd, now);
  if (!other)
    return ms;
  w.end_wait();  // its backup host, without the wait
  return 0;
}

// An app's ESPN 429 starts Game Day's wait too.
inline bool app_refused_espn(const std::string &url, int status) {
  return is_throttle_status(status) && detail::espn_host(url_host(url));
}

// That refusal moves the board's sooner ESPN read too.
inline bool app_refusal_moves_board(bool board_espn, uint32_t next_ms, uint32_t now, uint32_t wait_ms) {
  return board_espn && (int32_t) (next_ms - (now + wait_ms)) < 0;
}

// Game Day's ESPN wait, as whole seconds from now.
inline int64_t app_espn_wait_until(int64_t now) {
  const uint32_t ms = app_env().espn_wait_ms;
  return ms == 0 ? 0 : now + (int64_t) ((ms + 999) / 1000);
}

// False for Game Day's slot or one taken.
inline bool app_register(AppSlots &slots, App *a) {
  if (a == nullptr || a->id() == Display::GAMEDAY || (int) a->id() >= kDisplayCount ||
      slots.app[(int) a->id()] != nullptr)
    return false;
  slots.app[(int) a->id()] = a;
  return true;
}

// The display claiming a set key; GAMEDAY for none.
inline Display app_for_key(const AppSlots &slots, const std::string &key) {
  for (int d = 1; d < kDisplayCount; d++) {
    const App *a = slots.app[d];
    for (const char *const *k = a != nullptr ? a->set_keys() : nullptr; k != nullptr && *k != nullptr; k++)
      if (key == *k)
        return (Display) d;
  }
  return Display::GAMEDAY;
}

// A set value as the log may show it.
inline const char *app_log_value(const AppSlots &slots, const std::string &key, const std::string &value) {
  const App *a = slots.get(app_for_key(slots, key));
  return a != nullptr && a->secret(key) ? "(hidden)" : value.c_str();
}

// The first home a display keeps, as degrees times 10,000.
inline bool app_home(const AppSlots &slots, int32_t &lat_e4, int32_t &lon_e4, std::string *place = nullptr) {
  for (int d = 1; d < kDisplayCount; d++)
    if (slots.app[d] != nullptr && slots.app[d]->home(lat_e4, lon_e4, place))
      return true;
  return false;
}

// One display object in the PSRAM heap, never freed.
template<class T, class... Args> T *app_new(Args &&...args) {
  const RecapHeap &h = recap_heap();
  void *p = h.alloc != nullptr ? h.alloc(sizeof(T)) : ::operator new(sizeof(T));
  return p != nullptr ? new (p) T(std::forward<Args>(args)...) : nullptr;
}

template<class T> using AppVector = std::vector<T, RecapAllocator<T>>;
using AppString = std::basic_string<char, std::char_traits<char>, RecapAllocator<char>>;

// Each display's object, created at boot (app_list.cpp).
void register_apps(AppSlots &slots);

}  // namespace espn
