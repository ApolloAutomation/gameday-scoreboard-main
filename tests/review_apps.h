// Every display's pictures but the Flight Tracker's, from fixtures
#pragma once

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "app_creators.h"
#include "app_f1.h"
#include "app_golf.h"
#include "app_markets.h"
#include "app_nascar.h"
#include "review_map.h"

namespace espn {

namespace review_apps {

constexpr int kSizes[][2] = {{64, 64}, {128, 64}, {192, 64}, {256, 64}, {128, 128}};

inline bool still(const std::string &dir, const char *name, const Canvas &cv, int &n) {
  if (!png_save(dir + name, cv.px.data(), cv.w, cv.h, 4)) {
    fprintf(stderr, "can't write %s%s\n", dir.c_str(), name);
    return false;
  }
  printf("%s%s\n", dir.c_str(), name);
  n++;
  return true;
}

// Each frame held for its seconds
inline void cycle(const std::string &dir, const char *name, int w, int h, const std::vector<Canvas> &shots,
                  int hold_cs, int &n) {
  if (shots.empty())
    return;
  GifWriter g;
  g.w = w;
  g.h = h;
  g.scale = 4;
  for (const Canvas &c : shots)
    g.add(c.px.data(), w, hold_cs);
  if (g.save(dir + name)) {
    printf("%s%s\n", dir.c_str(), name);
    n++;
  }
}

// The read due now, answered from a fixture
inline bool serve(App &a, int64_t now, const std::function<std::string(const std::string &)> &file_for) {
  AppRequest rq;
  if (!a.request(now, rq))
    return false;
  const std::string file = file_for(rq.url);
  bool ok = false;
  if (!file.empty()) {
    const std::string body = review_map::slurp(file);
    JsonDocument filter;
    if (a.filter(filter)) {
      JsonDocument doc;
      ok = !deserializeJson(doc, body, DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(40)) &&
           a.parse_doc(doc.as<JsonObjectConst>(), now);
    } else {
      AppTextStream in(body);
      ok = a.parse(in, now);
    }
  }
  a.ended(AppResult{file.empty() ? 404 : 200, false, 0});
  a.apply(ok, now);
  return true;
}

inline void settle(App &a, int64_t now, const std::function<std::string(const std::string &)> &file_for) {
  for (int i = 0; i < 30 && serve(a, now, file_for); i++) {
  }
}

// The home Weather reads: the Flight Tracker's
inline void set_home(const char *coords) {
  AppSlots &slots = app_slots();
  App *fl = slots.app[(int) Display::FLIGHTS];
  if (fl == nullptr) {
    fl = new flights::FlightsApp();
    fl->setup();
    app_register(slots, fl);
  }
  fl->set("flyhome", coords);
}

}  // namespace review_apps

// Weather's pages but radar, each size, and their turns
inline int render_weather_views(const std::string &dir, const std::string &fixtures, const ReviewFonts &fonts) {
  using namespace review_apps;
  AppEnv &env = app_env();
  env.local = review_map::local_of;
  env.ms = review_map::ms_now;
  env.tz = 4;
  review_map::g_ms = 0;
  set_home("38.9399,-119.9772");
  wx::WeatherApp a;
  const int64_t now = 1794630600;
  a.shown(true);
  review_map::read_all(a, fixtures, now);
  // The first frame starts the pages' clock
  AppFrame start;
  a.frame(64, 64, now, start);
  static const char *const kPage[] = {"alerts", "now", "hourly", "daily", "radar", "air"};
  // The first second each page is up
  int64_t first[wx::kPages];
  for (int64_t &f : first)
    f = -1;
  for (int64_t t = now; t < now + 900; t++) {
    const int p = (int) a.page(t);
    if (first[p] < 0)
      first[p] = t;
  }
  int n = 0;
  for (const auto &sz : kSizes) {
    std::vector<Canvas> turns;
    for (int p = 0; p < wx::kPages; p++) {
      if (first[p] < 0)
        continue;
      AppFrame f;
      a.frame(sz[0], sz[1], first[p], f);
      app_frame_trim(f);
      // No radar image here: what shows while it loads
      const Canvas cv = review_map::compose(f, sz[0], sz[1], nullptr, false, fonts);
      turns.push_back(cv);
      if (p == (int) wx::Page::RADAR)
        continue;
      char name[96];
      snprintf(name, sizeof name, "/weather_%s_%dx%d.png", kPage[p], sz[0], sz[1]);
      still(dir, name, cv, n);
    }
    char name[96];
    snprintf(name, sizeof name, "/weather_turns_%dx%d.gif", sz[0], sz[1]);
    cycle(dir, name, sz[0], sz[1], turns, 250, n);
  }
  env = AppEnv{};
  return n;
}

namespace review_apps {

// One Now card's weather: code, temperature, the light and land
struct WxCase {
  const char *name;
  uint8_t code;
  float temp_c, gust_kmh;
  int8_t elev;
  uint8_t land, season;
  bool am;
};
constexpr WxCase kWxCases[] = {
    {"clear", 0, 23.0f, 10, 42, 0, 1, false},      {"partly_wind", 2, 17.0f, 50, 30, 4, 0, false},
    {"overcast", 3, 12.0f, 15, 25, 0, 2, false},   {"drizzle", 53, 10.0f, 12, 20, 3, 0, true},
    {"heavy_rain", 65, 12.0f, 25, 25, 0, 0, false}, {"storm", 95, 20.0f, 40, 20, 2, 1, false},
    {"sleet", 66, 0.5f, 15, 15, 4, 3, false},       {"snow_day", 73, -2.0f, 12, 20, 4, 3, false},
    {"snow_night", 73, -1.0f, 12, -20, 1, 3, false}, {"fog", 45, 8.0f, 5, 8, 0, 2, true},
    {"sunset_coast", 1, 22.0f, 14, 3, 3, 1, false}, {"night_city", 0, 14.0f, 6, -30, 2, 1, false},
    {"partly_night", 2, 9.0f, 8, -25, 0, 2, false}, {"mountain_day", 1, 6.0f, 10, 35, 1, 2, false},
};

// The Tahoe reads, the current weather swapped in
inline void read_case(wx::WeatherApp &a, const std::string &fx, int64_t now, const WxCase &c) {
  for (int k = 0; k < 8; k++) {
    AppRequest req;
    if (!a.request(now, req))
      break;
    const std::string &u = req.url;
    const bool om = u.find("api.open-meteo.com") != std::string::npos;
    const char *file = u.find("air-quality") != std::string::npos ? "weather_aq_tahoe.json"
                       : om                                       ? "weather_om_tahoe.json"
                       : u.find("weather.gov") != std::string::npos ? "weather_nws_outside.json"
                                                                    : "weather_rainviewer.json";
    std::string body = review_map::slurp(fx + "/" + file);
    if (om) {
      JsonDocument raw;
      deserializeJson(raw, body);
      JsonObject cur = raw["current"];
      cur["weather_code"] = c.code;
      cur["temperature_2m"] = c.temp_c;
      cur["apparent_temperature"] = c.temp_c - 2;
      cur["wind_gusts_10m"] = c.gust_kmh;
      cur["is_day"] = c.elev > 0 ? 1 : 0;
      raw["daily"]["weather_code"][0] = c.code;
      body.clear();
      serializeJson(raw, body);
    }
    JsonDocument filter, doc;
    const bool ok = a.filter(filter) &&
                    !deserializeJson(doc, body, DeserializationOption::Filter(filter),
                                     DeserializationOption::NestingLimit(40)) &&
                    a.parse_doc(doc.as<JsonObjectConst>(), now);
    AppResult r;
    r.status = ok ? 200 : 404;
    a.ended(r);
    a.apply(ok, now);
  }
}

}  // namespace review_apps

// Weather's Now card: every weather, size, motion
inline int render_weather_scenes(const std::string &dir, const std::string &fixtures, const ReviewFonts &fonts) {
  using namespace review_apps;
  AppEnv &env = app_env();
  env.local = review_map::local_of;
  env.ms = review_map::ms_now;
  env.tz = 4;
  set_home("38.9399,-119.9772");
  const int64_t now = 1794630600;
  int n = 0;
  for (const WxCase &c : kWxCases) {
    wx::WeatherApp a;
    a.shown(true);
    read_case(a, fixtures, now, c);
    AppFrame start;
    a.frame(64, 64, now, start);
    int64_t at = now;
    while (a.page(at) != wx::Page::NOW && at < now + 300)
      at++;
    for (const auto &sz : kSizes) {
      AppFrame f;
      a.frame(sz[0], sz[1], at, f);
      app_frame_trim(f);
      // The case's light and scenery over the read's
      AppSky &k = f.sky;
      k.elev = c.elev;
      k.flags = (uint8_t) ((k.flags & (kSkyStill | kSkyWx | kSkyFade)) | (c.elev > 0 ? kSkyDay : 0) |
                           (c.am ? kSkyAm : 0) | c.land << kSkyLandShift);
      k.ground = (uint8_t) ((k.ground & 3) | c.season << 6);
      k.moon = 3;
      char name[96];
      review_map::g_ms = c.code >= 95 ? 2050 : 2300;
      snprintf(name, sizeof name, "/wxscene_%s_%dx%d.png", c.name, sz[0], sz[1]);
      still(dir, name, review_map::compose(f, sz[0], sz[1], nullptr, false, fonts), n);
      // The held frame of night hours and dim
      AppFrame held = f;
      held.sky.flags |= kSkyStill;
      review_map::g_ms = 0;
      snprintf(name, sizeof name, "/wxscene_%s_%dx%d_still.png", c.name, sz[0], sz[1]);
      still(dir, name, review_map::compose(held, sz[0], sz[1], nullptr, false, fonts), n);
      if (sz[0] != 128 || sz[1] != 64)
        continue;
      std::vector<Canvas> shots;
      for (review_map::g_ms = 0; review_map::g_ms < 6000; review_map::g_ms += kSkyFrameMs)
        shots.push_back(review_map::compose(f, sz[0], sz[1], nullptr, false, fonts));
      snprintf(name, sizeof name, "/wxscene_%s_%dx%d.gif", c.name, sz[0], sz[1]);
      cycle(dir, name, sz[0], sz[1], shots, 10, n);
    }
  }
  review_map::g_ms = 0;
  env = AppEnv{};
  return n;
}

namespace review_apps {

// The Tahoe reads, each body changed by mod first
inline void read_mod(wx::WeatherApp &a, const std::string &fx, int64_t now,
                     const std::function<void(const std::string &, JsonDocument &)> &mod) {
  for (int k = 0; k < 8; k++) {
    AppRequest req;
    if (!a.request(now, req))
      break;
    const std::string &u = req.url;
    const char *file = u.find("air-quality") != std::string::npos        ? "weather_aq_tahoe.json"
                       : u.find("api.open-meteo.com") != std::string::npos ? "weather_om_tahoe.json"
                       : u.find("weather.gov") != std::string::npos        ? "weather_nws_tahoe.json"
                                                                           : "weather_rainviewer.json";
    JsonDocument raw;
    deserializeJson(raw, review_map::slurp(fx + "/" + file));
    mod(file, raw);
    std::string body;
    serializeJson(raw, body);
    JsonDocument filter, doc;
    const bool ok = a.filter(filter) &&
                    !deserializeJson(doc, body, DeserializationOption::Filter(filter),
                                     DeserializationOption::NestingLimit(40)) &&
                    a.parse_doc(doc.as<JsonObjectConst>(), now);
    AppResult r;
    r.status = ok ? 200 : 404;
    a.ended(r);
    a.apply(ok, now);
  }
}

// One page's variant: what changes, and the light
struct WxPageCase {
  const char *name;
  wx::Page page;
  const char *event;  // the alert's, or nullptr
  int aqi;            // -1 as read
  float warmer;       // degrees added to every hour and day
  int8_t elev;
  uint8_t land;
};
constexpr WxPageCase kWxPageCases[] = {
    {"alert_winter_day", wx::Page::ALERTS, "Winter Storm Warning", -1, 0, 20, 1},
    {"alert_winter_night", wx::Page::ALERTS, "Winter Storm Warning", -1, 0, -20, 0},
    {"alert_thunder", wx::Page::ALERTS, "Severe Thunderstorm Warning", -1, 0, 15, 2},
    {"alert_tornado", wx::Page::ALERTS, "Tornado Warning", -1, 0, 10, 4},
    {"alert_flood", wx::Page::ALERTS, "Flash Flood Warning", -1, 0, 25, 0},
    {"alert_heat", wx::Page::ALERTS, "Excessive Heat Warning", -1, 0, 40, 4},
    {"alert_fire", wx::Page::ALERTS, "Red Flag Warning", -1, 0, 30, 4},
    {"alert_fog", wx::Page::ALERTS, "Dense Fog Advisory", -1, 0, 5, 3},
    {"alert_wind", wx::Page::ALERTS, "High Wind Warning", -1, 0, 30, 0},
    {"alert_freeze", wx::Page::ALERTS, "Freeze Warning", -1, 0, -10, 0},
    {"alert_ice", wx::Page::ALERTS, "Ice Storm Warning", -1, 0, 12, 0},
    {"alert_two", wx::Page::ALERTS, "Severe Thunderstorm Watch", -1, 0, 15, 2},
    {"air_good", wx::Page::AIR, nullptr, 35, 0, 35, 0},
    {"air_moderate", wx::Page::AIR, nullptr, 72, 0, 35, 2},
    {"air_sensitive", wx::Page::AIR, nullptr, 128, 0, 30, 4},
    {"air_unhealthy", wx::Page::AIR, nullptr, 176, 0, 25, 2},
    {"air_very", wx::Page::AIR, nullptr, 243, 0, 20, 0},
    {"air_hazardous", wx::Page::AIR, nullptr, 388, 0, 20, 1},
    {"air_night", wx::Page::AIR, nullptr, 128, 0, -20, 2},
    {"hourly_cold", wx::Page::HOURLY, nullptr, -1, 0, 0, 0},
    {"hourly_warm", wx::Page::HOURLY, nullptr, -1, 24, 0, 0},
    {"hourly_hot", wx::Page::HOURLY, nullptr, -1, 34, 0, 0},
    {"daily_cold", wx::Page::DAILY, nullptr, -1, 0, 0, 0},
    {"daily_warm", wx::Page::DAILY, nullptr, -1, 20, 0, 0},
    {"daily_metric", wx::Page::DAILY, nullptr, -1, 8, 0, 0},
    {"now_tall_clear", wx::Page::NOW, nullptr, -1, 20, 42, 0},
};

}  // namespace review_apps

// Weather's other pages in each hazard, band and season
inline int render_weather_pages(const std::string &dir, const std::string &fixtures, const ReviewFonts &fonts) {
  using namespace review_apps;
  AppEnv &env = app_env();
  env.local = review_map::local_of;
  env.ms = review_map::ms_now;
  env.tz = 4;
  set_home("38.9399,-119.9772");
  const int64_t now = 1794630600;
  int n = 0;
  for (const WxPageCase &c : kWxPageCases) {
    // Metric by its zone; the rest in Fahrenheit
    env.tz = strcmp(c.name, "daily_metric") == 0 ? 0 : 4;
    wx::WeatherApp a;
    a.shown(true);
    read_mod(a, fixtures, now, [&c](const std::string &file, JsonDocument &d) {
      if (file == "weather_nws_tahoe.json" && c.event != nullptr)
        d["features"][0]["properties"]["event"] = c.event;
      // A second alert behind the first
      if (file == "weather_nws_tahoe.json" && strcmp(c.name, "alert_two") == 0) {
        JsonDocument next;
        next.set(d["features"][0]);
        next["id"] = "second";
        next["properties"]["id"] = "second";
        next["properties"]["event"] = "Flood Watch";
        d["features"].add(next);
      }
      if (file == "weather_aq_tahoe.json" && c.aqi >= 0) {
        d["current"]["us_aqi"] = c.aqi;
        d["current"]["us_aqi_pm2_5"] = c.aqi;
        d["current"]["pm2_5"] = c.aqi / 3;
      }
      if (file == "weather_om_tahoe.json" && c.warmer != 0) {
        for (JsonVariant v : d["hourly"]["temperature_2m"].as<JsonArray>())
          v.set(v.as<float>() + c.warmer);
        for (const char *k : {"temperature_2m_max", "temperature_2m_min"})
          for (JsonVariant v : d["daily"][k].as<JsonArray>())
            v.set(v.as<float>() + c.warmer);
        d["current"]["temperature_2m"] = d["current"]["temperature_2m"].as<float>() + c.warmer;
        d["current"]["weather_code"] = c.page == wx::Page::NOW ? 0 : d["current"]["weather_code"].as<int>();
      }
    });
    AppFrame start;
    a.frame(64, 64, now, start);
    int64_t at = now;
    while (a.page(at) != c.page && at < now + 600)
      at++;
    for (const auto &sz : kSizes) {
      AppFrame f;
      a.frame(sz[0], sz[1], at, f);
      app_frame_trim(f);
      AppSky &k = f.sky;
      if (k.w > 0 && c.elev != 0) {
        k.elev = c.elev;
        k.flags = (uint8_t) ((k.flags & (kSkyStill | kSkyWx | kSkyFade)) | (c.elev > 0 ? kSkyDay : 0) |
                             c.land << kSkyLandShift);
        k.moon = 3;
      }
      review_map::g_ms = 2050;
      char name[96];
      snprintf(name, sizeof name, "/wxpage_%s_%dx%d.png", c.name, sz[0], sz[1]);
      still(dir, name, review_map::compose(f, sz[0], sz[1], nullptr, false, fonts), n);
      if (k.w == 0 || sz[0] != 128 || sz[1] != 64 || c.page != wx::Page::ALERTS)
        continue;
      std::vector<Canvas> shots;
      for (review_map::g_ms = 0; review_map::g_ms < 6000; review_map::g_ms += kSkyFrameMs)
        shots.push_back(review_map::compose(f, sz[0], sz[1], nullptr, false, fonts));
      snprintf(name, sizeof name, "/wxpage_%s_%dx%d.gif", c.name, sz[0], sz[1]);
      cycle(dir, name, sz[0], sz[1], shots, 10, n);
    }
  }
  review_map::g_ms = 0;
  env = AppEnv{};
  return n;
}

namespace review_apps {

inline std::string f1_file(const std::string &url, const std::string &header) {
  auto has = [&url](const char *s) { return url.find(s) != std::string::npos; };
  if (has("scoreboard/header"))
    return header;
  if (has("next.json"))
    return "fixtures/jolpica_next.json";
  if (has("driverStandings"))
    return "fixtures/jolpica_driver_standings.json";
  if (has("constructorStandings"))
    return "fixtures/jolpica_constructor_standings.json";
  if (has("last/results"))
    return "fixtures/jolpica_last_results.json";
  if (has("circuits/617"))
    return "fixtures/f1_circuit_interlagos.json";
  if (has("circuits/"))
    return "fixtures/f1_circuit_vegas.json";
  if (has("athletes/"))
    return "fixtures/f1_athlete_verstappen.json";
  if (has("open-meteo"))
    return "fixtures/openmeteo_vegas.json";
  if (has("api.met.no"))
    return "fixtures/met_vegas.json";
  if (has("scoreboard?dates"))
    return "fixtures/racing_calendar_f1_2026.json";
  return "";
}

}  // namespace review_apps

// F1's cards before Las Vegas, and a live order
inline int render_f1_views(const std::string &dir, const ReviewFonts &fonts) {
  using namespace review_apps;
  AppEnv &env = app_env();
  env.local = review_map::local_of;
  env.ms = review_map::ms_now;
  env.tz = 4;
  env.version = "2026.11.2";
  review_map::g_ms = 0;
  static const char *const kScreen[] = {"live", "next", "circuit", "weather", "drivers", "constructors", "last_race"};
  int n = 0;
  {
    F1App a;
    const int64_t t0 = parse_iso8601_z("2026-11-12T04:00:00Z");
    // Nothing read yet: the display's name
    AppFrame empty;
    a.frame(128, 64, t0, empty);
    still(dir, "/f1_empty_128x64.png", review_map::compose(empty, 128, 64, nullptr, false, fonts), n);
    settle(a, t0, [](const std::string &u) { return f1_file(u, "fixtures/f1_header_vegas_pre.json"); });
    for (const auto &sz : kSizes) {
      // One round of the cards
      std::vector<Canvas> turns;
      bool seen[7] = {};
      for (int64_t t = t0; t < t0 + 300; t++) {
        const F1Screen s = a.screen(t);
        if (seen[(int) s])
          continue;
        seen[(int) s] = true;
        AppFrame f;
        a.frame(sz[0], sz[1], t, f);
        app_frame_trim(f);
        const Canvas cv = review_map::compose(f, sz[0], sz[1], nullptr, false, fonts);
        char name[96];
        snprintf(name, sizeof name, "/f1_%s_%dx%d.png", kScreen[(int) s], sz[0], sz[1]);
        still(dir, name, cv, n);
        turns.push_back(cv);
      }
      char name[96];
      snprintf(name, sizeof name, "/f1_turns_%dx%d.gif", sz[0], sz[1]);
      cycle(dir, name, sz[0], sz[1], turns, 250, n);
    }
  }
  F1App live;
  const int64_t t = parse_iso8601_z("2026-10-25T21:00:00Z");
  settle(live, t, [](const std::string &u) { return f1_file(u, "fixtures/racing_header_f1_live.json"); });
  for (const auto &sz : kSizes) {
    AppFrame f;
    live.frame(sz[0], sz[1], t, f);
    app_frame_trim(f);
    char name[96];
    snprintf(name, sizeof name, "/f1_live_%dx%d.png", sz[0], sz[1]);
    still(dir, name, review_map::compose(f, sz[0], sz[1], nullptr, false, fonts), n);
    if (f.sky.w == 0)
      continue;
    // The cars round the track, 12 s
    std::vector<Canvas> shots;
    for (review_map::g_ms = 0; review_map::g_ms < 12000; review_map::g_ms += 2 * kSkyFrameMs)
      shots.push_back(review_map::compose(f, sz[0], sz[1], nullptr, false, fonts));
    review_map::g_ms = 0;
    snprintf(name, sizeof name, "/f1_live_%dx%d.gif", sz[0], sz[1]);
    cycle(dir, name, sz[0], sz[1], shots, 20, n);
  }
  // One panel's turn at the track
  {
    AppFrame f;
    live.frame(64, 64, t + 15, f);
    app_frame_trim(f);
    still(dir, "/f1_track_64x64.png", review_map::compose(f, 64, 64, nullptr, false, fonts), n);
  }
  env = AppEnv{};
  return n;
}

namespace review_apps {

// Every read due now, answered by body
inline void settle_bodies(App &a, int64_t now, const std::function<std::string(const std::string &)> &body_for) {
  for (int i = 0; i < 30 && a.poll_ms(now) == 0; i++) {
    AppRequest rq;
    if (!a.request(now, rq))
      break;
    const std::string body = body_for(rq.url);
    bool ok = false;
    JsonDocument filter;
    if (!body.empty() && a.filter(filter)) {
      JsonDocument doc;
      ok = !deserializeJson(doc, body, DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(40)) &&
           a.parse_doc(doc.as<JsonObjectConst>(), now);
    } else if (!body.empty()) {
      AppTextStream in(body);
      ok = a.parse(in, now);
    }
    a.ended(AppResult{body.empty() ? 404 : 200, false, 0});
    a.apply(ok, now);
  }
}

// The wanted cards of the rotation, each size
inline void board_stills(const std::string &dir, const char *what, const BoardApp &a, int64_t now,
                         std::initializer_list<LbCard> want, const ReviewFonts &fonts, int &n) {
  for (LbCard c : want) {
    int64_t t = now;
    for (int s = 0; s < 120 && a.card(t) != c; s++)
      t++;
    if (a.card(t) != c)
      continue;
    for (const auto &sz : kSizes) {
      AppFrame f;
      a.frame(sz[0], sz[1], t, f);
      app_frame_trim(f);
      char name[96];
      review_map::g_ms = 0;
      snprintf(name, sizeof name, "/%s_%s_%dx%d.png", what, lb_card_key(c), sz[0], sz[1]);
      still(dir, name, review_map::compose(f, sz[0], sz[1], nullptr, false, fonts), n);
      if (f.sky.w == 0)
        continue;
      // The green's or oval's motion, a ball's cycle
      std::vector<Canvas> shots;
      for (review_map::g_ms = 0; review_map::g_ms < 12000; review_map::g_ms += 2 * kSkyFrameMs)
        shots.push_back(review_map::compose(f, sz[0], sz[1], nullptr, false, fonts));
      review_map::g_ms = 0;
      snprintf(name, sizeof name, "/%s_%s_%dx%d.gif", what, lb_card_key(c), sz[0], sz[1]);
      cycle(dir, name, sz[0], sz[1], shots, 20, n);
    }
  }
}

}  // namespace review_apps

// Golf's cards: a round, a followed golfer, next, final
inline int render_golf_views(const std::string &dir, const ReviewFonts &fonts) {
  using namespace review_apps;
  AppEnv &env = app_env();
  env.local = review_map::local_of;
  env.ms = review_map::ms_now;
  env.tz = 4;
  review_map::g_ms = 0;
  int n = 0;
  auto files = [](const char *header) {
    return [header](const std::string &u) -> std::string {
      if (u.find("scoreboard/header") != std::string::npos)
        return review_map::slurp(header);
      if (u.find("dates=2027") != std::string::npos)
        return review_map::slurp("fixtures/golf_calendar_pga_2027.json");
      if (u.find("dates=2026") != std::string::npos)
        return review_map::slurp("fixtures/golf_calendar_pga_2026.json");
      return "";
    };
  };
  {
    GolfApp a;
    a.set("golftour", "lpga");
    const int64_t t = parse_iso8601_z("2026-11-07T03:00:00Z");
    settle_bodies(a, t, files("fixtures/golf_header_lpga_live.json"));
    // Followed in 15th, outside the rows
    a.set("golffollow", "4832026");
    settle_bodies(a, t, files("fixtures/golf_header_lpga_live.json"));
    board_stills(dir, "golf", a, t, {LbCard::LIVE, LbCard::FOLLOW}, fonts, n);
  }
  {
    GolfApp a;
    const int64_t t = parse_iso8601_z("2026-11-10T15:00:00Z");
    settle_bodies(a, t, files("fixtures/golf_header_champions_pre.json"));
    board_stills(dir, "golf", a, t, {LbCard::NEXT}, fonts, n);
  }
  {
    GolfApp a;
    const int64_t t = parse_iso8601_z("2026-10-12T02:00:00Z");
    settle_bodies(a, t, files("fixtures/golf_header_kft_final.json"));
    board_stills(dir, "golf", a, t, {LbCard::FINAL}, fonts, n);
  }
  env = AppEnv{};
  return n;
}

// NASCAR's cards: a race on, a followed driver, next, final
inline int render_nascar_views(const std::string &dir, const ReviewFonts &fonts) {
  using namespace review_apps;
  AppEnv &env = app_env();
  env.local = review_map::local_of;
  env.ms = review_map::ms_now;
  env.tz = 4;
  review_map::g_ms = 0;
  int n = 0;
  const std::string fin = review_map::slurp("fixtures/racing_header_nascar_final.json");
  const std::string cal = review_map::slurp("fixtures/racing_calendar_nascar_2026.json");
  // The Martinsville final as if lap 143 were running
  std::string live;
  {
    JsonDocument doc;
    deserializeJson(doc, fin);
    JsonObject ev = doc["sports"][0]["leagues"][0]["events"][0];
    ev["fullStatus"]["period"] = 143;
    JsonObject type = ev["fullStatus"]["type"];
    type["name"] = "STATUS_IN_PROGRESS";
    type["state"] = "in";
    type["completed"] = false;
    type["shortDetail"] = "Lap 143";
    for (JsonObject c : ev["competitors"].as<JsonArray>())
      c["winner"] = false;
    serializeJson(doc, live);
  }
  auto bodies = [&cal](const std::string &header) {
    return [header, &cal](const std::string &u) -> std::string {
      if (u.find("scoreboard/header") != std::string::npos)
        return header;
      return u.find("dates=") != std::string::npos ? cal : "";
    };
  };
  {
    NascarApp a;
    const int64_t t = parse_iso8601_z("2026-11-01T21:00:00Z");
    settle_bodies(a, t, bodies(live));
    // Followed in 22nd, two laps down
    a.set("nascarfollow", "4511");
    settle_bodies(a, t, bodies(live));
    board_stills(dir, "nascar", a, t, {LbCard::LIVE, LbCard::FOLLOW}, fonts, n);
  }
  {
    // Under caution, as NASCAR's own feed says
    NascarApp a;
    const int64_t t = parse_iso8601_z("2026-11-01T21:00:00Z");
    const std::string head = "{\"lap_number\":143,\"elapsed_time\":5400,\"flag_state\":2,\"race_id\":5632,"
                             "\"laps_in_race\":500,\"laps_to_go\":357,\"vehicles\":[";
    auto with_feed = [&](const std::string &u) -> std::string {
      return u.find("cf.nascar.com") != std::string::npos ? head : bodies(live)(u);
    };
    settle_bodies(a, t, with_feed);
    a.set("nascarfollow", "4511");
    settle_bodies(a, t, with_feed);
    board_stills(dir, "nascar_caution", a, t, {LbCard::LIVE, LbCard::FOLLOW}, fonts, n);
  }
  {
    NascarApp a;
    const int64_t t = parse_iso8601_z("2026-11-08T19:30:00Z");
    settle_bodies(a, t, bodies(review_map::slurp("fixtures/racing_header_nascar_pre.json")));
    board_stills(dir, "nascar", a, t, {LbCard::NEXT}, fonts, n);
  }
  {
    NascarApp a;
    const int64_t t = parse_iso8601_z("2026-11-02T03:00:00Z");
    settle_bodies(a, t, bodies(fin));
    board_stills(dir, "nascar", a, t, {LbCard::FINAL}, fonts, n);
  }
  env = AppEnv{};
  return n;
}

// Stocks & Crypto's rows and charts, logos never loaded
inline int render_market_views(const std::string &dir, const ReviewFonts &fonts) {
  using namespace review_apps;
  AppEnv &env = app_env();
  env.local = review_map::local_of;
  env.ms = review_map::ms_now;
  env.tz = 4;
  review_map::g_ms = 0;
  // The fixtures' reading time, 2026-11-12 04:07:19 UTC
  const int64_t now = 1794456439;
  MarketsApp a;
  a.setup();
  for (const char *s : {"^GSPC", "BRK.B", "DOGE", "SHIB"})
    a.set("mkt", std::string("0,") + s);
  settle(a, now, [](const std::string &u) {
    return u.find("finance.yahoo.com") != std::string::npos ? "fixtures/markets_yahoo_spark.json" : "";
  });
  const int64_t tick = now / kMarketCardSeconds;
  int n = 0;
  for (const auto &sz : kSizes) {
    std::vector<Canvas> turns;
    for (int k = 0; k < kMarketSlots; k++) {
      // One panel shows price, then percent
      for (int half = 0; half < (sz[0] < 128 ? 2 : 1); half++) {
        const int64_t t = (tick - tick % kMarketSlots + k) * kMarketCardSeconds + 1 + half * kMarketAltSeconds;
        AppFrame f;
        a.frame(sz[0], sz[1], t, f);
        app_frame_trim(f);
        const Canvas cv = review_map::compose(f, sz[0], sz[1], nullptr, false, fonts);
        turns.push_back(cv);
        if (k >= 3)
          continue;
        char name[96];
        snprintf(name, sizeof name, "/markets_%d%s_%dx%d.png", k, half ? "_pct" : "", sz[0], sz[1]);
        still(dir, name, cv, n);
      }
    }
    char name[96];
    snprintf(name, sizeof name, "/markets_turns_%dx%d.gif", sz[0], sz[1]);
    cycle(dir, name, sz[0], sz[1], turns, sz[0] < 128 ? 200 : 250, n);
  }
  env = AppEnv{};
  return n;
}

// Creator Stats: each account's card and the rows, each size
inline int render_creator_views(const std::string &dir, const ReviewFonts &fonts) {
  using namespace review_apps;
  AppEnv &env = app_env();
  env.local = review_map::local_of;
  env.ms = review_map::ms_now;
  env.tz = 4;
  review_map::g_ms = 0;
  const int64_t now = 1797422400;
  creators::CreatorsApp a;
  a.setup();
  for (const char *v : {"0,yt,@examplechannel", "0,bs,example", "0,md,example@mastodon.example",
                        "0,gh,example-org/example-repo"})
    a.set("cr", v);
  a.set("crytkey", "AIza" + std::string(35, 'r'));
  a.shown(true);
  auto file_for = [](const std::string &u) -> std::string {
    if (u.find("youtube") != std::string::npos)
      return "fixtures/creators_youtube_channel.json";
    if (u.find("bsky") != std::string::npos)
      return "fixtures/creators_bluesky_profile.json";
    if (u.find("/repos/") != std::string::npos)
      return "fixtures/creators_github_repo.json";
    return "fixtures/creators_mastodon_lookup.json";
  };
  settle(a, now, file_for);
  const int64_t tick = now / creators::CreatorsApp::kCardS;
  int n = 0;
  for (const auto &sz : kSizes) {
    std::vector<Canvas> turns;
    for (int k = 0; k < 4; k++)
      for (int half = 0; half < 2; half++) {
        const int64_t t = (tick - tick % 4 + k) * creators::CreatorsApp::kCardS + half * creators::CreatorsApp::kAltS;
        AppFrame f;
        a.frame(sz[0], sz[1], t, f);
        app_frame_trim(f);
        const Canvas cv = review_map::compose(f, sz[0], sz[1], nullptr, false, fonts);
        turns.push_back(cv);
        char name[96];
        snprintf(name, sizeof name, "/creators_%d%s_%dx%d.png", k, half ? "_alt" : "", sz[0], sz[1]);
        still(dir, name, cv, n);
      }
    char name[96];
    snprintf(name, sizeof name, "/creators_turns_%dx%d.gif", sz[0], sz[1]);
    cycle(dir, name, sz[0], sz[1], turns, 400, n);
  }
  // A key YouTube won't take, as the card says it
  creators::CreatorsApp b;
  b.setup();
  b.set("cr", "0,yt,@examplechannel");
  b.set("crytkey", "AIza" + std::string(35, 'r'));
  b.shown(true);
  settle(b, now, [](const std::string &) -> std::string { return "fixtures/creators_youtube_badkey.json"; });
  for (const auto &sz : kSizes) {
    AppFrame f;
    b.frame(sz[0], sz[1], now, f);
    app_frame_trim(f);
    char name[96];
    snprintf(name, sizeof name, "/creators_badkey_%dx%d.png", sz[0], sz[1]);
    still(dir, name, review_map::compose(f, sz[0], sz[1], nullptr, false, fonts), n);
  }
  env = AppEnv{};
  return n;
}

}  // namespace espn
