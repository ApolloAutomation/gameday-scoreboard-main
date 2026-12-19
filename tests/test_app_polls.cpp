// Display reads as start_app_job_ and apply_app_job_ run them.
#include <ArduinoJson.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "app_creators.h"
#include "app_f1.h"
#include "app_golf.h"
#include "app_nascar.h"
#include "app_flights.h"
#include "app_markets.h"
#include "app_weather.h"

namespace {

int checks = 0;
int failures = 0;

#define QCHECK(cond, ...)                         \
  do {                                            \
    checks++;                                     \
    if (!(cond)) {                                \
      failures++;                                 \
      printf("FAIL %s:%d: ", __FILE__, __LINE__); \
      printf(__VA_ARGS__);                        \
      printf("\n");                               \
    }                                             \
  } while (0)

std::string slurp(const std::string &path) {
  std::ifstream f(path, std::ios::binary);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}

bool has(const std::string &s, const char *p) { return s.find(p) != std::string::npos; }

uint32_t g_ms = 0;
uint32_t ms_now() { return g_ms; }
struct tm local_of(int64_t t) {
  const time_t x = (time_t) (t - 8 * 3600);
  struct tm out {};
  gmtime_r(&x, &out);
  return out;
}

struct Answer {
  int status{200};
  std::string body;
  uint32_t took_ms{700};
};
using Net = std::function<Answer(const espn::AppRequest &, int64_t)>;

Answer fail(int status, uint32_t took_ms = 300) {
  Answer a;
  a.status = status;
  a.took_ms = took_ms;
  return a;
}
Answer file(const char *name) {
  Answer a;
  a.body = slurp(std::string("fixtures/") + name);
  return a;
}

const uint32_t kMinute = 60, kHour = 3600;

// millis() wraps an hour in; epoch seconds lag 400 ms.
struct Run {
  espn::App *a{nullptr};
  bool on{true};
  int64_t epoch0{0};
  uint32_t ms0{0xFFFFFFFFu - kHour * 1000 + 1};
  // The clock stepped by SNTP after this many seconds
  uint32_t step_at{0};
  int64_t step_s{0};
  // Every read's start, in seconds since ms0, by host
  std::map<std::string, std::vector<uint32_t>> reads;
  std::map<std::string, bool> host_failed;  // every answer a failure
  std::vector<uint32_t> all;
  uint32_t last_ms{0};
  // Rotate displays: reading window s of every lap s
  uint32_t lap{0}, window{0};
  espn::HostWait wait;
  uint32_t rnd{12345};

  uint32_t elapsed_s() const { return (g_ms - this->ms0) / 1000; }
  int64_t epoch() const {
    const int64_t t = this->epoch0 + (int64_t) ((g_ms - this->ms0 + 400) / 1000);
    return this->step_at != 0 && this->elapsed_s() >= this->step_at ? t + this->step_s : t;
  }

  // As start_app_job_ and apply_app_job_, in 100 ms loop passes.
  void go(uint32_t seconds, const Net &net) {
    g_ms = this->ms0;
    const uint32_t end = this->ms0 + seconds * 1000;
    int64_t drawn = 0;
    while ((int32_t) (end - g_ms) > 0) {
      const int64_t tnow = this->epoch();
      if (this->lap != 0 && (this->elapsed_s() % this->lap < this->window) != this->on) {
        this->on = !this->on;
        this->a->shown(this->on);
      }
      if (this->on && tnow != drawn) {
        espn::AppFrame fr;
        this->a->frame(128, 64, tnow, fr);
        drawn = tnow;
      }
      espn::AppRequest req;
      if (!espn::app_read_due(*this->a, this->on, false, this->wait, 0, this->last_ms, g_ms, tnow) ||
          !this->a->request(tnow, req)) {
        g_ms += 100;
        continue;
      }
      this->last_ms = g_ms | 1;
      const std::string host = espn::url_host(req.url);
      this->reads[host].push_back(this->elapsed_s());
      this->all.push_back(this->elapsed_s());
      const Answer ans = net(req, tnow);
      bool ok = false;
      // open_ hands these bodies on too
      if (ans.status == 200 || (req.errors && ans.status >= 400 && ans.status <= 404)) {
        JsonDocument filter;
        if (this->a->filter(filter)) {
          JsonDocument doc;
          ok = !deserializeJson(doc, ans.body, DeserializationOption::Filter(filter),
                                DeserializationOption::NestingLimit(40)) &&
               this->a->parse_doc(doc.as<JsonObjectConst>(), tnow);
        } else {
          espn::AppTextStream in(ans.body);
          ok = this->a->parse(in, tnow);
        }
      }
      auto known = this->host_failed.find(host);
      const bool failed = ans.status != 200 && ans.status != 404;
      this->host_failed[host] = (known == this->host_failed.end() || known->second) && failed;
      g_ms += ans.took_ms;
      const bool refused = espn::is_throttle_status(ans.status);
      this->a->ended(espn::AppResult{ans.status, refused, 0});
      if (ok) {
        this->wait.clear();
      } else {
        this->rnd = this->rnd * 1664525u + 1013904223u;
        espn::app_read_failed(this->a, this->wait, refused, 0, this->rnd, g_ms);
      }
      this->a->apply(ok, tnow);
    }
  }

  static size_t most_in(const std::vector<uint32_t> &t, uint32_t window) {
    size_t most = 0;
    for (size_t i = 0, j = 0; i < t.size(); i++) {
      while (t[i] - t[j] >= window)
        j++;
      most = std::max(most, i - j + 1);
    }
    return most;
  }
  // Reads of host from..to seconds in.
  size_t count(const char *host, uint32_t from, uint32_t to) const {
    auto it = this->reads.find(host);
    if (it == this->reads.end())
      return 0;
    return (size_t) std::count_if(it->second.begin(), it->second.end(),
                                  [&](uint32_t t) { return t >= from && t < to; });
  }

  // No storm, no stall, failing hosts under fail_per_h.
  void check(const char *name, uint32_t seconds, double fail_per_h) const {
    QCHECK(!this->all.empty(), "%s: no reads at all", name);
    uint32_t prev = 0, gap = 0;
    for (uint32_t t : this->all) {
      gap = std::max(gap, t - prev);
      prev = t;
    }
    gap = std::max(gap, seconds - prev);
    QCHECK(gap <= kHour + kMinute, "%s: no read for %u s", name, (unsigned) gap);
    for (const auto &kv : this->reads) {
      const size_t minute = most_in(kv.second, kMinute);
      QCHECK(minute <= 6, "%s: %s read %zu times in a minute", name, kv.first.c_str(), minute);
      const size_t hour = most_in(kv.second, kHour);
      QCHECK(hour <= 200, "%s: %s read %zu times in an hour", name, kv.first.c_str(), hour);
      auto f = this->host_failed.find(kv.first);
      if (f != this->host_failed.end() && f->second)
        QCHECK(hour <= fail_per_h, "%s: %s failed %zu times in an hour", name, kv.first.c_str(), hour);
    }
  }
};

// Each case: 3 h, millis() wrapping an hour in.
const uint32_t kRun = 3 * kHour;

void test_weather() {
  const int64_t kNow = 1794630600;
  Net good = [](const espn::AppRequest &r, int64_t) {
    if (has(r.url, "air-quality"))
      return file("weather_aq_tahoe.json");
    if (has(r.url, "api.open-meteo.com"))
      return file("weather_om_tahoe.json");
    if (has(r.url, "api.met.no"))
      return file("met_vegas.json");
    if (has(r.url, "weather.gov"))
      return file("weather_nws_tahoe.json");
    return file("weather_rainviewer.json");
  };
  struct Case {
    const char *name;
    bool on;
    double fail_per_h;
    Net net;
  };
  const Case cases[] = {
      {"Weather, every host answers", true, 0, good},
      {"Weather, Open-Meteo's forecast 500s", true, 15,
       [&](const espn::AppRequest &r, int64_t n) {
         return has(r.url, "api.open-meteo.com/v1/forecast") ? fail(500) : good(r, n);
       }},
      {"Weather, the forecast refused by both", true, 15,
       [&](const espn::AppRequest &r, int64_t n) {
         return has(r.url, "api.open-meteo.com/v1/forecast") || has(r.url, "met.no") ? fail(429) : good(r, n);
       }},
      {"Weather, nothing answers", true, 15, [](const espn::AppRequest &, int64_t) { return fail(0, 10000); }},
      {"Weather, junk from every host", true, 15,
       [](const espn::AppRequest &, int64_t) {
         Answer a;
         a.body = "{\"hello\":1}";
         return a;
       }},
      {"Weather off screen, warnings on", false, 0, good},
      {"Weather off screen, the NWS 503s", false, 15,
       [&](const espn::AppRequest &r, int64_t n) { return has(r.url, "weather.gov") ? fail(503) : good(r, n); }},
  };
  for (const Case &c : cases) {
    wx::WeatherApp w;
    w.set("wxticker", c.on ? "0" : "1");
    w.shown(c.on);
    Run run;
    run.a = &w;
    run.on = c.on;
    run.epoch0 = kNow;
    run.go(kRun, c.net);
    run.check(c.name, kRun, c.fail_per_h);
  }

  // Back after an hour of nothing: the forecast comes back.
  wx::WeatherApp w;
  w.shown(true);
  Run run;
  run.a = &w;
  run.epoch0 = kNow;
  run.go(kRun, [&](const espn::AppRequest &r, int64_t n) {
    return run.elapsed_s() < kHour ? fail(0, 10000) : good(r, n);
  });
  run.check("Weather, back after an hour", kRun, 1e9);
  // From MET at first: Open-Meteo waits out its own backoff.
  const size_t back = run.count("api.open-meteo.com", kHour, kHour + 15 * kMinute) +
                      run.count("api.met.no", kHour, kHour + 15 * kMinute);
  QCHECK(back >= 1, "Weather: no forecast read once back");
  QCHECK(run.count("api.open-meteo.com", 2 * kHour, kRun) >= 5, "Weather: forecast %zu reads in the last hour",
         run.count("api.open-meteo.com", 2 * kHour, kRun));

  // The clock stepped back, then forward, by an hour.
  for (int64_t step : {-3600, 3600}) {
    wx::WeatherApp w2;
    w2.shown(true);
    Run r2;
    r2.a = &w2;
    r2.epoch0 = kNow;
    r2.step_at = 90 * kMinute;
    r2.step_s = step;
    r2.go(kRun, good);
    r2.check(step < 0 ? "Weather, clock back an hour" : "Weather, clock on an hour", kRun, 0);
  }
}

void test_creators() {
  const int64_t kNow = 1797422400;
  Net good = [](const espn::AppRequest &r, int64_t) {
    if (has(r.url, "youtube"))
      return file("creators_youtube_channel.json");
    if (has(r.url, "bsky"))
      return file("creators_bluesky_profile.json");
    if (has(r.url, "/repos/"))
      return file("creators_github_repo.json");
    if (has(r.url, "github"))
      return file("creators_github_user.json");
    return file("creators_mastodon_lookup.json");
  };
  struct Case {
    const char *name;
    bool on;
    double fail_per_h;
    Net net;
  };
  const Case cases[] = {
      {"Creator Stats, every host answers", true, 0, good},
      {"Creator Stats, nothing answers", true, 15, [](const espn::AppRequest &, int64_t) { return fail(0, 20000); }},
      {"Creator Stats, every host 500s", true, 15, [](const espn::AppRequest &, int64_t) { return fail(500); }},
      {"Creator Stats, refused everywhere", true, 15, [](const espn::AppRequest &, int64_t) { return fail(429); }},
      {"Creator Stats, YouTube's quota used up", true, 15,
       [&](const espn::AppRequest &r, int64_t n) {
         Answer a = file("creators_youtube_quota.json");
         a.status = 403;
         return has(r.url, "youtube") ? a : good(r, n);
       }},
      {"Creator Stats, junk", true, 15,
       [](const espn::AppRequest &, int64_t) {
         Answer a;
         a.body = "{\"hello\":1}";
         return a;
       }},
  };
  for (const Case &c : cases) {
    creators::CreatorsApp a;
    a.setup();
    for (const char *v : {"0,yt,@apolloautomation", "0,bs,example", "0,md,example@mastodon.example", "0,gh,example-user",
                          "0,gh,example-org/example-repo", "0,yt,UCaaaaaaaaaaaaaaaaaaaaaa"})
      a.set("cr", v);
    a.set("crytkey", "AIza" + std::string(35, 'p'));
    a.shown(c.on);
    Run run;
    run.a = &a;
    run.on = c.on;
    run.epoch0 = kNow;
    run.go(kRun, c.net);
    run.check(c.name, kRun, c.fail_per_h);
    QCHECK(run.most_in(run.reads["api.github.com"], kHour) <= 7, "%s: GitHub %zu an hour", c.name,
           run.most_in(run.reads["api.github.com"], kHour));
  }
}

std::string fr24_at(const std::string &json, int64_t shift) {
  JsonDocument d;
  deserializeJson(d, json);
  for (JsonPair kv : d.as<JsonObject>())
    if (kv.value().is<JsonArray>())
      kv.value()[10] = kv.value()[10].as<int64_t>() + shift;
  std::string out;
  serializeJson(d, out);
  return out;
}

void test_flights() {
  const int64_t kNow = 1794457500;
  const std::string fr24 = slurp("fixtures/flights_fr24_nyc.json");
  Net good = [&](const espn::AppRequest &r, int64_t n) {
    Answer a;
    if (has(r.url, "flightradar24"))
      a.body = fr24_at(fr24, n - kNow);
    else if (has(r.url, "adsb.fi"))
      a = file("flights_adsbfi_jfk.json");
    else if (has(r.url, "adsb.lol"))
      a = file("flights_adsblol_jfk.json");
    else if (has(r.url, "adsb.im"))
      a.body = "[]";
    else if (has(r.url, "adsbdb"))
      a.status = 404;
    else
      a.body = "{\"photos\":[]}";
    return a;
  };
  struct Case {
    const char *name;
    double fail_per_h;
    Net net;
  };
  const Case cases[] = {
      {"Flight Tracker, every host answers", 0, good},
      {"Flight Tracker, Flightradar24 refuses", 15,
       [&](const espn::AppRequest &r, int64_t n) { return has(r.url, "flightradar24") ? fail(403) : good(r, n); }},
      {"Flight Tracker, Flightradar24 and adsb.im refuse", 15,
       [&](const espn::AppRequest &r, int64_t n) {
         return has(r.url, "flightradar24") || has(r.url, "adsb.im") ? fail(403) : good(r, n);
       }},
      {"Flight Tracker, Flightradar24 and adsb.fi time out", 15,
       [&](const espn::AppRequest &r, int64_t n) {
         return has(r.url, "flightradar24") || has(r.url, "adsb.fi") ? fail(0, 10000) : good(r, n);
       }},
      {"Flight Tracker, nothing answers", 15, [](const espn::AppRequest &, int64_t) { return fail(0, 10000); }},
  };
  for (const Case &c : cases) {
    flights::FlightsApp f;
    f.setup();
    f.set("flyhome", "40.71,-74.01");
    f.shown(true);
    Run run;
    run.a = &f;
    run.epoch0 = kNow;
    run.go(kRun, c.net);
    run.check(c.name, kRun, c.fail_per_h);
  }

  flights::FlightsApp f;
  f.setup();
  f.set("flyhome", "40.71,-74.01");
  f.shown(true);
  Run run;
  run.a = &f;
  run.epoch0 = kNow;
  run.go(kRun, [&](const espn::AppRequest &r, int64_t n) {
    return run.elapsed_s() < kHour ? fail(0, 10000) : good(r, n);
  });
  run.check("Flight Tracker, back after an hour", kRun, 1e9);
  QCHECK(run.count("data-cloud.flightradar24.com", kHour, kHour + 15 * kMinute) >= 1,
         "Flight Tracker: no Flightradar24 read once back");
  QCHECK(run.count("data-cloud.flightradar24.com", 2 * kHour, kRun) >= 150,
         "Flight Tracker: %zu Flightradar24 reads in the last hour",
         run.count("data-cloud.flightradar24.com", 2 * kHour, kRun));

  for (int64_t step : {-3600, 3600}) {
    flights::FlightsApp f2;
    f2.setup();
    f2.set("flyhome", "40.71,-74.01");
    f2.shown(true);
    Run r2;
    r2.a = &f2;
    r2.epoch0 = kNow;
    r2.step_at = 90 * kMinute;
    r2.step_s = step;
    r2.go(kRun, good);
    r2.check(step < 0 ? "Flight Tracker, clock back an hour" : "Flight Tracker, clock on an hour", kRun, 0);
    QCHECK(r2.count("data-cloud.flightradar24.com", 2 * kHour, kRun) >= 150,
           "Flight Tracker, clock stepped %lld s: %zu reads in the last hour", (long long) step,
           r2.count("data-cloud.flightradar24.com", 2 * kHour, kRun));
  }
}

void test_markets() {
  const int64_t kNow = 1794456439;
  Net good = [](const espn::AppRequest &r, int64_t) {
    if (has(r.url, "yahoo"))
      return file("markets_yahoo_spark.json");
    if (has(r.url, "kraken"))
      return file("markets_kraken_ticker.json");
    return file("markets_nasdaq_watchlist.json");
  };
  struct Case {
    const char *name;
    double fail_per_h;
    Net net;
  };
  const Case cases[] = {
      {"Stocks & Crypto, Yahoo answers", 0, good},
      {"Stocks & Crypto, Yahoo refuses", 15,
       [&](const espn::AppRequest &r, int64_t n) { return has(r.url, "yahoo") ? fail(429) : good(r, n); }},
      // A backup that fails without refusing is read each minute.
      {"Stocks & Crypto, only Nasdaq answers", 61,
       [&](const espn::AppRequest &r, int64_t n) { return has(r.url, "nasdaq") ? good(r, n) : fail(500); }},
      {"Stocks & Crypto, nothing answers", 15, [](const espn::AppRequest &, int64_t) { return fail(0, 10000); }},
  };
  for (const Case &c : cases) {
    espn::MarketsApp m;
    m.setup();
    m.shown(true);
    Run run;
    run.a = &m;
    run.epoch0 = kNow;
    run.go(kRun, c.net);
    run.check(c.name, kRun, c.fail_per_h);
  }

  espn::MarketsApp m;
  m.setup();
  m.shown(true);
  Run run;
  run.a = &m;
  run.epoch0 = kNow;
  run.go(kRun, [&](const espn::AppRequest &r, int64_t n) {
    return run.elapsed_s() < kHour ? fail(0, 10000) : good(r, n);
  });
  run.check("Stocks & Crypto, back after an hour", kRun, 1e9);
  QCHECK(run.count("query1.finance.yahoo.com", 2 * kHour, kRun) >= 50,
         "Stocks & Crypto: %zu Yahoo reads in the last hour", run.count("query1.finance.yahoo.com", 2 * kHour, kRun));
}

void test_f1() {
  const int64_t kNow = 1794630600;
  Net good = [](const espn::AppRequest &r, int64_t) {
    if (has(r.url, "scoreboard/header"))
      return file("f1_header_vegas_pre.json");
    if (has(r.url, "next.json"))
      return file("jolpica_next.json");
    if (has(r.url, "driverStandings"))
      return file("jolpica_driver_standings.json");
    if (has(r.url, "constructorStandings"))
      return file("jolpica_constructor_standings.json");
    if (has(r.url, "results"))
      return file("jolpica_last_results.json");
    if (has(r.url, "/circuits/"))
      return file("f1_circuit_vegas.json");
    if (has(r.url, "/athletes/"))
      return file("f1_athlete_verstappen.json");
    if (has(r.url, "open-meteo"))
      return file("openmeteo_vegas.json");
    if (has(r.url, "met.no"))
      return file("met_vegas.json");
    return file("racing_calendar_f1_2026.json");
  };
  struct Case {
    const char *name;
    double fail_per_h;
    Net net;
  };
  const Case cases[] = {
      {"F1, every host answers", 0, good},
      {"F1, Jolpica 500s", 15,
       [&](const espn::AppRequest &r, int64_t n) { return has(r.url, "jolpi.ca") ? fail(500) : good(r, n); }},
      {"F1, nothing answers", 15, [](const espn::AppRequest &, int64_t) { return fail(0, 10000); }},
  };
  for (const Case &c : cases) {
    espn::F1App f;
    f.shown(true);
    Run run;
    run.a = &f;
    run.epoch0 = kNow;
    run.go(kRun, c.net);
    run.check(c.name, kRun, c.fail_per_h);
  }
}

// Golf and NASCAR: board-paced headers, seldom calendars.
void test_boards() {
  const int64_t kLive = 1794020400;  // 2026-11-07T03:00Z, round 3
  Net golf = [](const espn::AppRequest &r, int64_t) {
    return has(r.url, "scoreboard/header") ? file("golf_header_lpga_live.json") : file("golf_calendar_pga_2026.json");
  };
  Net golf_final = [](const espn::AppRequest &r, int64_t) {
    return has(r.url, "scoreboard/header") ? file("golf_header_kft_final.json") : file("golf_calendar_pga_2026.json");
  };
  Net nascar = [](const espn::AppRequest &r, int64_t) {
    return has(r.url, "scoreboard/header") ? file("racing_header_nascar_final.json")
                                            : file("racing_calendar_nascar_2026.json");
  };
  Net down = [](const espn::AppRequest &, int64_t) { return fail(0, 10000); };
  Net refused = [](const espn::AppRequest &, int64_t) { return fail(429); };
  struct Case {
    const char *name;
    bool golf;
    int64_t at;
    double fail_per_h;
    Net net;
  };
  const Case cases[] = {
      {"Golf, a round on", true, kLive, 0, golf},
      {"Golf, after a final", true, 1791770400, 0, golf_final},
      {"Golf, nothing answers", true, kLive, 15, down},
      {"NASCAR, after the race", false, 1793588400, 0, nascar},
      {"NASCAR, refused", false, kLive, 15, refused},
  };
  for (const Case &c : cases) {
    espn::GolfApp g;
    espn::NascarApp n;
    espn::App *a = c.golf ? (espn::App *) &g : (espn::App *) &n;
    a->shown(true);
    Run run;
    run.a = a;
    run.epoch0 = c.at;
    run.go(kRun, c.net);
    run.check(c.name, kRun, c.fail_per_h);
    size_t cal = 0;
    for (const auto &kv : run.reads)
      cal += kv.second.size();
    QCHECK(c.fail_per_h > 0 || cal <= kRun / 60 + 2, "%s: %zu reads", c.name, cal);
  }
}

// The good answers of every display, by host.
espn::AppContent content_now(espn::App &a, const Run &r) { return a.content(r.epoch()); }

// Worst case: reading 30 s of every 120 s
// Never more reads than always on screen
void rotation_check(const char *name, espn::App &always, espn::App &turns, int64_t at, const Net &net) {
  always.shown(true);
  Run on;
  on.a = &always;
  on.epoch0 = at;
  on.go(kRun, net);
  turns.shown(false);
  Run rot;
  rot.a = &turns;
  rot.on = false;
  rot.lap = 120;
  rot.window = 30;
  rot.epoch0 = at;
  QCHECK(turns.content(at) != espn::AppContent::READY, "%s: something to show before any read", name);
  rot.go(kRun, net);
  rot.check(name, kRun, 0);
  for (const auto &kv : rot.reads) {
    const size_t r = Run::most_in(kv.second, kHour);
    auto it = on.reads.find(kv.first);
    const size_t o = it == on.reads.end() ? 0 : Run::most_in(it->second, kHour);
    QCHECK(r <= o + 1, "%s: %s read %zu times an hour in rotation, %zu always on", name, kv.first.c_str(), r, o);
  }
  QCHECK(content_now(turns, rot) == espn::AppContent::READY, "%s: nothing to show after an hour in rotation", name);
}

// Retry windows: 20 s of every 120 s, the outage first
void rejoin_check(const char *name, espn::App &a, int64_t at, uint32_t out_s, const Net &net) {
  a.shown(false);
  Run r;
  r.a = &a;
  r.on = false;
  r.lap = espn::kTurnProbeMs / 1000;
  r.window = espn::kTurnWarmMs / 1000;
  r.epoch0 = at;
  r.go(out_s + 2 * kHour, [&](const espn::AppRequest &q, int64_t n) {
    return n - at < (int64_t) out_s ? fail(0, 5000) : net(q, n);
  });
  QCHECK(content_now(a, r) == espn::AppContent::READY, "%s: back after the outage", name);
}

void test_rejoin() {
  Net weather = [](const espn::AppRequest &r, int64_t) {
    if (has(r.url, "air-quality"))
      return file("weather_aq_tahoe.json");
    if (has(r.url, "api.open-meteo.com"))
      return file("weather_om_tahoe.json");
    if (has(r.url, "weather.gov"))
      return file("weather_nws_tahoe.json");
    if (has(r.url, "api.met.no"))
      return file("met_vegas.json");
    return file("weather_rainviewer.json");
  };
  {
    wx::WeatherApp w;
    rejoin_check("Weather", w, 1794630600, 4 * kHour, weather);
  }
  {
    flights::FlightsApp f;
    f.setup();
    f.set("flyhome", "40.71,-74.01");
    const int64_t at = 1794457500;
    const std::string fr24 = slurp("fixtures/flights_fr24_nyc.json");
    rejoin_check("Flight Tracker", f, at, 10 * kMinute, [&](const espn::AppRequest &r, int64_t n) {
      Answer x;
      if (has(r.url, "flightradar24"))
        x.body = fr24_at(fr24, n - at);
      else if (has(r.url, "adsb.im"))
        x.body = "[]";
      else if (has(r.url, "adsbdb"))
        x.status = 404;
      else
        x.body = "{\"photos\":[]}";
      return x;
    });
  }
  {
    espn::MarketsApp m;
    m.setup();
    rejoin_check("Stocks & Crypto", m, 1794456439, 10, [](const espn::AppRequest &r, int64_t) {
      return has(r.url, "yahoo") ? file("markets_yahoo_spark.json") : file("markets_kraken_ticker.json");
    });
  }
  {
    espn::GolfApp g;
    rejoin_check("Golf", g, 1794020400, 30 * kMinute, [](const espn::AppRequest &r, int64_t) {
      return has(r.url, "scoreboard/header") ? file("golf_header_lpga_live.json") : file("golf_calendar_pga_2026.json");
    });
  }
  // Nothing on: still unread until the follow-up read
  {
    espn::F1App f;
    f.shown(true);
    Run r;
    r.a = &f;
    r.epoch0 = 1796342400;
    r.go(20, [](const espn::AppRequest &q, int64_t) {
      return has(q.url, "scoreboard/header") ? file("racing_header_none.json") : fail(500);
    });
    QCHECK(r.count("site.api.espn.com", 0, 20) >= 1 && f.content(r.epoch()) == espn::AppContent::UNREAD,
           "F1 off season: unread until next.json is read");
  }
  {
    espn::GolfApp g;
    g.shown(true);
    Run r;
    r.a = &g;
    r.epoch0 = 1794020400;
    r.go(20, [](const espn::AppRequest &q, int64_t) {
      return has(q.url, "scoreboard/header") ? file("golf_header_none.json") : fail(500);
    });
    QCHECK(g.content(r.epoch()) == espn::AppContent::UNREAD, "Golf off week: unread until the calendar is read");
  }
}

void test_rotation() {
  Net weather = [](const espn::AppRequest &r, int64_t) {
    if (has(r.url, "air-quality"))
      return file("weather_aq_tahoe.json");
    if (has(r.url, "api.open-meteo.com"))
      return file("weather_om_tahoe.json");
    if (has(r.url, "weather.gov"))
      return file("weather_nws_tahoe.json");
    return file("weather_rainviewer.json");
  };
  {
    wx::WeatherApp a, b;
    rotation_check("Weather in rotation", a, b, 1794630600, weather);
  }
  {
    creators::CreatorsApp a, b;
    for (creators::CreatorsApp *c : {&a, &b}) {
      c->setup();
      for (const char *v : {"0,yt,@apolloautomation", "0,bs,example", "0,md,example@mastodon.example",
                            "0,gh,example-user", "0,gh,example-org/example-repo", "0,yt,UCaaaaaaaaaaaaaaaaaaaaaa"})
        c->set("cr", v);
      c->set("crytkey", "AIza" + std::string(35, 'p'));
    }
    Net net = [](const espn::AppRequest &r, int64_t) {
      if (has(r.url, "youtube"))
        return file("creators_youtube_channel.json");
      if (has(r.url, "bsky"))
        return file("creators_bluesky_profile.json");
      if (has(r.url, "/repos/"))
        return file("creators_github_repo.json");
      if (has(r.url, "github"))
        return file("creators_github_user.json");
      return file("creators_mastodon_lookup.json");
    };
    rotation_check("Creator Stats in rotation", a, b, 1797422400, net);
    // GitHub's 60 an hour, YouTube's quota: as always on
    Run rot;
    creators::CreatorsApp c;
    c.setup();
    for (const char *v : {"0,gh,u1", "0,gh,u2", "0,gh,u3", "0,gh,o/r4", "0,gh,o/r5", "0,gh,o/r6"})
      c.set("cr", v);
    rot.a = &c;
    rot.on = false;
    rot.lap = 120;
    rot.window = 30;
    rot.epoch0 = 1797422400;
    rot.go(kRun, net);
    QCHECK(Run::most_in(rot.reads["api.github.com"], kHour) <= 7, "Creator Stats in rotation: GitHub %zu an hour",
           Run::most_in(rot.reads["api.github.com"], kHour));
  }
  {
    flights::FlightsApp a, b;
    for (flights::FlightsApp *f : {&a, &b}) {
      f->setup();
      f->set("flyhome", "40.71,-74.01");
    }
    const int64_t at = 1794457500;
    const std::string fr24 = slurp("fixtures/flights_fr24_nyc.json");
    Net net = [&](const espn::AppRequest &r, int64_t n) {
      Answer x;
      if (has(r.url, "flightradar24"))
        x.body = fr24_at(fr24, n - at);
      else if (has(r.url, "adsb.im"))
        x.body = "[]";
      else if (has(r.url, "adsbdb"))
        x.status = 404;
      else
        x.body = "{\"photos\":[]}";
      return x;
    };
    rotation_check("Flight Tracker in rotation", a, b, at, net);
  }
  {
    espn::MarketsApp a, b;
    a.setup();
    b.setup();
    rotation_check("Stocks & Crypto in rotation", a, b, 1794456439, [](const espn::AppRequest &r, int64_t) {
      return has(r.url, "yahoo") ? file("markets_yahoo_spark.json") : file("markets_kraken_ticker.json");
    });
  }
  {
    espn::F1App a, b;
    rotation_check("F1 in rotation", a, b, 1794630600, [](const espn::AppRequest &r, int64_t) {
      if (has(r.url, "scoreboard/header"))
        return file("f1_header_vegas_pre.json");
      if (has(r.url, "next.json"))
        return file("jolpica_next.json");
      if (has(r.url, "driverStandings"))
        return file("jolpica_driver_standings.json");
      if (has(r.url, "constructorStandings"))
        return file("jolpica_constructor_standings.json");
      if (has(r.url, "results"))
        return file("jolpica_last_results.json");
      if (has(r.url, "/circuits/"))
        return file("f1_circuit_vegas.json");
      if (has(r.url, "/athletes/"))
        return file("f1_athlete_verstappen.json");
      if (has(r.url, "open-meteo"))
        return file("openmeteo_vegas.json");
      return file("racing_calendar_f1_2026.json");
    });
  }
  {
    espn::GolfApp a, b;
    rotation_check("Golf in rotation, a round on", a, b, 1794020400, [](const espn::AppRequest &r, int64_t) {
      return has(r.url, "scoreboard/header") ? file("golf_header_lpga_live.json") : file("golf_calendar_pga_2026.json");
    });
  }
  {
    espn::NascarApp a, b;
    rotation_check("NASCAR in rotation", a, b, 1793588400, [](const espn::AppRequest &r, int64_t) {
      return has(r.url, "scoreboard/header") ? file("racing_header_nascar_final.json")
                                              : file("racing_calendar_nascar_2026.json");
    });
  }
  // Nothing answers: nothing to show, never ready
  {
    wx::WeatherApp w;
    Run r;
    r.a = &w;
    r.on = false;
    r.lap = 120;
    r.window = 30;
    r.epoch0 = 1794630600;
    r.go(kHour, [](const espn::AppRequest &, int64_t) { return fail(0, 10000); });
    QCHECK(w.content(r.epoch()) == espn::AppContent::NONE, "Weather failing: skipped");
  }
  {
    flights::FlightsApp f;
    f.setup();
    QCHECK(f.content(1794457500) == espn::AppContent::NONE, "Flight Tracker with no home: skipped");
    f.set("flyhome", "40.71,-74.01");
    QCHECK(f.content(1794457500) == espn::AppContent::UNREAD, "Flight Tracker with a home: read ahead");
  }
  {
    creators::CreatorsApp c;
    c.setup();
    QCHECK(c.content(1797422400) == espn::AppContent::NONE, "Creator Stats with no accounts: skipped");
    c.set("cr", "0,bs,example");
    QCHECK(c.content(1797422400) == espn::AppContent::UNREAD, "Creator Stats unread: read ahead");
    Run r;
    r.a = &c;
    r.epoch0 = 1797422400;
    c.shown(true);
    r.go(kHour, [](const espn::AppRequest &, int64_t) { return fail(404); });
    QCHECK(c.content(r.epoch()) == espn::AppContent::NONE, "Creator Stats with only errors: skipped");
  }
  {
    espn::MarketsApp m;
    m.setup();
    QCHECK(m.content(1794456439) == espn::AppContent::UNREAD, "Stocks unread: read ahead");
    Run r;
    r.a = &m;
    r.epoch0 = 1794456439;
    m.shown(true);
    r.go(10 * kMinute, [](const espn::AppRequest &, int64_t) { return fail(500); });
    QCHECK(m.content(r.epoch()) == espn::AppContent::NONE, "Stocks failing: skipped");
  }
  {
    espn::GolfApp g;
    QCHECK(g.content(1794020400) == espn::AppContent::UNREAD, "Golf unread: read ahead");
    Run r;
    r.a = &g;
    r.epoch0 = 1794020400;
    g.shown(true);
    r.go(kHour, [](const espn::AppRequest &, int64_t) { return fail(0, 10000); });
    QCHECK(g.content(r.epoch()) == espn::AppContent::NONE, "Golf failing: skipped");
  }
  test_rejoin();
}

}  // namespace

int run_app_poll_tests(int &total_checks) {
  espn::AppEnv &env = espn::app_env();
  const espn::AppEnv saved = env;
  env.local = local_of;
  env.ms = ms_now;
  env.tz = 4;
  env.version = "2026.11.6";
  // Weather's home is the Flight Tracker's.
  espn::AppSlots &slots = espn::app_slots();
  auto *home = static_cast<flights::FlightsApp *>(slots.get(espn::Display::FLIGHTS));
  if (home == nullptr) {
    home = new flights::FlightsApp();
    home->setup();
    espn::app_register(slots, home);
  }
  home->set("flyhome", "38.9399,-119.9772");
  test_weather();
  test_flights();
  test_markets();
  test_creators();
  test_f1();
  test_boards();
  test_rotation();
  home->set("flyhome", "none");
  env = saved;
  total_checks += checks;
  return failures;
}
