#!/usr/bin/env python3
"""Picks panel renders and page screenshots for the docs and makes them small.

    make -C tests review REVIEW_DIR=<r> REVIEW_FONTS=<spleen BDFs>
    make -C tests board BOARD_DIR=<b> ESPHOME=<esphome>
    (cd tests/web && SHOTS_DIR=<s> npm run shots)
    python3 scripts/docs_media.py --review-dir <r> --board-dir <b> --shots-dir <s> [--post-dir <dir>]

Panel stills become optimized PNGs at 4 px a LED with a dark gap, and
animations looping GIFs, in docs/wiki/src/assets/panel. Page screenshots
become palette PNGs under 200 KB in docs/wiki/src/assets/page.
docs/wiki/src/assets/media.json lists every file with its alt text, what
it shows, how it differs from a real panel and the docs page and heading
it is meant for. With --post-dir, MP4s of the animations and 2x copies of
the hero stills go there too. A full run removes files no row makes.
Needs ffmpeg and Pillow. Add a picture with one row in MEDIA.
"""

import argparse
import glob
import json
import math
import os
import re
import shutil
import subprocess
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ASSETS = os.path.join(ROOT, "docs", "wiki", "src", "assets")

# What every render of a kind leaves out
NOTES = {
    "board": "Team badges with the abbreviation stand in for team logos, which are never drawn here.",
    "splash": "Team badge in place of the team logo; no fireworks behind the splash.",
    "play": "The Try it kit: the SAMPLE caption and made-up teams.",
    "course": "Stand-in names in the caption; the panel shows the golfer's or driver's own.",
    "field": "The Try it sample game: HOME, AWAY and SAMPLE.",
    "boot": "Text lines are drawn with the panel's fonts where LVGL would place them; the QR codes are real.",
    "weather": "Sample forecast for South Lake Tahoe; labels drawn with the panel's fonts.",
    "radar": "A made-up storm and made-up town names; the panel shows real radar images and places.",
    "f1": "Rows use the firmware's layout; labels drawn with the panel's fonts.",
    "lb": "Past events from the test fixtures; labels drawn with the panel's fonts.",
    "markets": "Made-up quotes; the logo spots stay blank, as on a panel before its logos load.",
    "flights": "Sample planes and made-up towns; the airline's code in red stands in for its logo.",
    "page": "The device page against the test mock; team logos left blank.",
    "racelogo": "Each chip or badge shows its code or number, as before the series' own logo loads; "
    "logos are never drawn here.",
    "creators": "Placeholder accounts and made-up counts; labels drawn with the panel's fonts.",
}


def panel_size(name):
    m = re.search(r"(\d+)x(\d+)", name)
    return (int(m.group(1)), int(m.group(2))) if m else None


class Row:
    def __init__(self, kind, src, name, alt, shows, where, note=None, hero=False, crop=None, panel=None):
        self.kind, self.src, self.name, self.alt, self.shows = kind, src, name, alt, shows
        self.where = [w.split("#", 1) for w in ([where] if isinstance(where, str) else where)]
        self.note, self.hero, self.crop = note, hero, crop
        self.panel = panel or panel_size(src)


def R(src, name, alt, shows, where, note, **kw):
    """A review render."""
    return Row("review", src, name, alt, shows, where, NOTES.get(note, note), **kw)


def B(src, name, alt, shows, where, note="board", **kw):
    """A board render."""
    return Row("board", src, name, alt, shows, where, NOTES.get(note, note), **kw)


def S(src, name, alt, shows, where, note="page"):
    """A device page screenshot."""
    return Row("shot", src, name, alt, shows, where, NOTES.get(note, note))


FB, BB, BK, HK, SC = ("using/football.md", "using/baseball.md", "using/basketball.md", "using/hockey.md",
                      "using/soccer.md")
SZ, PM, DP, SET = "using/panel-sizes.md", "help/panel-messages.md", "using/device-page.md", "get-started/setup.md"
G, N, CR = "using/golf.md", "using/racing.md", "using/creator-stats.md"
ONLINE = SET + "#What the panel shows once it's online"

MEDIA = [
    # Live boards (real LVGL and board code)
    B("football_128x64.png", "football-live-128x64", "Live football board on a 128x64 panel",
      "BUF 3, MIN 0, 8:44 2nd, 2nd & 5, the gold possession line, records, timeout pips and the ticker.",
      [FB + "#During the game", "index.mdx#", SZ + "#Wide: 128x64"], hero=True),
    B("football_64x64.png", "football-live-64x64", "Live football board on one 64x64 panel",
      "Badges side by side, the clock in the middle and the scores under it, ticker along the bottom.",
      [FB + "#During the game", SZ + "#Single: 64x64"]),
    B("football_256x64.png", "football-live-256x64", "Live football board across four panels",
      "The board spread across 256x64: badges at the ends, scores and clock in the middle.",
      [FB + "#During the game", SZ + "#Three or four wide: 192x64 and 256x64"]),
    B("football_192x64.png", "football-live-192x64", "Live football board across three panels",
      "The board spread across 192x64.", [FB + "#During the game", SZ + "#Three or four wide: 192x64 and 256x64"]),
    B("football_pre_128x64.png", "football-pregame-128x64", "Next-game card before kickoff",
      "CHI at ATL: Today, 12:00 PM in place of the score, records under the badges, odds in the ticker.",
      [FB + "#Before the game", "using/modes.md#My team"]),
    B("football_pre_64x64.png", "football-pregame-64x64", "Next-game card on one 64x64 panel",
      "Today and 12:00 PM under the two badges.", [FB + "#Before the game", "using/modes.md#My team"]),
    B("baseball_128x64.png", "baseball-live-128x64", "Live baseball board on a 128x64 panel",
      "Top 7th, the 2-1 count, the diamond with second base lit, 2 OUT, and the batting team's gold line.",
      BB + "#During the game", hero=True),
    B("baseball_64x64.png", "baseball-live-64x64", "Live baseball board on one 64x64 panel",
      "The inning above the scores, the diamond between them and the count in the ticker.",
      BB + "#During the game"),
    B("baseball_final_128x64.png", "baseball-final-128x64", "Final baseball score",
      "CHW 3, CLE 9 with records; the ticker leads with Final and the line score.", BB + "#The final"),
    B("basketball_128x64.png", "basketball-live-128x64", "Live basketball board on a 128x64 panel",
      "IND 74, MIN 73, 8:27 3rd, records under the badges, the last play in the ticker.",
      BK + "#During the game"),
    B("basketball_64x64.png", "basketball-live-64x64", "Live basketball board on one 64x64 panel",
      "The clock above the scores under the two badges.", BK + "#During the game"),
    B("basketball_final_128x64.png", "basketball-final-128x64", "Final basketball score",
      "IND 123, MIN 112 with records, Final in the ticker.", BK + "#The final"),
    B("hockey_128x64.png", "hockey-live-128x64", "Live hockey board on a 128x64 panel",
      "WPG 0, COL 0, 3:21 1st, records in W-L-OT, the last play in the ticker.", HK + "#During the game"),
    B("hockey_64x64.png", "hockey-live-64x64", "Live hockey board on one 64x64 panel",
      "The period clock above the scores under the two badges.", HK + "#During the game"),
    B("soccer_128x64.png", "soccer-live-128x64", "Live soccer board on a 128x64 panel",
      "BRA 1, MIR 1 at 90', W-D-L records, the latest goal row and a red-card mark.",
      SC + "#During the match"),
    B("soccer_64x64.png", "soccer-live-64x64", "Live soccer board on one 64x64 panel",
      "The match minute above the scores, goals in the ticker.", SC + "#During the match"),
    B("golf_128x64.png", "golf-leaderboard-128x64", "Golf leaderboard during a round",
      "TOTO Japan Classic, Round 3 in green, six rows with place, name, red to par and holes played.",
      "using/golf.md#During a round", note=None),
    B("golf_64x64.png", "golf-leaderboard-64x64", "Golf leaderboard on one 64x64 panel",
      "Round 3 on top, six rows of place, name and score.", "using/golf.md#During a round",
      note=None),
    B("racing_128x64.png", "racing-order-128x64", "Race running order during a session",
      "US GP, Lap 34/56 in green, six rows with position, name, car number and gap.",
      "using/racing.md#During a session", note=None),
    B("racing_64x64.png", "racing-order-64x64", "Race running order on one 64x64 panel",
      "Lap 34/56 on top and six rows of position and name.", "using/racing.md#During a session",
      note=None),
    B("clock_128x64.png", "clock-card-128x64", "Clock with the next game on a 128x64 panel",
      "7:00 AM in team blue over Next: at ATL / Sun 12:00 PM, a game this week.",
      ["using/modes.md#When nothing is on: the idle display", "using/brightness-and-clock.md#The off-season clock",
       "help/faq.md#My team's season is over. What does the panel show?"],
      note="Between seasons the next game shows its date in place of the day."),
    B("clock_64x64.png", "clock-card-64x64", "Clock with the date on one 64x64 panel",
      "The time in team blue, the date under it and the next game in the ticker.",
      ["using/modes.md#When nothing is on: the idle display", "using/brightness-and-clock.md#The off-season clock"], note=None),
    # Scoring splashes, one per sport
    B("touchdown_128x64.png", "splash-touchdown-128x64", "Touchdown splash on a 128x64 panel",
      "The team's badge tile, +6 and TOUCHDOWN! in team blue.", [FB + "#Scoring splashes", SZ + "#Splashes"],
      note="splash", hero=True),
    B("touchdown_64x64.png", "splash-touchdown-64x64", "Touchdown splash on one 64x64 panel",
      "Badge and +6 on top, TOUCHDOWN! under them.", SZ + "#Splashes", note="splash"),
    B("touchdown_256x64.png", "splash-touchdown-256x64", "Touchdown splash across four panels",
      "Badge at the left, TOUCHDOWN! in the middle, +6 at the right.", SZ + "#Splashes", note="splash"),
    B("touchdown_128x128.png", "splash-touchdown-128x128", "Touchdown splash on a 2x2 panel",
      "The splash covering all four panels: badge, TOUCHDOWN! and +6 stacked.", SZ + "#Splashes", note="splash"),
    B("field_goal_128x64.png", "splash-field-goal-128x64", "Field goal splash",
      "Badge tile and +3 over FIELD GOAL! on a filled team-color background.", FB + "#Scoring splashes",
      note="Team badge in place of the team logo; a field goal has no fireworks."),
    B("baseball_run_128x64.png", "splash-run-128x64", "Run splash in baseball",
      "Badge tile and +1 over RUN! on a filled team-color background.",
      BB + "#Runs, home runs, grand slams and walk-offs",
      note="Team badge in place of the team logo; a single run has no fireworks."),
    B("goal_128x64.png", "splash-goal-128x64", "Hockey goal splash",
      "Badge tile, +1 and GOAL! in team blue.", HK + "#Goal splashes", note="splash"),
    # The board's own animations and ticker
    B("touchdown_anim_128x64.gif", "touchdown-128x64", "A touchdown: the run play, then the splash",
      "J.COOK 6 YD TD RUN with BUF 9 +6 over the play animation, then the TOUCHDOWN! splash.",
      ["index.mdx#", FB + "#Play animations", FB + "#Scoring splashes"], note="splash"),
    B("touchdown_anim_256x64.gif", "touchdown-256x64", "A touchdown across four panels",
      "The same run play over the wide field, then the splash spread across 256x64.", FB + "#Play animations",
      note="splash"),
    B("ticker_128x64.gif", "ticker-128x64", "The ticker scrolling under a live board",
      "Ball on BUF 6 and the last play scrolling along the bottom of the board.",
      ["using/ticker.md#What it shows"]),
    # The second area beside or under the game
    B("area_scores_256x64.png", "second-area-scores-256x64", "Today's scores beside the game on four panels",
      "The game on the left half, an NBA final in the second area with its own ticker and tag.",
      [SZ + "#The second area", "using/ticker.md#The second area's ticker"]),
    B("area_team_256x64.png", "second-area-team-256x64", "A second team's game beside the first",
      "The football game on the left half and a live hockey game on the right.", SZ + "#The second area"),
    B("area_clock_128x128.png", "second-area-clock-128x128", "Clock and date under the game on a 2x2 panel",
      "The board on the top half; the clock, date and big ticker on the bottom half.",
      [SZ + "#Two rows of two: 128x128", SZ + "#The second area"]),
    B("area_team_128x128.png", "second-area-team-128x128", "Two games on a 2x2 panel",
      "The football game on top and a second team's hockey game below.", SZ + "#The second area"),
    # Play animations (the Try it kit)
    R("anim_pass_128x64_navy.gif", "play-pass-128x64", "Touchdown pass animation on a 128x64 panel",
      "24 YD TD PASS: the throw, the catch in the end zone, the celebration.", FB + "#Play animations", "play"),
    R("anim_pass_256x64_navy.gif", "play-pass-256x64", "Touchdown pass animation across four panels",
      "The pass play over the longer field of 256x64.", [FB + "#Play animations", SZ + "#Splashes"], "play"),
    R("anim_pass_64x64_navy.gif", "play-pass-64x64", "Touchdown pass animation on one 64x64 panel",
      "The pass play on one panel, the caption in bigger letters.", FB + "#Play animations", "play"),
    R("anim_run_128x64_navy.gif", "play-run-128x64", "Rushing touchdown animation on a 128x64 panel",
      "12 YD TD RUN: the runner breaks a tackle and scores.", FB + "#Play animations", "play"),
    R("anim_fg_128x64_navy.gif", "play-field-goal-128x64", "Field goal animation on a 128x64 panel",
      "47 YD FIELD GOAL: snap, kick, the rusher's leap and IT'S GOOD!", FB + "#Play animations", "play"),
    R("anim_fg_256x64_navy.gif", "play-field-goal-256x64", "Field goal animation across four panels",
      "The field goal on the wide field.", FB + "#Play animations", "play"),
    R("anim_hr_128x64_navy.gif", "play-home-run-128x64", "Home run animation on a 128x64 panel",
      "2-RUN HOME RUN 410 FT CENTER: pitch, swing, the ball over the wall, the outfielder's leap.",
      BB + "#Runs, home runs, grand slams and walk-offs", "play"),
    R("anim_hr_256x64_navy.gif", "play-home-run-256x64", "Home run animation across four panels",
      "The home run over the wider outfield.", BB + "#Runs, home runs, grand slams and walk-offs", "play"),
    R("anim_soccer_128x64_navy.gif", "play-soccer-goal-128x64", "Soccer goal animation on a 128x64 panel",
      "The shot, the diving keeper, the net bulging, the knee slide and GOOOOAAALLL.",
      SC + "#Goal animation", "play"),
    R("anim_soccer_256x64_navy.gif", "play-soccer-goal-256x64", "Soccer goal animation across four panels",
      "The goal with the longer GOOOOAAALLL of a 4-wide panel.", SC + "#Goal animation", "play"),
    R("anim_hockey_128x64_navy.gif", "play-hockey-goal-128x64", "Hockey goal animation on a 128x64 panel",
      "The slap shot, the net shaking, the red light and GOOOOAAALLL growing.", HK + "#Goal animation", "play"),
    R("anim_hockey_64x64_navy.gif", "play-hockey-goal-64x64", "Hockey goal animation on one 64x64 panel",
      "The goal on one panel with the shorter GOOOAL.", HK + "#Goal animation", "play"),
    R("anim_hockey_128x128_navy.gif", "play-hockey-goal-128x128", "Hockey goal animation on a 2x2 panel",
      "The goal with double-size letters across four panels.", HK + "#Goal animation", "play"),
    # Field view and Game details samples
    R("field_try_sample_128x64.gif", "field-view-128x64", "Field view on a 128x64 panel",
      "Scores on top, the field with the ball, the blue line of scrimmage and the yellow line to gain.",
      [FB + "#Field view", SZ + "#Field view"], "field"),
    R("field_try_sample_64x64.gif", "field-view-64x64", "Field view on one 64x64 panel",
      "Scores above a shorter field, down and distance under it.", [FB + "#Field view", SZ + "#Field view"], "field"),
    R("field_try_sample_256x64.gif", "field-view-256x64", "Field view across four panels",
      "The whole field with yard numbers, scores at both ends.", [FB + "#Field view", SZ + "#Field view"], "field"),
    R("field_try_sample_128x64_large.gif", "field-view-large-text-128x64", "Field view with Large text",
      "The same Field view with the bigger ticker letters.", "using/ticker.md#Text size", "field"),
    R("detail_try_sample_128x64.gif", "game-details-128x64", "Game details as the second area shows them",
      "Down and distance, the field, the drive (6 plays, 41 yards, 3:12) and the win chances.",
      [FB + "#Field view", SZ + "#The second area"], "field"),
    # Start-up, setup and Wi-Fi screens
    R("boot_startup_128x64.png", "startup-128x64", "Start-up screen with Apollo and the progress bar",
      "Apollo the dog beside APOLLO PULSE, the progress bar and Starting.",
      [SET + "#Plug it in", PM + "#While it starts and sets up", "help/faq.md#Is Apollo Automation Pulse the Game Day Scoreboard?"],
      "boot", hero=True),
    R("boot_startup_64x64.gif", "startup-64x64", "Start-up on one 64x64 panel",
      "Apollo and the words taking turns while the bar fills.", [SET + "#Plug it in", PM + "#While it starts and sets up"],
      "boot"),
    R("boot_startup_256x64.png", "startup-256x64", "Start-up screen across four panels",
      "Apollo at the left end and the words beside him.", PM + "#While it starts and sets up", "boot"),
    R("boot_startup_128x128.png", "startup-128x128", "Start-up screen on a 2x2 panel",
      "Apollo in the middle of the top half, the words below.", PM + "#While it starts and sets up", "boot"),
    R("boot_setup_128x64.png", "setup-qr-128x64", "Setup screen: join the hotspot, then open 192.168.4.1",
      "The code on the left; 1 Join Wi-Fi, Apollo Pulse 2f6a70, 2 Open 192.168.4.1 or scan the code on the right.",
      [SET + "#Plug it in", "using/wifi.md#Adding a network", PM + "#While it starts and sets up",
       "get-started/index.md#From the box to your team"], "boot", hero=True),
    R("boot_setup_256x64.png", "setup-qr-256x64", "Setup screen across four panels",
      "Apollo, the code and the two setup steps across 256x64.", PM + "#While it starts and sets up", "boot"),
    R("boot_setup_64x64.png", "setup-64x64", "Setup card on one 64x64 panel",
      "1 Join Wi-Fi, Apollo Pulse 2f6a70, 2 Scan or open 192.168.4.1, with the code at the bottom.",
      [SET + "#Plug it in", PM + "#While it starts and sets up"], "boot"),
    R("boot_setup_starting_128x64.png", "setup-starting-128x64", "Setup starting the hotspot",
      "SETUP, Starting hotspot beside Apollo.", PM + "#While it starts and sets up", "boot"),
    R("boot_joining_128x64.png", "joining-128x64", "Joining the home Wi-Fi",
      "JOINING and the network's name beside Apollo.", [SET + "#Use the panel's hotspot", PM + "#While it starts and sets up"],
      "boot"),
    R("boot_connecting_128x64.png", "connecting-128x64", "Connecting to the home Wi-Fi",
      "Connecting and the network's name beside Apollo.", PM + "#While it starts and sets up", "boot"),
    R("boot_cant_join_128x64.png", "cant-join-128x64", "Can't join the Wi-Fi, with the setup steps",
      "Can't join, then the hotspot's name, 192.168.4.1 and the code.",
      [PM + "#While it starts and sets up", "help/troubleshooting.md#The panel won't join my Wi-Fi"], "boot"),
    R("boot_wifi_lost_128x64.png", "wifi-lost-128x64", "Wi-Fi lost, reconnecting",
      "Wi-Fi lost, reconnecting beside Apollo.", [SET + "#New router or Wi-Fi password", PM + "#When the Wi-Fi is the problem",
                                                    "using/wifi.md#When Wi-Fi drops"], "boot"),
    R("boot_wifi_lost_fix_128x64.png", "wifi-lost-fix-128x64", "Wi-Fi lost, with the setup steps",
      "Wi-Fi lost, then the hotspot's name, 192.168.4.1 and the code.", [SET + "#New router or Wi-Fi password",
                                                                       PM + "#When the Wi-Fi is the problem",
                                                                       "help/troubleshooting.md#The panel says Wi-Fi lost"],
      "boot"),
    R("boot_signin_128x64.png", "wifi-sign-in-128x64", "Wi-Fi needs a sign-in",
      "Wi-Fi needs sign-in, use home or a hotspot, beside the code for the device page.",
      [SET + "#Use 2.4 GHz Wi-Fi", PM + "#When the Wi-Fi is the problem"], "boot"),
    R("boot_unplug_128x64.png", "unplug-rejoin-128x64", "Unplug it to rejoin saved Wi-Fi",
      "The setup code beside Unplug it to rejoin saved Wi-Fi.",
      [SET + "#The panel remembers up to five networks", PM + "#While it starts and sets up"], "boot"),
    R("boot_connected_new_128x64.png", "device-page-qr-128x64", "To set it up, open the panel's address or scan the code",
      "The code for the device page beside To set it up, open 192.168.1.50, or scan the code on the same Wi-Fi.",
      [ONLINE, "get-started/index.md#From the box to your team"],
      "boot", hero=True),
    R("boot_connected_64x64.png", "connected-64x64", "The panel's address on one 64x64 panel",
      "APOLLO PULSE, To control it, scan or open 192.168.1.50, with the code at the bottom.",
      [ONLINE, PM + "#While it starts and sets up"], "boot"),
    R("boot_connected_256x64.png", "connected-256x64", "The panel's address across four panels",
      "To control it, open 192.168.1.50, or scan the code, or gameday-2f6a70.local.",
      [ONLINE, "using/wifi.md#The panel's address"], "boot"),
    R("boot_looking_128x64.png", "looking-up-scores-128x64", "Looking up scores",
      "Looking up scores beside Apollo once the panel is online.", [ONLINE, PM + "#While it starts and sets up"], "boot"),
    R("boot_address_128x64.png", "button-address-128x64", "The address shown while the button is pressed",
      "To control it, open 192.168.1.50, or scan the code on the same Wi-Fi.",
      ["using/buttons-and-resets.md#Presses and holds", PM + "#When you hold the button"], "boot"),
    R("boot_updating_128x64.png", "updating-128x64", "Updating: keep it plugged in",
      "Updating, Keep it plugged in, Back in a minute.", ["using/updates.md#Installing an update", PM + "#During an update"],
      "boot"),
    R("boot_updating_64x64.png", "updating-64x64", "Updating on one 64x64 panel", "The update message on one panel.",
      PM + "#During an update", "boot"),
    R("boot_updating_256x64.png", "updating-256x64", "Updating across four panels", "Apollo beside the update message.",
      ["using/updates.md#Installing an update", PM + "#During an update"], "boot"),
    R("boot_updating_128x128.png", "updating-128x128", "Updating on a 2x2 panel", "Apollo above the update message.",
      PM + "#During an update", "boot"),
    # Weather pages and their turns
    R("weather_now_128x64.png", "weather-now-128x64", "Weather now: temperature, sky and wind",
      "31 degrees over the lake on a cloudy night, then Cloudy, the high, low, feels-like, wind and humidity; "
      "a warning in the ticker.",
      "using/weather.md#What the panel shows", "weather", hero=True),
    R("weather_now_64x64.png", "weather-now-64x64", "Weather now on one 64x64 panel",
      "The temperature on the night scene over the sky in words, the high, low, humidity and feels-like.",
      "using/weather.md#What the panel shows", "weather"),
    R("weather_now_128x128.png", "weather-now-128x128", "Weather now filling a 2x2 panel",
      "The temperature with the high and low on a taller scene, over the sky in words and a table of feels-like, "
      "wind, sunrise, sunset and air.",
      "using/weather.md#What the panel shows", "weather"),
    R("wxscene_storm_128x64.gif", "weather-scene-storm-128x64", "A thunderstorm over a city on the Now page",
      "Rain leaning in the wind over a skyline, and a lightning strike with its flash.",
      "using/weather.md#What the panel shows",
      "Sample weather with a city picked for the scenery; labels drawn with the panel's fonts."),
    R("wxscene_sunset_coast_128x64.png", "weather-scene-coast-128x64", "A clear evening on the coast",
      "A low sun over the sea with its path on the water and a cloud lit gold.",
      "using/weather.md#What the panel shows",
      "Sample weather with a coast and sunset picked for the scenery; labels drawn with the panel's fonts."),
    R("wxscene_snow_night_128x64.png", "weather-scene-snow-128x64", "Snow at night in the mountains",
      "Flakes falling past snowy peaks, pines with white tips and snow on the ground.",
      "using/weather.md#What the panel shows",
      "Sample weather with mountains picked for the scenery; labels drawn with the panel's fonts."),
    R("wxscene_fog_64x64.png", "weather-scene-fog-64x64", "Fog on one 64x64 panel",
      "Grey bands of fog drifting over the hills.",
      "using/weather.md#What the panel shows",
      "Sample weather with hills picked for the scenery; labels drawn with the panel's fonts."),
    R("weather_hourly_128x64.png", "weather-hourly-128x64", "Hourly forecast with a bar for each hour",
      "Six times with small pictures and temperatures over a bar an hour, colored by temperature, under a lit "
      "curve, and the chances below.",
      "using/weather.md#What the panel shows", "weather"),
    R("weather_hourly_256x64.png", "weather-hourly-256x64", "Hourly forecast across four panels",
      "A day of hourly bars across 256x64.", "using/weather.md#What the panel shows", "weather"),
    R("weather_hourly_128x128.png", "weather-hourly-128x128", "Hourly forecast filling a 2x2 panel",
      "The next 24 hours as tall bars, the temperature over them every four hours.",
      "using/weather.md#What the panel shows", "weather"),
    R("weather_daily_128x64.png", "weather-daily-128x64", "Daily forecast with the week's range bars",
      "Five days, each with a picture, the low and the high either side of a bar in cool to warm colors, and the "
      "chance.", "using/weather.md#What the panel shows", "weather"),
    R("weather_daily_256x64.png", "weather-daily-256x64", "Daily forecast across four panels",
      "Seven days in two columns of range bars.", "using/weather.md#What the panel shows", "weather"),
    R("weather_air_128x64.png", "weather-air-128x64", "Air quality",
      "A band of sky, the scale of bands with a marker, and air quality 41, Good, in its band's color.",
      "using/weather.md#What the panel shows", "weather"),
    R("weather_air_256x64.png", "weather-air-256x64", "Air quality across four panels",
      "The number beside the full scale of bands.", "using/weather.md#What the panel shows", "weather"),
    R("wxpage_air_unhealthy_128x64.png", "weather-air-unhealthy-128x64", "Unhealthy air on the Air quality page",
      "A hazy, rust-colored sky over the scale, the marker in the red band, and 176, Unhealthy.",
      "using/weather.md#What the panel shows", "Sample reading; labels drawn with the panel's fonts."),
    R("wxpage_alert_thunder_128x64.gif", "weather-warning-storm-128x64", "A thunderstorm warning with its scene",
      "Rain and lightning over a city in a band above Severe Thunderstorm Warning and when it ends.",
      "using/weather.md#What the panel shows",
      "A sample warning with a city picked for the scenery; labels drawn with the panel's fonts."),
    R("weather_alerts_128x64.png", "weather-warning-128x64", "A weather warning page",
      "Snow falling in a band over a red stripe, Winter Storm Warning, until 10a Sat and its first words, and the "
      "warning in red in the ticker.",
      ["using/weather.md#What the panel shows", "using/weather.md#Warnings in the ticker",
       "using/ticker.md#Weather warnings"], "weather"),
    R("weather_turns_128x64.gif", "weather-pages-128x64", "Weather pages taking turns",
      "Warning, now, hours, days, radar and air quality in turn (2.5 s each here).",
      "using/weather.md#What the panel shows",
      "Sample forecast; pages held 2.5 s each, shorter than on a panel; the radar page shows its map before rain loads."),
    R("radar_128x64_rain.png", "weather-radar-128x64", "The weather radar page",
      "The radar map with the time, the 25mi ring, roads and a storm cell.", "using/weather.md#What the panel shows",
      "radar"),
    # F1 cards and a live order
    R("f1_live_128x64.png", "f1-live-128x64", "F1 running order during a race",
      "US GP, Lap 34/56, six drivers in team colors with pit stops and gaps.", "using/f1.md#During a session", "f1",
      hero=True),
    R("f1_live_64x64.png", "f1-live-64x64", "F1 running order on one 64x64 panel",
      "Driver codes and gaps in team colors.", "using/f1.md#During a session", "f1"),
    R("f1_turns_128x64.gif", "f1-cards-128x64", "F1 cards taking turns",
      "Next session, circuit, weather, drivers, constructors and the last race in turn.",
      "using/f1.md#Between sessions", "Cards held 2.5 s each here, not the panel's times."),
    R("f1_next_128x64.png", "f1-next-128x64", "F1: the next session and its countdown",
      "Las Vegas GP sessions with days and times and the 7d 20h countdown.", "using/f1.md#Between sessions", "f1"),
    R("f1_circuit_128x64.png", "f1-circuit-128x64", "F1: the circuit's outline and facts",
      "Las Vegas Street Circuit: length, laps, turns and lap record beside its outline.",
      "using/f1.md#Between sessions", "f1"),
    R("f1_circuit_64x64.png", "f1-circuit-64x64", "F1 circuit on one 64x64 panel", "The outline filling the panel.",
      "using/f1.md#Between sessions", "f1"),
    R("f1_drivers_128x64.png", "f1-drivers-128x64", "F1 drivers' standings",
      "Six drivers in team colors with wins and points.", "using/f1.md#Between sessions", "f1"),
    R("f1_constructors_128x64.png", "f1-constructors-128x64", "F1 constructors' standings",
      "Six teams in their colors with wins and points.", "using/f1.md#Between sessions", "f1"),
    R("f1_last_race_128x64.png", "f1-last-race-128x64", "F1: the last race's results",
      "Brazilian GP top six with points and gaps.", "using/f1.md#Between sessions", "f1"),
    R("f1_weather_128x64.png", "f1-weather-128x64", "F1: the weather at the track",
      "Clear sky, air temperature, rain chance and wind at Las Vegas over a night scene of that sky.",
      "using/f1.md#Between sessions", "f1"),
    R("f1_next_128x128.png", "f1-next-128x128", "F1 sessions filling a 2x2 panel",
      "The big countdown over the session list and the circuit's name.", "using/f1.md#Between sessions", "f1"),
    R("f1_circuit_256x64.png", "f1-circuit-256x64", "F1 circuit across four panels",
      "Facts in the middle and the outline to the right.", "using/f1.md#Sizes and layouts", "f1"),
    R("f1_live_128x64.gif", "f1-track-128x64", "F1 running order beside the circuit with the cars going round",
      "US GP over a green band lit 34 laps of 56, Austin's outline with ten cars in team colors on the left, "
      "codes, team bars and gaps on the right.", "using/f1.md#During a session", "f1"),
    R("f1_live_128x128.png", "f1-track-128x128", "F1 running order under the circuit on a 2x2 panel",
      "The circuit across the top, the cars parked in order behind the line, seven rows with team bars under it.",
      "using/f1.md#During a session", "f1"),
    R("f1_live_256x64.png", "f1-track-256x64", "F1 running order with gap bars and the circuit across four panels",
      "The full table with team bars, each gap to the leader as a bar in team color, the circuit on the right.",
      "using/f1.md#During a session", "f1"),
    R("f1_track_64x64.png", "f1-track-64x64", "F1 track turn on one 64x64 panel",
      "Lap 34/56 on the band over Austin's outline and the cars.", "using/f1.md#During a session", "f1"),
    R("f1_drivers_128x64.png", "f1-standings-bars-128x64", "F1 drivers' standings with points bars",
      "Three drivers, each with a chip in the team's color, their points and a points bar under the row.",
      "using/f1.md#Between sessions", "racelogo"),
    R("f1_circuit_128x64.png", "f1-circuit-track-128x64", "F1 circuit card with the pace marker",
      "Las Vegas Street Circuit's facts on the left, its track with red and white kerbs on the right.",
      "using/f1.md#Between sessions", "f1"),
    # Golf and NASCAR displays
    R("golf_live_128x64.png", "golf-display-live-128x64", "Golf display leaderboard with a followed golfer in the last row",
      "TOTO Japan, Round 3, five leaders and 15 Wannasaen in gold in the last row.", G + "#What it shows", "lb"),
    R("golf_live_64x64.png", "golf-display-live-64x64", "Golf display leaderboard on one 64x64 panel",
      "Round 3 over six rows of place, name and score, the followed golfer last in gold.", G + "#What it shows", "lb"),
    R("golf_live_128x128.png", "golf-display-live-128x128", "Golf display leaderboard filling a 2x2 panel",
      "Eight rows and the gold line T15 Wannasaen -8 thru 14 under them. The green below.", G + "#What it shows", "lb"),
    R("golf_follow_128x64.png", "golf-display-follow-128x64", "Golf display Following card",
      "Following, Round 3, and 15 Wannasaen -8 14 in gold. The green below.", G + "#What it shows", "lb"),
    R("golf_next_128x64.png", "golf-display-next-128x64", "Golf display: the next event",
      "NEXT Thu, Charles Schwab Cup Championship, Nov 12-15 and Phoenix Country Club. The green to the right.", G + "#What it shows", "lb"),
    R("golf_final_128x64.png", "golf-display-final-128x64", "Golf display: the final",
      "FINAL, HITT, Won at -20, and places 2 to 5 on the right. The green below Won at.", G + "#What it shows", "lb"),
    R("nascar_live_128x64.png", "nascar-live-128x64", "NASCAR display running order with a followed driver in the last row",
      "Martinsville, Lap 143/500 on the gray band, five drivers and 22 Dillon in gold, two laps down.",
      N + "#What it shows", "lb"),
    R("nascar_live_64x64.png", "nascar-live-64x64", "NASCAR display running order on one 64x64 panel",
      "Lap 143/500 on the band over six rows of place and name.", N + "#What it shows", "lb"),
    R("nascar_live_128x128.png", "nascar-live-128x128", "NASCAR display running order filling a 2x2 panel",
      "Eight rows and the gold line 22 Dillon #10 +2L under them. The oval below.", N + "#What it shows", "lb"),
    R("nascar_follow_128x64.png", "nascar-follow-128x64", "NASCAR display Following card",
      "Following, Lap 143/500, and 22 Dillon 10 +2L in gold. The oval below.", N + "#What it shows", "lb"),
    R("nascar_next_128x64.png", "nascar-next-128x64", "NASCAR display: the next race and its countdown",
      "NEXT with 30:00 in amber, Miami, Today 12:00p and Homestead-Miami Speedway. The oval to the right.", N + "#What it shows", "lb"),
    R("nascar_next_128x128.png", "nascar-next-128x128", "NASCAR display: the next race filling a 2x2 panel",
      "Miami in big letters, the day and time, the 30:00 countdown and the track. The oval below.", N + "#What it shows", "lb"),
    R("nascar_final_128x64.png", "nascar-final-128x64", "NASCAR display: the final",
      "FINAL, BYRON, #24, led 362 laps, places 2 to 5 with car numbers and a checkered strip. The oval beside the strip.",
      N + "#What it shows", "lb"),
    R("nascar_live_128x64.gif", "nascar-track-128x64", "NASCAR running order beside Martinsville with the cars going round",
      "Martinsville over a green band lit 143 laps of 500, a banked paperclip track with the leading cars in maker "
      "colors on the left, the order with maker bars on the right.", N + "#What it shows", "lb"),
    R("nascar_live_128x128.png", "nascar-track-128x128", "NASCAR running order under the track on a 2x2 panel",
      "The track with its wall, apron, pit road, stands and the cars parked in order behind the line, "
      "seven rows under it.", N + "#What it shows", "lb"),
    R("nascar_live_256x64.png", "nascar-track-256x64", "NASCAR running order and a wide track across four panels",
      "The full table with maker bars on the left, laps led as bars, the track on the last panel.", N + "#What it shows",
      "lb"),
    # Creator Stats: cards, turns and a key problem
    R("creators_0_128x64.png", "creator-stats-128x64", "Creator Stats: a YouTube channel's subscribers and views",
      "YouTube 1/4, @examplechannel, 2.42M subscribers and 123M views, the ticker along the bottom.",
      CR + "#What it shows", "creators"),
    R("creators_0_64x64.png", "creator-stats-64x64", "Creator Stats on one 64x64 panel",
      "YouTube 1/4, @examplechan, 2.42M and subscribers under it.", CR + "#What it shows", "creators"),
    R("creators_turns_128x64.gif", "creator-stats-turns-128x64", "Creator Stats taking each account in turn",
      "YouTube, Bluesky, Mastodon and GitHub cards in turn, the right column switching between its two figures.",
      CR + "#What it shows", "creators"),
    R("creators_1_256x64.png", "creator-stats-256x64", "Creator Stats across four panels",
      "A row for each account with the Bluesky row lit, and Bluesky's card on the right.",
      CR + "#What it shows", "creators"),
    R("creators_2_128x128.png", "creator-stats-128x128", "Creator Stats filling a 2x2 panel",
      "Mastodon's card on top, 4,321 followers and 765 posts, the other accounts listed under it.",
      CR + "#What it shows", "creators"),
    R("creators_badkey_128x64.png", "creator-stats-badkey-128x64", "Creator Stats when YouTube doesn't accept the key",
      "YouTube, @examplechannel and Key not accepted in amber.", CR + "#When something's wrong", "creators"),
    # Golf's and NASCAR's animations
    R("anim_golflead_128x64_named.gif", "golf-anim-lead-128x64", "Golf new leader animation on a 128x64 panel",
      "NEW LEADER: the club swings, the ball flies to the pin, hops and rolls up beside it.", G + "#Animations",
      "course"),
    R("anim_golfbirdie_128x64_named.gif", "golf-anim-birdie-128x64", "Golf birdie animation on a 128x64 panel",
      "BIRDIE!: the putt rolls across the green and drops, and the flag shakes.", G + "#Animations", "course"),
    R("anim_golfwin_128x128_named.gif", "golf-anim-win-128x128", "Golf winner animation on a 2x2 panel",
      "WINNER!: a two-handled cup rises into the light and sparkles.", G + "#Animations", "course"),
    R("golf_live_256x64.gif", "golf-display-scene-256x64",
      "Golf display leaderboard with the green beside it across four panels",
      "The leaderboard in the middle, the green and its waving flag to the right, a ball flying in.",
      G + "#Animations", "lb"),
    R("anim_nascarpass_128x64_named.gif", "nascar-anim-pass-128x64", "NASCAR new leader animation on a 128x64 panel",
      "NEW LEADER: the second car drafts, pulls out and slingshots past.", N + "#Animations", "course"),
    R("anim_nascarwin_128x64_named.gif", "nascar-anim-win-128x64", "NASCAR winner animation on a 128x64 panel",
      "WINNER!: a burnout in smoke, the checkered flag waving, then confetti.", N + "#Animations", "course"),
    R("nascar_follow_128x64.gif", "nascar-scene-128x64", "NASCAR display Following card with the oval under it",
      "Following and Lap 143/500 over the oval, six cars drafting round.", N + "#Animations", "lb"),
    R("f1_constructors_128x64.png", "f1-standings-chips-128x64", "F1 constructors' standings with team chips",
      "Three teams, each with a chip in its color, its points and a points bar under the row.",
      "using/f1.md#Between sessions", "racelogo"),
    R("f1_last_race_128x64.png", "f1-last-race-winner-128x64", "F1 last race with the winner beside the team's chip",
      "NORRIS in gold beside McLaren's chip, the team and race time, places 2 and 3 with team bars.",
      "using/f1.md#Between sessions", "racelogo"),
    R("nascar_final_128x64.png", "nascar-final-badge-128x64", "NASCAR final with the winner's car number",
      "#24 in its maker's color, BYRON, led 362 laps, places 2 and 3 with maker bars.", N + "#What it shows",
      "racelogo"),
    R("anim_f1start_128x64_sample.gif", "f1-anim-lights-128x64", "F1 lights out animation on a 128x64 panel",
      "Five pairs of red lights come on one by one, go out, then LIGHTS OUT and the cars pull away.",
      "using/f1.md#Animations", "play"),
    R("anim_flagyellow_128x64_sample.gif", "race-anim-caution-128x64", "Caution flag animation on a 128x64 panel",
      "CAUTION over a yellow flag unfurling and waving on its pole.", "using/f1.md#Animations", "play"),
    # Stocks & Crypto rows and charts
    R("markets_0_128x64.png", "markets-128x64", "Stocks & Crypto: prices, changes and a chart",
      "MARKETS 1/3 with SPY, AAPL and BTC, green and red changes, and SPY's chart.",
      "using/markets.md#What the panel shows", "markets", hero=True),
    R("markets_turns_128x64.gif", "markets-turns-128x64", "Each symbol's chart taking its turn",
      "The highlighted row and chart moving down the list.", "using/markets.md#What the panel shows",
      "Made-up quotes; logo spots blank; turns held 2.5 s each here, not the panel's 8 s."),
    R("markets_0_64x64.png", "markets-64x64", "Stocks & Crypto on one 64x64 panel",
      "Three rows with prices and the highlighted symbol's chart below.", "using/markets.md#What the panel shows",
      "markets"),
    R("markets_0_pct_64x64.png", "markets-percent-64x64", "The same 64x64 rows showing percent changes",
      "The rows' turn with percent changes in place of prices.", "using/markets.md#What the panel shows",
      "markets"),
    R("markets_1_256x64.png", "markets-256x64", "Stocks & Crypto across four panels",
      "Six rows beside the highlighted symbol's chart.", "using/markets.md#What the panel shows", "markets"),
    R("markets_0_128x128.png", "markets-128x128", "Stocks & Crypto filling a 2x2 panel",
      "Four big rows over the chart.", "using/markets.md#What the panel shows", "markets"),
    # Flight Tracker cards, radar and notes
    R("flights_card_128x64.png", "flights-card-128x64", "Nearest plane: callsign, airline, route, type, height",
      "SWA1678, Southwest, Denver to New York, 737 MAX 8, 5,450 ft, 319 mph, 1.6 mi SW, Descending.",
      "using/flights.md#What the panel shows", "flights", hero=True),
    R("flights_card_64x64.png", "flights-card-64x64", "Nearest plane on one 64x64 panel",
      "Callsign, DEN-LGA, the drawn plane, type code, speed, height and distance.",
      "using/flights.md#What the panel shows", "flights"),
    R("flights_list_128x64.png", "flights-list-128x64", "Planes nearby, as a list",
      "27 planes: callsign, type, height and distance for the six nearest.", "using/flights.md#What the panel shows",
      "flights"),
    R("flights_list_64x64.png", "flights-list-64x64", "Planes nearby on one 64x64 panel",
      "Callsigns and distances of the six nearest.", "using/flights.md#What the panel shows", "flights"),
    R("flights_card_192x64.png", "flights-card-list-192x64", "Plane card and list side by side",
      "The nearest plane's card with the list of others on the third panel.",
      "using/flights.md#What the panel shows", "flights"),
    R("planes_28mi_256x64_turn1_land.png", "flights-radar-256x64", "Plane card beside the radar",
      "The card on the left; the radar with home, N, the ring, numbered planes and towns on the right.",
      "using/flights.md#What the panel shows", "flights"),
    R("planes_28mi_128x128_turn1_land.png", "flights-radar-128x128", "Plane card over the radar on a 2x2 panel",
      "The card on top and the radar with the card's plane in yellow below.",
      "using/flights.md#What the panel shows", "flights"),
    R("wide_found_256x64_turn1.png", "flights-wider-256x64", "A plane found past the chosen distance",
      "A Cessna 172 at 5,500 ft and 129 mph, the distance in yellow, a 25MI ring and No planes within 10 mi.",
      "using/flights.md#What the panel shows", "flights"),
    R("sky_card_128x64.gif", "flights-sky-128x64", "Plane card with the drawn plane flying",
      "The card with its scenic sky: the plane crossing the evening scene.", "using/flights.md#What the panel shows",
      "flights"),
    R("sky_note_128x64.png", "flights-looking-128x64", "Looking for planes",
      "The sky band over Looking for planes.", "using/flights.md#What the panel shows", "flights"),
    R("flights_nohome_128x64.png", "flights-no-location-128x64", "Set your location on the device page",
      "The sky band over Set your location on the device page.",
      ["using/flights.md#What the panel shows", PM + "#On the other displays and the second area"], "flights"),
    # The second area's ticker row, cropped
    R("ticker_256_flights_0.png", "ticker-second-area-flights", "The second area's ticker with a plane mark",
      "The board's own football line on the left, then the divider and 23 planes nearby with its plane mark.",
      "using/ticker.md#The second area's ticker", "Only the ticker row, cut from a 256x64 render.", crop=(52, 64), panel=(256, 64)),
    R("ticker_256_f1_0.png", "ticker-second-area-f1", "The second area's ticker with the checkered flag",
      "The board's own football line, the divider and Next: Las Vegas GP with its flag.",
      ["using/ticker.md#The second area's ticker", "using/f1.md#Between sessions"],
      "Only the ticker row, cut from a 256x64 render.", crop=(52, 64), panel=(256, 64)),
    # Device page screenshots, desktop and phone
    S("page-home-live-top-desktop.png", "page-home-desktop", "The device page on a computer",
      "The next release's Apollo Automation Pulse heading, the live board mirror (DAL 14, PHI 10), Quick settings,"
      " the mode buttons and Up next.",
      [DP + "#", "get-started/pick-your-team.md#From the device page"]),
    S("page-home-live-top-phone.png", "page-home-phone", "The device page on a phone",
      "The same page on a phone: heading, live board, Quick settings and the mode buttons.", [DP + "#", ONLINE]),
    S("page-board-live-desktop.png", "page-live-board", "The live board on the device page",
      "LIVE, DAL 14 PHI 10, 8:12 - 2nd, 3rd & 4 at PHI 18, records, timeouts and the last play.",
      DP + "#The live board"),
    S("page-team-picker-phone.png", "page-team-picker-phone", "Choosing a team on a phone",
      "The team chooser: league tabs and the NFL list.",
      ["get-started/pick-your-team.md#From the device page", DP + "#Choosing a team"]),
    S("page-team-picker-search-phone.png", "page-team-picker-search-phone", "Searching for a team",
      "Search teams with eagles typed and the matches.", [DP + "#Choosing a team", "get-started/pick-your-team.md#From the device page"]),
    S("page-quick-settings-desktop.png", "page-quick-settings", "Quick settings",
      "On the panel with a button for each display and Rotate displays, Panel on, Brightness and Idle display.", [DP + "#Settings", "using/brightness-and-clock.md#Brightness"]),
    S("page-on-the-panel-desktop.png", "page-on-the-panel", "The On the panel row in Quick settings",
      "A button for each display with Golf lit, the links to the Golf, NASCAR and Creator Stats cards, and Rotate"
      " displays off.",
      [DP + "#On the panel", G + "#Turning it on"]),
    S("page-rotate-displays-desktop.png", "page-rotate-displays", "Rotate displays in Quick settings",
      "Rotate displays on under the On the panel row: a tick and a time for each display, NASCAR left out, notes on the"
      " Flight Tracker, Golf and Creator Stats, and the line saying Weather is up and Golf next.",
      DP + "#Rotate displays"),
    S("page-golf-desktop.png", "page-golf", "The Golf card",
      "On the panel now, Back to Scoreboard, the LPGA Tour picked, two golfers followed and the search.",
      [DP + "#The Golf and NASCAR cards", G + "#Turning it on"]),
    S("page-nascar-desktop.png", "page-nascar", "The NASCAR card",
      "Lap 143 of the race, Show now, one driver followed with his place and laps down, and the search.",
      N + "#Turning it on"),
    S("page-creator-stats-desktop.png", "page-creator-stats", "The Creator Stats card",
      "On the panel now, four accounts with their counts, Add an account and the saved key's last four characters.",
      [CR + "#Adding your accounts", DP + "#The Creator Stats card"]),
    S("page-creator-stats-problems-desktop.png", "page-creator-stats-problems", "Creator Stats accounts with problems",
      "Amber lines for a used-up YouTube quota, Bluesky out of reach, a Mastodon account not found and GitHub's"
      " hourly limit, and the open key how-to.", [CR + "#When something's wrong", CR + "#Getting a YouTube key"]),
    S("page-modes-my-team-desktop.png", "page-modes", "The mode buttons",
      "My team, Live games and Favorite teams with the bar under them.", "using/modes.md#My team"),
    S("page-modes-favorite-teams-desktop.png", "page-modes-favorites", "Favorite teams mode with its Up next list",
      "Locked on Houston Texans, Alternate every 1 min, and Up next for the four favorites in the Favorites card.", ["using/modes.md#Favorite teams", DP + "#Up next"]),
    S("page-quick-settings-second-area-desktop.png", "page-second-area", "Second-area settings",
      "On the panel, then Right two panels: Shows set to Today's scores, Full screen and the Game details switch, on four panels in a row.", [DP + "#The second area", SZ + "#The second area"]),
    S("page-panel-desktop.png", "page-panel-card", "The Panel card",
      "Ticker speed, Showing, Clock size, Text size, Game board, Standing and Night hours.",
      [DP + "#Settings", "using/brightness-and-clock.md#Clock size and text size"],
      NOTES["page"] + " Night hours read 22:00 and 07:00 because the capturing computer used 24-hour time;"
      " a browser set to 12-hour time shows 10:00 PM and 7:00 AM."),
    S("page-setup-matrix-desktop.png", "page-setup-matrix", "The Matrix pictures in the Setup card",
      "One picture per layout to choose how the panels are arranged.",
      [SZ + "#Changing the layout", "help/troubleshooting.md#Half the board is blank, or the picture shows twice",
       "diy/panels.md#Change the layout"]),
    S("page-favorites-desktop.png", "page-favorites", "The Favorites list",
      "Only today's games on, and four favorite teams in order with the remote's numbers.", "using/favorites.md#Setting up your list"),
    S("page-ticker-desktop.png", "page-ticker", "The Ticker card",
      "The ticker switches, including Game leaders, Live odds and Other scores.", "using/ticker.md#The switches"),
    S("page-celebrations-animations-desktop.png", "page-play-animations", "Play animations and Try it",
      "The Play animations switch and the Try it buttons for each play.",
      [DP + "#Celebrations", FB + "#Play animations"]),
    S("page-showing-f1-desktop.png", "page-showing-f1", "Showing set to F1", "The Showing choice set to F1.",
      "using/f1.md#Turning it on"),
    S("page-flight-tracker-desktop.png", "page-flight-tracker", "The Flight Tracker card",
      "Home location, Planes near, Radar map, Within, Your own receiver and the status line.",
      ["using/flights.md#Set it up", DP + "#The Flight Tracker card"]),
    S("page-weather-desktop.png", "page-weather", "The Weather card", "Home search, the status line and the warnings switch.",
      ["using/weather.md#Set it up", DP + "#The Weather card"]),
    S("page-stocks-crypto-desktop.png", "page-stocks-crypto", "The Stocks & Crypto card",
      "Symbols with move and remove buttons, 4 of 8 and the add box.",
      ["using/markets.md#Choosing the symbols", DP + "#The Stocks & Crypto card"]),
    S("page-update-bar-desktop.png", "page-update-bar", "An update ready at the top of the page",
      "The update bar with the next patch version, Install and Later.", "using/updates.md#Installing an update"),
    S("page-firmware-update-desktop.png", "page-firmware", "The Firmware box with an update ready",
      "Update available for the next patch with Install, the installed version, sample release notes, and the"
      " automatic update and beta switches.",
      ["using/updates.md#How the panel checks", DP + "#The Device card"]),
    S("page-wifi-networks-desktop.png", "page-wifi-networks", "Saved Wi-Fi networks",
      "Home, Connected, then a phone hotspot and a friend's house, each with Forget.",
      [SET + "#The panel remembers up to five networks", "using/wifi.md#Saved networks"]),
    S("page-diagnostics-desktop.png", "page-diagnostics", "Diagnostics with the Signal graph",
      "Last restart, memory, chip temperature, the last ESPN read, the firmware version, the Wi-Fi signal graph"
      " and drops.",
      [DP + "#Diagnostics", "help/troubleshooting.md#The panel keeps losing Wi-Fi"]),
]

LED = 4  # the docs' pixels a LED
GIF_TARGET = 500 * 1024
GIF_CAP = 2 * 1024 * 1024
PAGE_TARGET = 150 * 1024
PAGE_CAP = 200 * 1024
POST_WIDTH = 1080  # social posts: at least this wide
SOURCES = {"review": "make -C tests review", "board": "make -C tests board", "shot": "npm run shots (tests/web)"}


def led_still(src, panel):
    """A still at LED px a LED, one dark gap each."""
    im = Image.open(src).convert("RGB")
    w, h = panel
    scale = im.width // w
    if scale == LED and im.height == h * LED:
        return im
    # Each LED's middle, drawn again
    out = Image.new("RGB", (w * LED, h * LED))
    px, op = im.load(), out.load()
    for y in range(h):
        for x in range(w):
            c = px[x * scale + (scale - 1) // 2, y * scale + (scale - 1) // 2]
            for dy in range(LED - 1):
                for dx in range(LED - 1):
                    op[x * LED + dx, y * LED + dy] = c
    return out


def save_png(im, dst):
    colors = im.getcolors(256)
    if colors is not None:
        # Few colors: an exact palette
        pal = im.quantize(colors=len(colors), method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
        if sorted(pal.convert("RGB").getcolors(256)) == sorted(colors):
            im = pal
    im.save(dst, optimize=True)


def save_page(src, dst):
    """A palette PNG; half size only when too big."""
    im = Image.open(src).convert("RGB")
    for half in (False, True):
        t = im.resize((im.width // 2, im.height // 2), Image.LANCZOS) if half else im
        for colors in (256, 128, 64):
            t.quantize(colors=colors, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE).save(
                dst, optimize=True)
            if os.path.getsize(dst) <= PAGE_TARGET:
                return half
    if os.path.getsize(dst) > PAGE_CAP:
        raise RuntimeError("%s is %d bytes, over the 200 KB cap" % (dst, os.path.getsize(dst)))
    return True


def frames_of(src):
    im = Image.open(src)
    return getattr(im, "n_frames", 1)


def ffmpeg(args):
    r = subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y"] + args, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(r.stderr.strip())


def make_gif(src, dst, fps):
    """Palette, frame differences; slower or smaller until it fits."""
    tries = [(fps, 1), (max(10, fps * 3 // 4), 1), (max(8, fps // 2), 1), (max(8, fps // 2), 2)]
    for f, shrink in tries:
        scale = "" if shrink == 1 else "scale=iw/%d:ih/%d:flags=neighbor," % (shrink, shrink)
        ffmpeg(["-i", src, "-vf",
                "fps=%d,%ssplit[a][b];[a]palettegen=max_colors=256:stats_mode=full:reserve_transparent=1[p];"
                "[b][p]paletteuse=dither=none:diff_mode=rectangle" % (f, scale),
                "-loop", "0", dst])
        if os.path.getsize(dst) <= GIF_TARGET:
            return f, shrink
    if os.path.getsize(dst) > GIF_CAP:
        raise RuntimeError("%s is %d bytes, over the 2 MB cap" % (dst, os.path.getsize(dst)))
    return f, shrink


def video_size(path):
    r = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=width,height",
                        "-of", "csv=p=0", path], capture_output=True, text=True)
    w, h = r.stdout.strip().split(",")
    return int(w), int(h)


def make_mp4(src, dst):
    w = Image.open(src).width
    k = max(1, math.ceil(POST_WIDTH / w))
    ffmpeg(["-i", src, "-vf",
            "fps=30,scale=iw*%d:ih*%d:flags=neighbor,pad=ceil(iw/2)*2:ceil(ih/2)*2" % (k, k),
            "-c:v", "libx264", "-preset", "slow", "-crf", "16", "-pix_fmt", "yuv420p",
            "-movflags", "+faststart", "-an", dst])


def make(row, src, out, post_dir):
    """Writes one row's files; returns (docs file, extra files)."""
    extra = []
    if row.kind == "shot":
        dst = os.path.join(out, "page", row.name + ".png")
        save_page(src, dst)
        return dst, extra
    n = frames_of(src)
    if n <= 1:
        dst = os.path.join(out, "panel", row.name + ".png")
        im = led_still(src, row.panel)
        if row.crop:
            im = im.crop((0, row.crop[0] * LED, im.width, row.crop[1] * LED))
        save_png(im, dst)
        if post_dir and row.hero:
            big = os.path.join(post_dir, row.name + "@2x.png")
            save_png(im.resize((im.width * 2, im.height * 2), Image.NEAREST), big)
            extra.append(big)
        return dst, extra
    dst = os.path.join(out, "panel", row.name + ".gif")
    # Plays run near 30 fps; the rest are slower
    base = os.path.basename(src)
    fps = 20 if base.startswith(("anim_", "sky_", "touchdown_anim", "ticker_")) else 10
    if base.startswith(("golf_", "nascar_")):
        fps = 5  # the scenes are drawn every 200 ms
    make_gif(src, dst, fps)
    if post_dir:
        mp4 = os.path.join(post_dir, row.name + ".mp4")
        make_mp4(src, mp4)
        extra.append(mp4)
    return dst, extra


def entry(row, path, out):
    im = Image.open(path)
    animated = getattr(im, "n_frames", 1) > 1
    return {
        "file": os.path.relpath(path, out).replace(os.sep, "/"),
        "alt": row.alt,
        "shows": row.shows,
        "kind": "screenshot" if row.kind == "shot" else "animation" if animated else "still",
        "panel": None if row.kind == "shot" else "%dx%d" % row.panel,
        "width": im.width,
        "height": im.height,
        "bytes": os.path.getsize(path),
        "differs": row.note,
        "source": SOURCES[row.kind],
        "for": [{"page": p, "heading": h or None} for p, h in row.where],
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("review_dir", nargs="?", help="make -C tests review's output (or --review-dir)")
    ap.add_argument("--review-dir", dest="review", help="make -C tests review's output")
    ap.add_argument("--board-dir", help="make -C tests board's output")
    ap.add_argument("--shots-dir", help="npm run shots' output (tests/web)")
    ap.add_argument("--out", default=ASSETS, help="the docs' assets folder; panel/ and page/ go under it")
    ap.add_argument("--post-dir", help="MP4s and 2x hero stills, outside the repo")
    ap.add_argument("--only", help="names containing this text")
    a = ap.parse_args()
    dirs = {"review": a.review or a.review_dir, "board": a.board_dir, "shot": a.shots_dir}
    if shutil.which("ffmpeg") is None:
        sys.exit("ffmpeg is needed")
    for sub in ("panel", "page"):
        os.makedirs(os.path.join(a.out, sub), exist_ok=True)
    if a.post_dir:
        os.makedirs(a.post_dir, exist_ok=True)
    made, extras, missing, index = set(), [], [], []
    for row in MEDIA:
        if a.only and a.only not in row.name:
            continue
        if not dirs[row.kind]:
            missing.append("%s (no %s folder given)" % (row.src, row.kind))
            continue
        found = sorted(glob.glob(os.path.join(dirs[row.kind], row.src)))
        if not found:
            missing.append(row.src)
            continue
        dst, extra = make(row, found[0], a.out, a.post_dir)
        made.add(os.path.abspath(dst))
        extras += extra
        index.append(entry(row, dst, a.out))
    full = not a.only and not missing
    if full:
        # Generated folders hold only the table's files
        for sub in ("panel", "page"):
            for f in glob.glob(os.path.join(a.out, sub, "*")):
                if os.path.abspath(f) not in made:
                    os.remove(f)
        with open(os.path.join(a.out, "media.json"), "w") as fh:
            json.dump(index, fh, indent=1, ensure_ascii=False)
            fh.write("\n")
    total = 0
    print("%-46s %9s  %-10s  %s" % ("file", "bytes", "pixels", "alt"))
    for e in sorted(index, key=lambda e: e["file"]):
        total += e["bytes"]
        print("%-46s %9d  %-10s  %s" % (e["file"], e["bytes"], "%dx%d" % (e["width"], e["height"]), e["alt"]))
    print("%d docs files, %d bytes" % (len(index), total))
    for path in extras:
        dims = video_size(path) if path.endswith(".mp4") else Image.open(path).size
        print("post: %s %d bytes %dx%d" % (os.path.basename(path), os.path.getsize(path), *dims))
    if not full and not a.only:
        print("media.json and old files left as they were: some rows were not made", file=sys.stderr)
    for m in missing:
        print("missing: %s" % m, file=sys.stderr)
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
