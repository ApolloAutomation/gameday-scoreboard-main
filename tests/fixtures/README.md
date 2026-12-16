# Test fixtures

Recorded from ESPN on 2026-09-05 with a `curl/8.0` User-Agent (ESPN returns
403 to most other agents).

| File | Source |
| --- | --- |
| `team_nfl_dal.json` | `.../football/nfl/teams/dal` |
| `team_ncaa_bc.json` | `.../football/college-football/teams/103` |
| `scoreboard_nfl.json` | `.../football/nfl/scoreboard` (week 1, all pre) |
| `schedule_nfl_dal.json` | `.../football/nfl/teams/6/schedule`, trimmed to the first 5 events (recorded 2026-09-08) |
| `schedule_ncaa_bc.json` | `.../football/college-football/teams/103/schedule`, trimmed to the first 5 events (recorded 2026-09-08; the first is already final) |
| `scoreboard_ncaa_live.json` | `.../football/college-football/scoreboard?groups=80&limit=200` (mix of pre, in, post) |
| `scoreboard_ncaa_conf_titles.json` | `.../college-football/scoreboard?groups=80&limit=300&dates=20251206`, conference title games, all final (recorded 2026-10-08) |
| `scoreboard_ncaa_cfp_quarterfinals.json` | `.../college-football/scoreboard?groups=80&limit=300&dates=20260101`, CFP quarterfinals at neutral sites (recorded 2026-10-08) |
| `scoreboard_ncaa_cfp_final.json` | `.../college-football/scoreboard?groups=80&limit=300&dates=20260119`, CFP national championship (recorded 2026-10-08) |
| `scoreboard_nfl_wild_card.json` | `.../football/nfl/scoreboard?dates=20260110`, two wild card games (recorded 2026-10-08) |
| `scoreboard_nfl_super_bowl.json` | `.../football/nfl/scoreboard?dates=20260208`, Super Bowl LX (recorded 2026-10-08) |
| `event_ncaa_live.json` | `.../college-football/scoreboard/401871053`, one game on its own: FIU @ JXST, 0:33 left in the 4th (recorded 2026-10-13) |
| `event_nfl_pre.json` | `.../football/nfl/scoreboard/401872999`, CHI @ ATL a week out, with odds (recorded 2026-10-13) |
| `event_nfl_super_bowl.json` | `.../football/nfl/scoreboard/401772988`, Super Bowl LX on its own (recorded 2026-10-13) |
| `event_nfl_kickoff_return.json` | `.../football/nfl/scoreboard/401873053`, NE vs DET, 12:57 2nd, just after a kickoff return to NE 30: the situation has the down and spot but no `possession`; `lastPlay.end.team` is NE (recorded 2026-11-15) |
| `event_nfl_halftime.json` | MIN @ GB (401873060) across halftime, 19:43 to 19:47 UTC on 2026-11-15: an array of eleven reads, the game's own scoreboard event cut to the fields the football parser keeps, each read's status, clock, `lastPlay` (id, type, text, `secondsLeft` 0), down and distance, possession and timeouts from an 8 s poll (`lastPlay.end.team` filled in from the play). ESPN's status stays Halftime past the 3rd quarter's kickoff and first play |

Event ids the tests rely on are listed at the top of `test_parse.cpp`.

MLB, recorded 2026-10-07 (postseason) from the single-event endpoint
`.../baseball/mlb/scoreboard/<event id>` that per-event leagues poll:

| File | Source |
| --- | --- |
| `event_mlb_top.json` | 401908016 LAD @ ATL, Top 7th, 2-1 count, two out, runner on second |
| `event_mlb_bottom.json` | 401908016, Bot 6th, 1-1 count, one out, runner on second |
| `event_mlb_end.json` | 401908016, End 5th (stale count left in the situation) |
| `event_mlb_final.json` | 401907992 CLE @ CHW, Final 9-3, series line |
| `event_mlb_pre.json` | 401908005 MIL @ SD, pre-game with probable pitchers and odds |
| `event_mlb_hr_before.json`, `event_mlb_hr.json` | 401907987 TB @ NYY, the polls either side of a two-run home run (Top 6th) |
| `event_mlb_postponed.json` | 401814798 CHC @ CLE, 2026-04-04, rained out: state `post` with `completed` false and status `STATUS_POSTPONED` (recorded after the fact) |
| `team_mlb_atl.json` | `.../baseball/mlb/teams/15` (next event is the game in progress) |

Soccer, from the single-event endpoint `.../soccer/<league>/scoreboard/<event id>`.
Brazilian Serie A (`bra.1`, the same document shape as MLS and the Premier
League) recorded live 2026-10-08; the rest recorded 2026-10-08 from past and
upcoming games:

| File | Source |
| --- | --- |
| `event_soccer_first_half.json` | 401841249 SAO @ CRU, 25', 0-0, a yellow card each |
| `event_soccer_halftime.json` | 401841257 VAS @ BOT, HT, VAS 1-0 |
| `event_soccer_second_half.json` | 401841253 MIR @ BRA, 90', 1-1, MIR red card at 28' |
| `event_soccer_stoppage.json` | 401841255 COR @ INT, 90'+2', INT 2-1, status name `STATUS_IN_PROGRESS` |
| `event_soccer_full_time.json` | 401841255, FT, INT win 2-1 |
| `event_epl_pre.json` | `soccer/eng.1` 401879268 LEE @ ARS, pre-game with the three-way moneyline |
| `event_mls_pre.json` | `soccer/usa.1` 761847 DC @ MIA, pre-game |
| `event_epl_final.json` | 401878779 ARS @ SUN, FT 0-2, SUN red card, ARS penalty at 90'+7' |
| `event_mls_final.json` | 761829 SD @ MIA, FT 2-2 (a draw) |
| `event_soccer_pens.json` | `soccer/uefa.champions` 401862897 ARS @ PSG, 2026 final, 1-1, PSG win 4-3 on penalties |
| `event_soccer_aet.json` | `soccer/fifa.world` 760500 CPV @ ARG, AET 3-2, own goal at 111' |
| `team_epl_ars.json` | `.../soccer/eng.1/teams/359` |
| `team_mls_mia.json` | `.../soccer/usa.1/teams/20232` |
| `team_ucl_ars.json` | `.../soccer/uefa.champions/teams/359`: the same club's next Champions League game |
| `team_uel_ars.json` | `.../soccer/uefa.europa/teams/359`: a club not in the competition gets HTTP 200 with no `nextEvent` |
| `schedule_mls_mia.json` | `.../soccer/usa.1/teams/20232/schedule?fixture=true`, trimmed to the first 2 events (without `fixture=true` the endpoint lists past results) |
NBA (preseason) and WNBA (semifinals), recorded 2026-10-07 from
`.../basketball/{nba,wnba}/scoreboard/<event id>`:

| File | Source |
| --- | --- |
| `event_nba_live.json` | 401914123 MIN @ IND, 8:27 3rd, 74-73 |
| `event_nba_final.json` | 401914123, Final 123-112 |
| `event_nba_clock.json` | 401908620 MIL @ OKC, 12.3 1st (tenths, no minutes) |
| `event_nba_end.json` | 401908620, End of 1st |
| `event_nba_pre.json` | 401914129 GS @ POR, pre-game with odds |
| `event_wnba_live.json` | 401918297 NY @ ATL, 4.5 2nd, ATL leads series 1-0 |
| `event_wnba_half.json` | 401918297, Halftime |
| `event_wnba_ot.json` | 401918297, 20.8 OT |
| `event_wnba_final.json` | 401918297, Final/OT 101-98 (series line not yet updated) |
| `team_nba_ind.json` | `.../basketball/nba/teams/11` (next event is the game in progress) |
| `team_wnba_ny.json` | `.../basketball/wnba/teams/9` (next event is the game in progress) |

Men's college basketball, recorded 2026-10-07 between seasons from
`.../basketball/mens-college-basketball/scoreboard/<event id>`. ESPN serves a
past game only in its final state, so there is no live college fixture:

| File | Source |
| --- | --- |
| `event_mcbb_final.json` | 401856600 CONN @ MICH, 2026 national championship, Final 69-63 |
| `event_mcbb_ot.json` | 401851437 PENN @ YALE, Ivy League final, Final/OT 88-84 |
| `event_mcbb_pre.json` | 401925733 OAK @ MICH, 2026-27 opener, pre-game |
| `team_mcbb_mich.json` | `.../basketball/mens-college-basketball/teams/130` (next event is the opener) |
NHL, recorded 2026-10-07 and 2026-10-08 UTC from the single-event endpoint
`.../hockey/nhl/scoreboard/<event id>`:

| File | Source |
| --- | --- |
| `event_nhl_live.json` | 401892455 COL @ WPG, 3:21 left in the 1st, 0-0, a delay of game penalty as the last play |
| `event_nhl_end.json` | 401891830 PIT @ WSH, End of 1st (status END_PERIOD, the intermission), 2-1 WSH |
| `event_nhl_final.json` | 401891830 PIT @ WSH, Final 5-3 WSH |
| `event_nhl_pre.json` | 401892456 EDM @ ANA, pre-game with odds and O/U |
| `event_nhl_final_so.json` | 401803369 PIT @ CAR, 2026-03-10, Final/SO 5-4 CAR (recorded after the fact) |
| `event_nhl_final_2ot.json` | 401869781 OTT @ CAR, 2026 playoffs, Final/2OT 3-2 CAR, series line (recorded after the fact) |
| `team_nhl_edm.json` | `.../hockey/nhl/teams/6` (next event is the EDM @ ANA game above) |

`football_golden.txt` is written by the host tests (`GOLDEN_WRITE=1`) and
pins football's output; see `golden_football.cpp`.

Next-game look-ahead, recorded 2026-10-08 ~14:50Z:

| File | Source |
| --- | --- |
| `team_nhl_pit_post.json` | `.../hockey/nhl/teams/16`, still naming the 10/7 final the next morning |
| `day_nhl_20261009.json` | `.../hockey/nhl/scoreboard?dates=20261009` (PIT @ CBJ among four games) |
| `day_mlb_20261009.json` | `.../baseball/mlb/scoreboard?dates=20261009` (an off day: no games) |

Recorded 2026-10-12 during LAD @ MIL (postseason, Bot 3rd), when ESPN's team
endpoint had already moved on to the next game:

| File | Source |
| --- | --- |
| `team_mlb_mil_live.json` | `.../baseball/mlb/teams/8`, nextEvent is 401908032 MIL @ LAD on 10/14 |
| `day_mlb_20261012.json` | `.../baseball/mlb/scoreboard?dates=20261012`, 401908031 LAD @ MIL in progress, CLE @ TB pre |

Soccer does the same. Recorded 2026-10-12 during CRU @ BRA in Brazil's Serie A
(25', no MLS or Premier League game was on). The team's fixture list
(`.../schedule?fixture=true`) still listed the game on now first:

| File | Source |
| --- | --- |
| `team_bra_cru_live.json` | `.../soccer/bra.1/teams/2022`, nextEvent is 401841276 CRU @ GRE on 10/18 |
| `day_bra_20261012.json` | `.../soccer/bra.1/scoreboard?dates=20261012`, 401841260 CRU @ BRA in progress, CAP @ CHA and BOT @ CFC full time |

College football does the same. Recorded 2026-10-17 at 12:40 PM Central
during FLA @ TEX (halftime):

| File | Source |
| --- | --- |
| `team_ncaa_tex_live.json` | `.../football/college-football/teams/251`, nextEvent is 401856732 MISS @ TEX on 10/24, group 8 (SEC) |
| `day_ncaa_20261017.json` | `.../college-football/scoreboard?groups=8&dates=20261017`, 401856724 FLA @ TEX and MSST @ LSU in progress, five SEC games to come |

College football games with no kickoff time yet, recorded 2026-10-14. ESPN
lists them at midnight Eastern with `timeValid: false` and a `shortDetail` of
"TBD" (Iowa, team 2294, is off on 10/17, so its next game is one of them):

| File | Source |
| --- | --- |
| `team_ncaa_iowa_tbd.json` | `.../football/college-football/teams/2294`, nextEvent is 401858497 IOWA @ MINN on 10/24, time TBD |
| `scoreboard_ncaa_tbd.json` | `.../college-football/scoreboard?groups=5&dates=20261024`, three TBD games and three with times (the day before, 20261023, has none) |
| `event_ncaa_tbd.json` | `.../college-football/scoreboard/401858497`, the TBD game on its own |
| `schedule_ncaa_iowa_tbd.json` | `.../college-football/teams/2294/schedule`, trimmed to events 6 to 12: the 10/9 final, five TBD games, then 11/27 at 12:00 PM EST |

Recorded 2026-10-15 at 9:41 AM Central (NBA preseason), for the rotation's
later-today cards:

| File | Source |
| --- | --- |
| `day_nba_20261015.json` | `.../basketball/nba/scoreboard?dates=20261015`, two games to come: TOR @ NY (no TV listed) and OKC @ HOU (NBA TV) |

Golf, recorded 2026-11-07 03:18Z from a tour's scoreboard header
(`https://site.api.espn.com/apis/v2/scoreboard/header?sport=golf&league=<tour>`)
and season calendar (`.../golf/<tour>/scoreboard?dates=`). The DP World Tour,
Korn Ferry Tour, PGA Tour Champions and LIV headers have the same shape as the
PGA Tour's and stand in for states the two tours the panel follows weren't in:

| File | Source |
| --- | --- |
| `golf_header_pga_suspended.json` | `league=pga`: 401850979 World Wide Technology Championship, round 2 suspended (`STATUS_SUSPENDED`, state `post`, completed false), every listed player finished the round, ties at T4 and T6 |
| `golf_header_lpga_live.json` | `league=lpga`: 401835175 TOTO Japan Classic, round 3 in progress, a T1 tie, thru 4 to 14, only 21 players listed |
| `golf_header_eur_after_round.json` | `league=eur`: 401822708 Abu Dhabi Aldar Championship, round 2 play complete (`STATUS_PLAY_COMPLETE`, state `post`, completed true while the event goes on), round 3 tee times |
| `golf_header_kft_final.json` | `league=ntw`: 401837451 Korn Ferry Tour Championship, final, the winner's `winner` flag false |
| `golf_header_champions_pre.json` | `league=champions-tour`: 401832050 Charles Schwab Cup Championship, scheduled, no competitors yet |
| `golf_header_liv_canceled.json` | `league=liv`: 401843582 LIV Golf Michigan, canceled |
| `golf_header_none.json` | `https://site.api.espn.com/apis/v2/scoreboard/header?sport=golf&league=pga&dates=20261103`, the Tuesday before the World Wide Technology Championship, a day with no PGA Tour round: `leagues[0]` has no `events` |
| `golf_calendar_pga_2026.json` | `.../golf/pga/scoreboard?dates=20261103`, a Tuesday with no round: no events, the 2026 season's calendar of 49 events |
| `golf_calendar_pga_2027.json` | `.../golf/pga/scoreboard?dates=2027`, trimmed to its first 2 events; the 2027 calendar is whole |
| `golf_calendar_lpga_2027.json` | `.../golf/lpga/scoreboard?dates=2027`, trimmed the same way |

Racing, recorded 2026-11-07 05:20Z from a series' scoreboard header
(`https://site.api.espn.com/apis/v2/scoreboard/header?sport=racing&league=<f1|nascar-premier>`,
one entry per session of a race weekend, all with the weekend's event id) and
season calendar (`.../racing/<series>/scoreboard?dates=`, the coming Tuesday's).
"Trimmed" means each competitor's `headshot`, `logo`, `records` and `uid`, and
each entry's `links`, `appLinks`, `guid`, `geoBroadcasts` and `track`, are
dropped; nothing the panel reads changes:

| File | Source |
| --- | --- |
| `racing_header_f1_practice.json` | `league=f1`: 600057448 Sao Paulo Grand Prix weekend on Saturday morning, FP1 and FP2 final (22 and 21 drivers, lap times, no `behindTime` on most rows), FP3, Qualifying and the Race scheduled with no competitors. Trimmed |
| `racing_header_f1_final.json` | `league=f1&dates=20261025`: 600057446 United States Grand Prix, every session final, the race with `behindTime`, `behindLaps` and three `STATUS_RETIRED` rows. Whole, 93 KB (the heap budget's read) |
| `racing_header_f1_sprint.json` | `league=f1&dates=20261011`: 600057445 Singapore, a sprint weekend, trimmed to its FP1, Sprint Shootout (`SS`) and Sprint Race (`SR`) entries |
| `racing_header_f1_sprint_shootout.json` | The same, trimmed to FP1 and the Sprint Shootout, whose `behindTime` is each driver's own lap time and whose rows are all `STATUS_UNKNOWN` |
| `racing_header_f1_live.json` | Not recorded: `racing_header_f1_final.json` with the Race entry set on lap 34 (`fullStatus.period` 34, `STATUS_IN_PROGRESS`, state `in`, shortDetail "Lap 34", no `flag`) and every `winner` false. Trimmed. No session was on track while these were recorded |
| `racing_header_f1_canceled.json` | `league=f1&dates=20260412`: 600057430 Bahrain Grand Prix, all five sessions `STATUS_CANCELED` (state `post`), no competitors. Whole |
| `racing_header_nascar_pre.json` | `league=nascar-premier`: 202611080042 NASCAR Cup Series at Miami, the season finale, scheduled (`laps` "267"), no competitors. NASCAR lists only the race, with no `competitionType`. Whole |
| `racing_header_nascar_final.json` | `league=nascar-premier&dates=20261101`: 202611010020 at Martinsville, final, 37 drivers: no per-driver status, `behindTime` ".000", `behindLaps` negative. Trimmed |
| `racing_header_nascar_duels.json` | `league=nascar-premier&dates=20260212`: Daytona's Duel #1 and Duel #2, two events on one day (`competitionType` 4, Exhibition), both final. Trimmed |
| `racing_header_none.json` | `league=f1&dates=20261110`, a Tuesday with no session: `leagues[0]` has no `events` |
| `racing_calendar_f1_2026.json` | `.../racing/f1/scoreboard?dates=20261110`: no events, the 2026 calendar of 25 races. Entries have no `id` (it is in `event.$ref`), and their times run 3 hours after the header's |
| `racing_calendar_nascar_2026.json` | `.../racing/nascar-premier/scoreboard?dates=20261110`: the 2026 calendar of 40 races, exhibitions included |

The F1 display, recorded 2026-11-12 between 03:45 and 04:00 UTC, each whole.
ESPN's with a `curl/8.0` User-Agent, Jolpica's and Open-Meteo's with the
panel's own User-Agent (`caller_agent` / `f1_met_agent`). The live board's own reads are the racing headers
above:

| File | Source |
| --- | --- |
| `f1_header_vegas_pre.json` | `https://site.api.espn.com/apis/v2/scoreboard/header?sport=racing&league=f1`: 600057449 Las Vegas Grand Prix, all five sessions scheduled, no competitors |
| `f1_circuit_vegas.json` | `https://sports.core.api.espn.com/v2/sports/racing/leagues/f1/circuits/4250`: length, laps, turns, counterclockwise, lap record 1:33.365 (2025) and its driver's `$ref` |
| `f1_circuit_interlagos.json` | `.../circuits/617`, Autodromo Jose Carlos Pace |
| `f1_circuit_hanoi.json` | `.../circuits/3885`, Hanoi: no lap record |
| `f1_athlete_verstappen.json` | `https://sports.core.api.espn.com/v2/sports/racing/athletes/4665`: the lap record's driver, `abbreviation` VER |
| `jolpica_next.json` | `https://api.jolpi.ca/ergast/f1/current/next.json`: round 21, Las Vegas, three practices |
| `jolpica_race_sprint.json` | `https://api.jolpi.ca/ergast/f1/current/17.json`: Singapore, a sprint weekend |
| `jolpica_driver_standings.json` | `https://api.jolpi.ca/ergast/f1/current/driverStandings.json`: after round 20, 25 drivers |
| `jolpica_constructor_standings.json` | `https://api.jolpi.ca/ergast/f1/current/constructorStandings.json`: after round 20, 11 teams |
| `jolpica_last_results.json` | `https://api.jolpi.ca/ergast/f1/current/last/results.json`: the Brazilian Grand Prix, 22 cars, lapped, retired and did-not-start rows |
| `openmeteo_vegas.json` | `https://api.open-meteo.com/v1/forecast?latitude=36.1147&longitude=-115.173&current=temperature_2m,precipitation,weather_code,wind_speed_10m&hourly=precipitation_probability&forecast_hours=3`: clear |
| `openmeteo_monaco.json` | The same at 43.7347, 7.4206: rain (code 61), 0.2 mm, 100% chance |

The F1 display's weather backup, MET Norway's compact forecast, recorded
2026-11-12 at 05:04 UTC with the panel's own User-Agent (`caller_agent` /
`f1_met_agent`):

| File | Source |
| --- | --- |
| `met_vegas.json` | `https://api.met.no/weatherapi/locationforecast/2.0/compact?lat=36.1750&lon=-115.1364`: clear, 90 hours from 04:00 UTC. Whole, 40 KB |
| `met_monaco.json` | The same at 43.7347, 7.4206: heavy rain, 2.4 mm in the first hour. Trimmed to its first six hours |

Minor league baseball, from the MLB Stats API's schedule endpoint
(`https://statsapi.mlb.com/api/v1/schedule`), recorded 2026-11-08 between
22:50 and 23:30 UTC with a `curl/8.0` User-Agent, each with the exact query
`source_mlbstats.cpp` builds (its `fields=` list cuts the document on the
server; `test_mlbstats.cpp` checks the URLs). Minor league baseball was
between seasons, so the live documents are winter league games (sport 17,
the Dominican, Venezuelan, Puerto Rican and Mexican Pacific leagues), which
the same endpoint serves in the same shape; the team, far, final and
postponed documents are minor league ones. The two team reads were recorded
again at 00:30 UTC on 2026-11-09, when the team read's `fields=` list gained
each date's own `date`; Durham's games are the same as before:

| File | Source |
| --- | --- |
| `mlbstats_team_dur_202604.json` | Team read, Durham Bulls (234, Triple-A), `startDate=2026-04-06&endDate=2026-04-17`: 815849 at SWB postponed 4/7 (cold), listed again 4/10 as game 2 of a doubleheader (no start time, postponed again) and 4/11 as game 2 (final), a doubleheader each day. Every game over; the tests set the ones from a given day on back to Scheduled to read it as on that morning |
| `mlbstats_team_eug_202605.json` | Team read, Eugene Emeralds (461, High-A), `startDate=2026-05-22&endDate=2026-06-02`: under 5/22, after that night's game, 864127 TRI @ EUG, game 2 with no start time, still Scheduled, its `gameDate` 2027-05-19. Of the 8,718 games the four levels list for 2026, the only one more than 30 hours from midnight UTC of its date. Every real game over |
| `mlbstats_team_none.json` | Team read, Durham, `startDate=2026-11-07&endDate=2026-11-18`: `{"dates":[]}` between seasons |
| `mlbstats_far_dur.json` | Far read, Durham, `sportId=11&startDate=2026-11-19&endDate=2027-07-06`: next season's first 88 games, the opener 860674 on 2027-03-26 |
| `mlbstats_game_final.json` | Game read, 816688 MEM @ DUR 2026-08-14, Final 12-2, probable pitchers, the last count and runners still in the line score |
| `mlbstats_game_final_extra.json` | 815051 RNO @ RR 2026-08-01, Final 9-8 in 11 |
| `mlbstats_game_final_short.json` | 816400 MEM @ JAX 2026-08-02, called in the 7th of 9 for rain (statusCode FR) |
| `mlbstats_game_postponed.json` | 815849 DUR @ SWB: three dated entries, postponed (DC), postponed (DI, game 2, no start time), final |
| `mlbstats_game_pregame.json` | 850461 MXC @ MOC, Pre-Game, the line score already there with an empty count |
| `mlbstats_game_scheduled.json` | 850462 HER @ GSV, Scheduled, no line score |
| `mlbstats_game_top.json` | 851475 LIC @ ESC, Top 6th, 2-0, two out, runner on third |
| `mlbstats_game_middle.json` | 851475, the next read: Middle 6th, LIC scored a run in between |
| `mlbstats_game_loaded.json` | 851475, Bot 6th, bases loaded after a walk (the count still 4-2) |
| `mlbstats_game_bottom.json` | 870006 MAR @ ORI, Bot 9th, 2-2, none out |
| `mlbstats_game_end.json` | 870006, End 9th, MAR 10-6 |
| `mlbstats_game_over.json` | 870006, the next read: Game Over (codedGameState O), MAR wins |
| `mlbstats_game_delay.json` | 851497 AGU @ GIG, rain delay in the Top 6th (statusCode IR, reason Rain) with runners on second and third |
| `mlbstats_day_winter.json` | Day read, `sportId=17&date=2026-11-08` at 23:16 UTC: eight games on (one in a rain delay), one final, seven to come (one listed for 21:21 UTC still Scheduled) |
| `mlbstats_day_milb_20260814.json` | Day read at all four levels, `date=2026-08-14`: 58 finals (one in 11 innings) and three postponed, listed in start order with the postponed ones last |

The AHL and the ECHL, from HockeyTech's feed
(`https://lscluster.hockeytech.com/feed/index.php`), recorded 2026-11-09
between 01:12 and 01:28 UTC (Sunday evening in the East) with a `curl/8.0`
User-Agent, each with the exact query `source_hockeytech.cpp` builds
(`test_hockeytech.cpp` checks the URLs) and the leagues' public site keys from
`firmware/gameday-common.yaml`. Every game of the weekend was over and none
was on, so there is no live document: the tests set a recorded clock's live
fields (status 2, the period, the clock left, the words) the way the feed
sends them during play. Hockey has no doubleheaders. The feed's server caches
the scorebar and the day for four minutes and the game centre's clock for one
(`Cache-Control`, `X-Cache-Status`):

| File | Source |
| --- | --- |
| `ht_team_ahl_syr.json` | Team read (`view=scorebar`, `team_id=324`, one game back and five ahead), Syracuse Crunch: 1029277 HFD @ SYR 11/7, Final OT 3-2, then five games to come from 1029294 LAV @ SYR on 11/11. Its counts are games, not days, around the league's own today |
| `ht_team_echl_rc.json` | Team read, Rapid City Rush (70): 25606 RC @ IDH 11/7 postponed (status 8, the third postponed game in a row there), then five to come from 25626 TAH @ RC on 11/11 |
| `ht_team_ahl_abb.json` | Team read, Abbotsford Canucks (440), recorded 02:37 UTC: 1029265 ONT @ ABB 11/7 final, then five to come. Abbotsford's home games are in `America/Vancouver` at `-07:00` ("PCT"), its road games in Los Angeles' zone at `-08:00`: British Columbia stayed on summer time from 1 November 2026 |
| `ht_team_ahl_cgy.json` | Team read, Calgary Wranglers (444), recorded with it: road games at `-07:00` and `-08:00`, then two home games in `America/Edmonton` at `-06:00` ("MDT" all winter, Alberta the same) |
| `ht_team_ahl_mb.json` | Team read, Manitoba Moose (321), recorded with it: 1029272 TOR @ MB 11/7 in `America/Winnipeg` at `-05:00` ("CDT", Manitoba the same), then road games in Chicago's and Toronto's zones |
| `ht_game_ahl_pre.json` | Game read (`feed=gc&tab=clock`), 1029294 LAV @ SYR, not started (status 1, progress " 7:00 PM") |
| `ht_game_ahl_final.json` | 1029271 CLE @ LAV, Final 4-2 |
| `ht_game_ahl_final_ot.json` | 1029277 HFD @ SYR, Final OT 3-2, the clock at 2:01 left in the overtime |
| `ht_game_echl_final_ot.json` | 25617 CIN @ IND, Final OT1 3-2 (the ECHL's words), period name "1st OT" |
| `ht_game_echl_final_so.json` | 25591 BLM @ FW 2026-11-06, Final SO 5-4: period 4 ("1st OT") with an `SO` entry in the scoring |
| `ht_game_echl_postponed.json` | 25606 RC @ IDH, postponed (status 8) |
| `ht_day_ahl_20261107.json` | Day read (`view=gamesbydate&fetch_date=2026-11-07`), the AHL's Saturday: 16 finals, four in overtime, every goal listed. Whole, 103 KB (the heap budget's day read) |
| `ht_day_echl_20261107.json` | The ECHL's Saturday: 13 finals, three in overtime, and RC @ IDH postponed |
| `ht_day_echl_20261110.json` | The ECHL's Tuesday, read two days ahead: two games to come, one at 10:30 AM Eastern |

Player props, recorded 2026-11-10 between 02:21 and 02:31 UTC (Monday Night
Football and the NBA's Monday night) and from the weekend's finals, with a
`curl/8.0` User-Agent. The game read the panel already makes
(`.../scoreboard/<event id>`, 8 to 30 KB) names only leaders: football's
game has one passing, one rushing and one receiving leader in all
(`event_nfl_live.json`, BUF @ MIN at 8:44 of the 2nd), basketball and
baseball each team's few leaders, hockey each team's goals, assists and
points leaders, and soccer every goal's scorer. Every player's line is in
the game's summary (`.../summary?event=<id>`), whose first member is its
box score (MLB's opens with an empty `notes`): every player's stats by
category, with ESPN's stat keys. ESPN ignores `Range` there and sends it
chunked, so the panel stops reading at the box score's end. "Trimmed" keeps
the members up to `boxscore`, then `format` and `gameInfo` (so the stop is
tested), and drops each athlete's `links`, `headshot`, `positions`, `uid` and
`guid`, and each team's `statistics` and `details` in `boxscore.teams`;
nothing the panel reads changes. The sizes are of the summary as ESPN sent
it, and where its box score ended in it:

| File | Source | Whole | Box score ends |
| --- | --- | --- | --- |
| `event_nfl_live.json` | `football/nfl/scoreboard/401873051`, BUF @ MIN, 8:44 2nd: three leaders for the game | 9,825 | |
| `summary_nfl_live.json` | `football/nfl/summary?event=401873051`, the same moment: Allen 5/12, 43 yards, an interception. Trimmed | 336,990 | 40,753 |
| `summary_nfl_final.json` | `football/nfl/summary?event=401873037`, JAX @ BAL, Final: rushing and receiving touchdowns, a kicker's 15 points, a running back's -3 passing yards. Trimmed | 573,031 | 56,425 |
| `summary_ncaa_final.json` | `football/college-football/summary?event=401858291`, MIA @ ND, Final. Trimmed | 494,276 | 47,173 |
| `summary_nba_live.json` | `basketball/nba/summary?event=401909952`, LAL @ ATL, 1:10 4th. Trimmed | 416,655 | 24,422 |
| `summary_nba_final.json` | `basketball/nba/summary?event=401909953`, CLE @ CHA, Final: two players who didn't play (`didNotPlay`, no stats). Trimmed | 372,153 | 23,170 |
| `summary_mcbb_final.json` | `basketball/mens-college-basketball/summary?event=401906759`, OAK @ ALA, Final. Trimmed | 420,885 | 27,958 |
| `summary_mlb_final.json` | `baseball/mlb/summary?event=401908046`, MIL @ TB, 2026-10-28, World Series final: batting and pitching (innings as "5.2"); doubles and triples only by last name in each team's `details`. Trimmed | 935,243 | 187,012 |
| `summary_nhl_live.json` | `hockey/nhl/summary?event=401892680`, NYR @ EDM, 10:59 2nd: forwards, defenses and goalies; `S` is shots on goal and `SOG` shootout goals. Trimmed | 279,730 | 47,211 |
| `summary_nhl_final.json` | `hockey/nhl/summary?event=401892662`, FLA @ WSH, Final. Trimmed | 499,272 | 47,231 |

Not committed, for the record: a WNBA final's summary (401918297) is the NBA's
shape, 478,267 bytes with the box score ending at 22,802. Soccer's box score
has team stats only: its players' stats are in `rosters`, from byte 84,854
of 444,829 (MLS, 761934) and 78,469 of 409,150 (Premier League, 401879244),
about 170 KB long. ESPN's per-athlete statistics
(`sports.core.api.espn.com/.../competitors/<team>/roster/<athlete>/statistics/0`)
are 20 to 24 KB a player, and `cdn.espn.com/core/<league>/boxscore` puts
the box score after 500 KB of news and plays.

Not from ESPN: `set_cases.json` is a table of `POST /gameday/set` requests and
the settings they leave in `/gameday/state`. `test_set.cpp` runs it through
`set_request.h`, and `tests/web/mock_device.py --selftest` through the device
page's mock, so the two answer the same way. Add a case there when a set key
or its limits change.

Stocks and crypto quotes, recorded 2026-11-12 04:07Z (11:07 PM Eastern on
Wednesday 2026-11-11, after the US close and four hours into the UTC day the
crypto prices count from). Yahoo answers `curl/8.0` and an empty User-Agent
with 429 and Nasdaq never answers them, so these were read with
`User-Agent: Mozilla/5.0`. Whole, as sent:

| File | Source |
| --- | --- |
| `markets_yahoo_spark.json` | `https://query1.finance.yahoo.com/v7/finance/spark?symbols=AAPL,SPY,%5EGSPC,BRK-B,BTC-USD,ETH-USD,DOGE-USD,SHIB-USD&range=1d&interval=5m`: eight symbols in one read, listed in Yahoo's own order (ETH first). Stocks have Wednesday's 79 five-minute closes; coins have the UTC day's so far, and SHIB skips bars with no trade. SHIB's price is `4.35e-06` |
| `markets_yahoo_spark_unknown.json` | `...spark?symbols=ZZZZQ,%5EIXIC&range=1d&interval=5m`: an unknown symbol is left out of the answer |
| `markets_yahoo_spark_none.json` | `...spark?symbols=ZZZZQ&range=1d&interval=5m`: no known symbol, HTTP 404 with this body |
| `markets_yahoo_chart_aapl.json` | `https://query1.finance.yahoo.com/v8/finance/chart/AAPL?range=1d&interval=5m`: one symbol, the same meta and closes plus open, high, low and volume |
| `markets_kraken_ticker.json` | `https://api.kraken.com/0/public/Ticker?pair=BTCUSD,ETHUSD,DOGEUSD,SHIBUSD,SOLUSD`: keyed by Kraken's own names (`XXBTZUSD`, `XDGUSD`); `c[0]` is the last trade and `o` the UTC day's open, both strings |
| `markets_kraken_unknown.json` | `...Ticker?pair=BTCUSD,FOOUSD`: one unknown pair fails the whole read |
| `markets_nasdaq_watchlist.json` | `https://api.nasdaq.com/api/quote/watchlist?symbol=aapl%7Cstocks&symbol=aapl%7Cetf&symbol=spy%7Cstocks&symbol=spy%7Cetf&symbol=brk.b%7Cstocks&symbol=brk.b%7Cetf&symbol=comp%7Cindex`: each symbol asked as a stock and as an ETF, since Nasdaq answers only the right one; prices are text (`"$355.63"`, `"25,466.19"`) |

Not committed: Stooq's CSV quotes (`https://stooq.com/q/l/?s=aapl.us&f=sd2t2ohlcv&h&e=csv`)
answered 404 and its download page a JavaScript check, Coinbase's
`/products/BTC-USD/stats` answers one product a read, and CoinGecko's
keyless `simple/price` answered but names coins by id (`bitcoin`), not
symbol.

Flight Tracker, recorded 2026-11-12 around 04:00 UTC with a `curl/8.0`
User-Agent, around JFK (40.64, -73.78) and O'Hare (41.98, -87.90). Each
file is the whole answer as sent:

| File | Source |
| --- | --- |
| `flights_adsbfi_jfk.json` | `opendata.adsb.fi/api/v3/lat/40.64/lon/-73.78/dist/25`: 57 aircraft, 34 of them on the ground (`"alt_baro":"ground"`), callsigns like `00000000` and `.N950JT` (29,321 bytes) |
| `flights_adsblol_jfk.json` | `api.adsb.lol/v2/point/40.64/-73.78/25`, seconds later: the same shape, no `desc`, `ownOp` or `year` (25,284 bytes) |
| `flights_readsb_ord.json` | `opendata.adsb.fi/api/v2/lat/41.98/lon/-87.90/dist/10`: readsb's own API shape (`now` first, then `aircraft`, `resultCount`), as a receiver's `?circle=` answers (12,916 bytes) |
| `flights_adsbfi_empty.json` | `opendata.adsb.fi/api/v3/lat/0/lon/-140/dist/10`: open ocean, `"ac":[]` |
| `flights_routeset_jfk.json` | `POST http://adsb.im/api/0/routeset` for eight callsigns from the JFK read: plausible and implausible routes and one unknown (5,569 bytes) |
| `flights_routeset_unknown.json` | The same for two unknown callsigns, NetJets (answered `null`), and two airline flights |
| `flights_routeset_legs.json` | UAL755's four-stop route (RNO-SFO-IAD-BOS), DAL2064 and FIN16 |
| `flights_routeset_far.json` | Positions far from the routes: `plausible` false |
| `flights_adsbdb_ual755.json`, `flights_adsbdb_jbu1407.json` | `api.adsbdb.com/v0/callsign/<callsign>`: one origin and destination, no plausible flag |
| `flights_adsbdb_aal1070.json` | adsbdb's route for AAL1070 is DFW-TPA while the plane was over New York (adsb.im had CLT-LGA) |
| `flights_adsbdb_unknown.json` | adsbdb's 404 body for an unknown callsign |
| `flights_fr24_nyc.json` | `data-cloud.flightradar24.com/zones/fcgi/feed.js?bounds=41.2,40.2,-74.6,-73.5&...&gnd=0&air=1&stats=0` around New York, 2026-11-12: `full_count`, `version`, then 34 flights, each an array (hex, lat, lon, track, altitude, speed, squawk, radar, type, registration, timestamp, origin, destination, flight number, on ground, vertical speed, callsign, a flag, airline). Some have one end of their route or none (4,502 bytes) |

tar1090's and PiAware's `aircraft.json` have readsb's shape without `dst`,
`dir`, `t` and `r`; `test_flights.cpp` strips those from
`flights_readsb_ord.json` rather than keeping a separate file. adsb.im's
routeset answers 403 over https unless approved; over plain http it
answered these.

Weather, recorded 2026-11-14 around 04:30 UTC with the project's User-Agent,
each with the exact query `weather.cpp` builds (homes rounded to 0.01 degree):
South Lake Tahoe (38.94, -119.98) under a Winter Storm Warning, Seattle
(47.61, -122.33) in rain, London (51.51, -0.13) and New Delhi (28.61, 77.21).
Each file is the whole answer as sent. MET Norway's backup is
`met_vegas.json`, above. The radar images used for the review renders are
not committed.

| File | Source |
| --- | --- |
| `weather_om_tahoe.json`, `weather_om_seattle.json`, `weather_om_london.json`, `weather_om_delhi.json` | `api.open-meteo.com/v1/forecast?...&timezone=auto&timeformat=unixtime&forecast_days=7&forecast_hours=24`: now, 24 hours and 7 days, times as Unix seconds |
| `weather_aq_tahoe.json`, `weather_aq_seattle.json`, `weather_aq_delhi.json` | `air-quality-api.open-meteo.com/v1/air-quality?...&current=us_aqi,pm2_5,us_aqi_pm2_5,...`: AQI 41 (mostly ozone), 68 and 190 (mostly PM2.5) |
| `weather_nws_tahoe.json` | `api.weather.gov/alerts/active?point=38.94,-119.98` (geo+json): one Winter Storm Warning, ending 2026-11-14T10:00:00-08:00 |
| `weather_nws_reno.json` | The same at 39.53, -119.81: a Wind Advisory that ended 2026-11-13T22:00:00-08:00 |
| `weather_nws_seattle.json` | The same at 47.61, -122.33: no alerts |
| `weather_nws_outside.json` | The same for London: the NWS's 400, "out of bounds" |
| `weather_rainviewer.json` | `api.rainviewer.com/public/weather-maps.json`: the host and 13 past radar frames, 10 minutes apart |

Creator Stats, hand-made in the shape each service documents, for
placeholder accounts (no real channel's figures). YouTube's counts are text
and its errors carry a reason; the others' counts are numbers.

| File | Shape of |
| --- | --- |
| `creators_youtube_channel.json` | `youtube.googleapis.com/youtube/v3/channels?part=statistics&fields=items%2Fstatistics&forHandle=...`: one channel's subscribers, views and videos |
| `creators_youtube_hidden.json` | The same for a channel that hides its subscriber count |
| `creators_youtube_empty.json` | The same for a handle no channel has: no `items` |
| `creators_youtube_badkey.json` | HTTP 400: `API_KEY_INVALID` in `details` |
| `creators_youtube_quota.json` | HTTP 403: `quotaExceeded` |
| `creators_youtube_apioff.json` | HTTP 403: `accessNotConfigured`, `SERVICE_DISABLED` |
| `creators_youtube_blocked.json` | HTTP 403: `API_KEY_SERVICE_BLOCKED`, a key restricted to other APIs |
| `creators_bluesky_profile.json` | `public.api.bsky.app/xrpc/app.bsky.actor.getProfile?actor=example.bsky.social` |
| `creators_bluesky_notfound.json` | HTTP 400 for a handle no one has |
| `creators_mastodon_lookup.json` | `<server>/api/v1/accounts/lookup?acct=example` |
| `creators_mastodon_notfound.json` | HTTP 404 for an unknown account |
| `creators_github_user.json` | `api.github.com/users/example-user` |
| `creators_github_repo.json` | `api.github.com/repos/example-org/example-repo` |
| `creators_github_notfound.json` | HTTP 404 |
