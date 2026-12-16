// Builds the fuzz seeds from tests/fixtures: each ESPN fixture cut down to
// the fields one parser's filter keeps, with at most a few events, so a
// mutation lands on something a parser reads instead of one of the hundreds
// of fields it skips. The set requests come from set_cases.json.
//   fuzz_seeds <fixtures folder> <espn seed folder> <set seed folder>
#include <ArduinoJson.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "app_f1.h"
#include "creators.h"
#include "espn_parse.h"
#include "f1.h"
#include "flights.h"
#include "land_set.h"
#include "weather.h"
#include "source_hockeytech.h"
#include "source_markets.h"
#include "source_mlbstats.h"

using namespace espn;
namespace fs = std::filesystem;

static std::string slurp(const fs::path &p) {
  std::ifstream f(p, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

static const size_t kMaxEvents = 4;

int main(int argc, char **argv) {
  if (argc != 4) {
    fprintf(stderr, "usage: fuzz_seeds <fixtures> <espn out> <set out>\n");
    return 2;
  }
  fs::path fixtures = argv[1], espn_out = argv[2], set_out = argv[3];
  fs::create_directories(espn_out);
  fs::create_directories(set_out);

  std::vector<std::function<void(JsonDocument &)>> filters = {
      [](JsonDocument &f) {
        JsonObject ev = f.to<JsonObject>();
        espn::detail::fill_event_filter(ev);
        espn::detail::fill_baseball_filter(ev);
        espn::detail::fill_soccer_filter(ev);
        espn::detail::fill_basketball_filter(ev);
        espn::detail::fill_hockey_filter(ev);
      },
      [](JsonDocument &f) { espn::detail::fill_scoreboard_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_scan_filter(f, true, true); },
      [](JsonDocument &f) { espn::detail::fill_team_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_upcoming_filter(f, true); },
      [](JsonDocument &f) { espn::detail::fill_golf_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_golf_calendar_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_racing_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_racing_calendar_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_mlb_team_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_mlb_game_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_mlb_day_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_ht_team_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_ht_game_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_ht_day_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_box_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_f1_live_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_f1_race_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_f1_standings_filter(f, true); },
      [](JsonDocument &f) { espn::detail::fill_f1_standings_filter(f, false); },
      [](JsonDocument &f) { espn::detail::fill_f1_results_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_f1_circuit_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_f1_athlete_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_f1_weather_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_met_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_yahoo_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_kraken_filter(f); },
      [](JsonDocument &f) { espn::detail::fill_nasdaq_filter(f); },
      [](JsonDocument &f) {
        JsonDocument plane;
        flights::fill_aircraft_filter(plane);
        f["ac"].add(plane);
        f["aircraft"].add(plane);
      },
      [](JsonDocument &f) { flights::fill_routeset_filter(f); },
      [](JsonDocument &f) { flights::fill_adsbdb_filter(f); },
      [](JsonDocument &f) { wx::detail::fill_forecast_filter(f); },
      [](JsonDocument &f) { wx::detail::fill_air_filter(f); },
      [](JsonDocument &f) { wx::detail::fill_alerts_filter(f); },
      [](JsonDocument &f) { wx::detail::fill_radar_filter(f); },
      [](JsonDocument &f) { creators::fill_filter(creators::Svc::YOUTUBE, f); },
      [](JsonDocument &f) { creators::fill_filter(creators::Svc::BLUESKY, f); },
      [](JsonDocument &f) { creators::fill_filter(creators::Svc::GITHUB, f); },
  };
  std::set<std::string> seen;
  size_t espn_seeds = 0;
  for (const auto &e : fs::directory_iterator(fixtures)) {
    if (e.path().extension() != ".json" || e.path().filename() == "set_cases.json")
      continue;
    std::string json = slurp(e.path());
    for (size_t i = 0; i < filters.size(); i++) {
      JsonDocument filter, doc;
      filters[i](filter);
      if (deserializeJson(doc, json, DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(40)))
        continue;
      JsonArray events = doc["events"];
      while (events.size() > kMaxEvents)
        events.remove(kMaxEvents);
      JsonArray hours = doc["properties"]["timeseries"];  // MET Norway's forecast
      while (hours.size() > kMaxEvents)
        hours.remove(kMaxEvents);
      JsonArray dates = doc["dates"];  // an MLB Stats schedule's
      while (dates.size() > kMaxEvents)
        dates.remove(kMaxEvents);
      for (const char *list : {"ac", "aircraft"}) {
        JsonArray planes = doc[list];
        while (planes.size() > kMaxEvents)
          planes.remove(kMaxEvents);
      }
      for (const char *list : {"Scorebar", "Gamesbydate"}) {  // HockeyTech's two game lists
        JsonArray games = doc["SiteKit"][list];
        while (games.size() > kMaxEvents)
          games.remove(kMaxEvents);
      }
      std::string out;
      serializeJson(doc, out);
      if (out.size() < 32 || !seen.insert(out).second)
        continue;
      std::ofstream(espn_out / (e.path().stem().string() + "_" + std::to_string(i) + ".json"), std::ios::binary)
          << out;
      espn_seeds++;
    }
  }

  // Flightradar24's feed has no filter: its fixtures as they are.
  for (const auto &e : fs::directory_iterator(fixtures)) {
    if (e.path().filename().string().rfind("flights_fr24", 0) != 0)
      continue;
    std::ofstream(espn_out / e.path().filename(), std::ios::binary) << slurp(e.path());
    espn_seeds++;
  }

  // fuzz_espn also reads its input line by line as response headers and as
  // the sign-in probe's answer: a Date, a Retry-After and redirects.
  const char *const header_seeds[] = {
      "Sat, 17 Oct 2026 23:39:29 GMT\r\n120\r\nhttp://192.168.10.1:8002/index.php?zone=guest\r\n",
      "Sun, 01 Mar 2048 00:00:00 GMT\n3600\nhttps://site.api.espn.com/apis/site/v2/sports/football/nfl/teams/6/record\n",
      "2026-10-17T19:30Z\r\nhttp://user@portal.example/x\r\n",
      "<!DOCTYPE html><html><head><title>Sign in</title></head></html>",
  };
  for (const char *h : header_seeds) {
    std::ofstream(espn_out / ("header_" + std::to_string(espn_seeds) + ".txt"), std::ios::binary) << h;
    espn_seeds++;
  }

  JsonDocument cases;
  if (deserializeJson(cases, slurp(fixtures / "set_cases.json"))) {
    fprintf(stderr, "set_cases.json does not parse\n");
    return 1;
  }
  size_t set_seeds = 0;
  for (JsonObjectConst c : cases["cases"].as<JsonArrayConst>()) {
    std::string body;
    for (JsonArrayConst kv : c["set"].as<JsonArrayConst>())
      body += (body.empty() ? "" : "&") + std::string(kv[0] | "") + "=" + std::string(kv[1] | "");
    std::ofstream(set_out / ("case_" + std::to_string(set_seeds++) + ".txt"), std::ios::binary) << body;
  }
  const std::vector<uint8_t> land = land_sample();
  std::ofstream(set_out / "landmarks.bin", std::ios::binary).write((const char *) land.data(), (std::streamsize) land.size());
  set_seeds++;
  printf("%zu ESPN seeds, %zu set seeds\n", espn_seeds, set_seeds);
  return 0;
}
