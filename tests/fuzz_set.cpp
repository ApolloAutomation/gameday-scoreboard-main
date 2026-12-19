// Fuzz target: the device page's POST /gameday/set (set_request.h). The
// input is a request body as the web server hands it over, already decoded:
// key=value pairs split on '&'. Checks what apply_set_() relies on: a value
// it indexes a table with is in range whenever parse_set accepts it.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <string>
#include <vector>

#include "app_creators.h"
#include "app_markets.h"
#include "app_board.h"
#include "app_flights.h"
#include "landmarks.h"
#include "panel_text.h"
#include "players.h"
#include "set_request.h"

using namespace espn;

namespace {

constexpr size_t kFavMax = 16;  // FAV_MAX in gameday.h

void require(bool ok, const char *what, const std::string &k, const std::string &v) {
  if (ok)
    return;
  fprintf(stderr, "parse_set accepted %s=%s but %s\n", k.c_str(), v.c_str(), what);
  abort();
}

}  // namespace

// What a saved list must stay: packed, valid, no repeats.
void check_markets(const MarketList &l, const std::string &k, const std::string &v) {
  MarketBlob tidy = l.blob;
  market_tidy(tidy);
  require(memcmp(&tidy, &l.blob, sizeof tidy) == 0, "the symbol list isn't tidy", k, v);
  for (uint8_t i = 0; i < market_count(l.blob); i++)
    require(!market_spark_url(l.blob).empty() && !market_yahoo_symbol(l.blob.syms[i]).empty(),
            "a listed symbol has no Yahoo name", k, v);
}

// Creator Stats' list: packed, each slot passing its check.
void check_creators(const creators::Prefs &p, const std::string &k, const std::string &v) {
  const int n = creators::slot_count(p);
  for (int i = 0; i < creators::kSlots; i++) {
    const creators::Slot &s = p.slots[i];
    require((i < n) == (s.svc != 0), "the list has a gap", k, v);
    require(i >= n || (creators::slot_valid(s) && !creators::read_url(s).empty()), "a saved account fails its check",
            k, v);
    require(strlen(s.handle) <= creators::kHandleMax, "a handle runs past its field", k, v);
    for (int j = 0; j < i && i < n; j++)
      require(p.slots[j].svc != s.svc || strcasecmp(p.slots[j].handle, s.handle) != 0, "an account is listed twice",
              k, v);
  }
  require(p.yt_key[0] == '\0' || creators::key_ok(p.yt_key), "a saved key fails its check", k, v);
}

// POST /gameday/landmarks: checked, then painted at each size.
void fuzz_landmarks(const uint8_t *data, size_t size) {
  std::vector<uint8_t> body(data, data + size);
  LandSet set;
  if (land_check(body.data(), body.size(), set) != LandError::OK)
    return;
  static uint16_t px[128 * 120];
  static const int kSizes[3][2] = {{64, 56}, {128, 56}, {128, 120}};
  for (const int *sz : kSizes) {
    AppMap m;
    m.w = (int16_t) sz[0];
    m.h = (int16_t) sz[1];
    m.lat_e4 = set.lat_e2 * 100;
    m.lon_e4 = set.lon_e2 * 100;
    m.scale_q16 = (int32_t) (map_scale_weather(m.w, m.h) * 65536.0f);
    m.roads = 1;
    m.ring = 20;
    m.keep[0] = AppMapKeep{1, 0, 30, 8};
    Px565 p;
    p.px = px;
    p.w = p.stride = m.w;
    p.h = m.h;
    p.clip = PxBox{0, 0, m.w, m.h};
    map_paint(p, m, &set);
  }
  // The plane radar, its blips from the body's bytes
  AppMap r;
  r.w = 128;
  r.h = 56;
  r.lat_e4 = set.lat_e2 * 100;
  r.lon_e4 = set.lon_e2 * 100;
  r.scale_q16 = 65536;
  r.roads = r.radar = 1;
  r.ring = 26;
  r.inner = 13;
  snprintf(r.ring_text, sizeof r.ring_text, "250MI");
  snprintf(r.tag, sizeof r.tag, "WWWWWWWW");
  r.n_blips = (uint8_t) (size % (kAppBlips + 1));
  r.tag_of = (int8_t) (size % kAppBlips) - 1;
  for (int i = 0; i < r.n_blips; i++) {
    const uint8_t bx = data[(i * 5) % size], by = data[(i * 5 + 1) % size];
    AppBlip &o = r.blips[i];
    o.x = (int16_t) (bx % 140 - 6);
    o.y = (int16_t) (by % 70 - 7);
    o.track = (int16_t) (bx * 3 - by);
    o.ink = (uint8_t) (i % 4);
    o.flags = (uint8_t) (i % 8);
    o.number = (uint8_t) (i % 7);
  }
  Px565 p;
  p.px = px;
  p.w = p.stride = r.w;
  p.h = r.h;
  p.clip = PxBox{0, 0, r.w, r.h};
  map_paint(p, r, &set);
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size >= 2 && data[0] == 'G' && data[1] == 'L') {
    fuzz_landmarks(data, size);
    return 0;
  }
  std::string body((const char *) data, size);
  MarketList markets;
  const MarketBlob defaults = market_defaults();
  creators::CreatorsApp cr;
  cr.setup();
  creators::Prefs cp;
  std::vector<uint8_t> fav_leagues;
  uint16_t mask = 0;
  uint8_t team_league = 0;
  size_t start = 0;
  while (start <= body.size()) {
    size_t amp = body.find('&', start);
    std::string pair = body.substr(start, amp == std::string::npos ? std::string::npos : amp - start);
    start = amp == std::string::npos ? body.size() + 1 : amp + 1;
    size_t eq = pair.find('=');
    std::string k = pair.substr(0, eq);
    std::string v = eq == std::string::npos ? std::string() : pair.substr(eq + 1);
    // The log line a refused value gets.
    esphome::gameday::panel_text(k + "=" + v);
    // The Flight Tracker's keys, which apply_set_ hands to its display.
    flights::Prefs fp;
    if (flights::prefs_set(fp, k, v) != AppSet::REFUSED) {
      const flights::Home h = flights::prefs_home(fp);
      require(fp.lat_e4 == flights::kNoCoord || h.valid(), "the home is out of range", k, v);
      require(h.radius_nm > 0 && h.radius_nm <= flights::kMaxRadiusNm, "the radius is past the query's", k, v);
      require(strlen(fp.place) <= flights::kPlaceMax && strlen(fp.receiver) <= flights::kReceiverMax,
              "a name runs past its field", k, v);
    }
    // The Golf and NASCAR displays' follow keys
    {
      static BoardPrefs bp;
      static const FieldName kField[1] = {};
      const AppSet r = k == "golfunfollow" || k == "nascarunfollow" ? board_unfollow(bp, v)
                                                                     : board_follow(bp, v, kField, 1);
      if (r != AppSet::REFUSED)
        for (const FollowPick &f : bp.follow)
          require(strlen(f.name) < sizeof(f.name) && strlen(f.num) < sizeof(f.num), "a pick runs past its field", k,
                  v);
      require(board_follow_count(bp) <= kFollowMax, "more picks than fit", k, v);
    }
    SetOp op;
    if (!parse_set(k, v, op, kFavMax)) {
      // app_set_: the Stocks & Crypto keys
      if (markets_set(markets, defaults, k, v) == AppSet::CHANGED)
        check_markets(markets, k, v);
      // and Creator Stats', then its frames
      if (creators::creators_set(cp, k, v) == AppSet::CHANGED)
        check_creators(cp, k, v);
      if (cr.set(k, v) == AppSet::CHANGED) {
        check_creators(cr.saved(), k, v);
        for (int w : {64, 128, 192, 256}) {
          AppFrame f;
          cr.frame(w, 64, 1797422400, f);
        }
        AppRequest r;
        cr.shown(true);
        if (cr.request(1797422400, r)) {
          const bool google = r.url.find("googleapis.com/") != std::string::npos;
          const char *key = cr.saved().yt_key;
          const bool leak = r.url.find("key=") != std::string::npos ||
                            (google && key[0] != '\0' && r.url.find(key) != std::string::npos);
          require(r.url.rfind("https://", 0) == 0 && !leak, "a read's address is off", k, v);
        }
        cr.dropped();
      }
      continue;
    }
    switch (op.kind) {
      case SetKind::MODE:
        require(op.value >= 0 && op.value < kModeCount, "the mode is past MODE_OPTIONS", k, v);
        break;
      case SetKind::TZ:
        require(op.value >= 0 && (size_t) op.value < kTimezoneCount, "the zone is past kTimezones", k, v);
        break;
      case SetKind::ROTATE:
        require(rotate_seconds_valid(op.value), "the rotation is out of range", k, v);
        break;
      case SetKind::LOCKON:
        require(op.value >= kLockonMinMinutes && op.value <= kLockonMaxMinutes, "lock-on is out of range", k, v);
        break;
      case SetKind::RELEASE:
        require(op.value >= kReleaseMinSeconds && op.value <= kReleaseMaxSeconds, "release is out of range", k, v);
        break;
      case SetKind::PANELS:
        require(op.value >= 1 && op.value <= UINT8_MAX, "the count wraps in the byte PanelLayout takes", k, v);
        require(op.rows >= 1 && op.rows <= UINT8_MAX, "the rows wrap in the byte PanelLayout takes", k, v);
        break;
      case SetKind::WIRING:
        require(op.value >= 0 && op.value < panel_layouts::kWiringCount, "the wiring is past panel_layouts::Wiring",
                k, v);
        break;
      case SetKind::FAV_SLOT:
        require(op.slot >= 1 && op.slot <= 4, "the slot is not 1 to 4", k, v);
        require(op.team.id == 0 || known_team(op.team.league, op.team.id), "the team is unknown", k, v);
        if (op.team.id != 0)
          fav_leagues.push_back(op.team.league);
        break;
      case SetKind::TEAM:
        require(op.team.id == 0 || known_team(op.team.league, op.team.id), "the team is unknown", k, v);
        if (op.team.id != 0)
          team_league = op.team.league;
        break;
      case SetKind::FAVS:
        require(op.teams.size() <= kFavMax, "the list is longer than FAV_MAX", k, v);
        for (const auto &t : op.teams) {
          require(known_team(t.league, t.id), "a favorite is unknown", k, v);
          fav_leagues.push_back(t.league);
        }
        break;
      case SetKind::ALERTS:
        require((op.mask >> kAlertBits) == 0, "the mask names an alert past kAlertBits", k, v);
        break;
      case SetKind::LIVE:
        require((op.mask >> kLeagueCount) == 0, "the mask names a league past kLeagues", k, v);
        mask = (uint16_t) op.mask;
        break;
      case SetKind::IDLE:
        require(op.value >= 0 && op.value < kIdleCount, "the idle display is past IdleShow", k, v);
        break;
      case SetKind::IDLE_DIM:
        require(op.value >= kIdleDimMin && op.value <= kIdleDimMax, "the dim level is out of range", k, v);
        break;
      case SetKind::NIGHT_BRI:
        require(op.value >= kNightBriMin && op.value <= kNightBriMax, "the night brightness is out of range", k, v);
        break;
      case SetKind::NIGHT_START:
      case SetKind::NIGHT_END:
        require(op.value >= 0 && op.value < kDayMinutes, "the night time is past the day", k, v);
        break;
      case SetKind::BET: {
        // Slot 0 is the first empty one (bet_put).
        require(op.slot <= kBetSlots, "the bet slot is past the blob", k, v);
        require(bet_valid(op.bet), "the bet isn't one the panel can keep", k, v);
        bet_label(op.bet);
        Bet blob[kBetSlots]{};
        uint8_t at = bet_put(blob, op.slot, op.bet);
        require(at >= 1 && at <= kBetSlots && !bet_empty(blob[at - 1]), "the bet went nowhere", k, v);
        break;
      }
      case SetKind::BET_DEL:
        require(op.slot >= 1 && op.slot <= kBetSlots, "the bet slot is past the blob", k, v);
        require(v == std::to_string(op.slot), "a slot is plain decimal", k, v);
        break;
      case SetKind::PROP: {
        // Slot 0 is the first empty one (prop_put).
        require(op.slot <= kPropSlots, "the prop slot is past the blob", k, v);
        require(v.compare(0, v.find(','), std::to_string(op.slot)) == 0, "a slot is plain decimal", k, v);
        require(prop_valid(op.prop), "the prop isn't one the panel can keep", k, v);
        prop_label(op.prop);
        Prop blob[kPropSlots]{};
        const uint8_t at = prop_put(blob, op.slot, op.prop);
        require(at >= 1 && at <= kPropSlots && !prop_empty(blob[at - 1]), "the prop went nowhere", k, v);
        break;
      }
      case SetKind::PROP_DEL:
        require(op.slot >= 1 && op.slot <= kPropSlots, "the prop slot is past the blob", k, v);
        require(v == std::to_string(op.slot), "a slot is plain decimal", k, v);
        break;
      case SetKind::PLAYER: {
        const FavPlayer fp = make_player(op.team.league, op.athlete, op.team.id, op.name);
        require(player_valid(fp), "the player isn't one the panel can keep", k, v);
        require(op.name.size() <= (size_t) kPlayerNameMax, "the name is longer than the blob holds", k, v);
        // Fifteen others: it takes slot 16, a seventeenth none.
        PlayerBlob all{};
        for (uint32_t i = 1; i < (uint32_t) kPlayerSlots; i++)
          all.players[i - 1] = make_player(op.team.league, i == op.athlete ? 1000 : i, op.team.id, op.name);
        require(player_put(all.players, fp) == kPlayerSlots, "the player went nowhere", k, v);
        FavPlayer extra = fp;
        extra.athlete = op.athlete == 2000 ? 2001 : 2000;
        require(player_put(all.players, extra) == 0, "a seventeenth player found a slot", k, v);
        PlayerBlob joined{};
        player_half_put(joined, 0, player_half(all, 0));
        player_half_put(joined, 1, player_half(all, 1));
        require(memcmp(&joined, &all, sizeof(all)) == 0, "the saved halves lose a player", k, v);
        break;
      }
      case SetKind::PLAYER_DEL:
        require(op.athlete != 0 && op.team.league < kLeagueCount, "the player to drop is no player", k, v);
        break;
      case SetKind::MAIN_DISPLAY:
        require(op.value >= 0 && op.value < kDisplayCount, "the display is past Display", k, v);
        break;
      case SetKind::TURN_SHOW:
        require(op.value >= 0 && op.value < kDisplayCount && op.value < kTurnSlots, "the tick is past Display", k, v);
        require(v == std::to_string(op.value) + (op.on ? ",1" : ",0"), "a tick is plain <display>,<0|1>", k, v);
        break;
      case SetKind::TURN_SECS:
        require(op.value >= 0 && op.value < kDisplayCount && op.slot <= 3, "the time is past the saved bits", k, v);
        require(v == std::to_string(op.value) + "," + std::to_string(turn_secs((uint16_t) (op.slot << (2 * op.value)), op.value)),
                "a time is plain <display>,<15|30|60|300>", k, v);
        break;
      case SetKind::SPLIT:
        require(op.value >= 0 && op.value < kSplitCount, "the area's choice is past SplitShow", k, v);
        break;
      default:
        break;
    }
  }
  std::vector<League> live = live_leagues(mask, team_league, fav_leagues);
  for (uint8_t mode = 0; mode < kModeCount; mode++) {
    live_scan_changed(mode, live, live_leagues(0, team_league, fav_leagues));
    for (League l : scan_leagues(mode, live))
      if (league_info(l) == nullptr)
        abort();
    // Idle scores; a lone golf tour reads no league.
    for (League l : scan_leagues(mode, live_leagues(mask, team_league, fav_leagues, false), true))
      if (league_info(l) == nullptr)
        abort();
  }
  return 0;
}
