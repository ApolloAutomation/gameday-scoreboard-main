#!/usr/bin/env python3
"""Picks panel renders for the docs and makes them small.

    make -C tests review REVIEW_DIR=<dir> REVIEW_FONTS=<spleen BDFs>
    python3 scripts/docs_media.py <dir> [--out <dir>] [--post-dir <dir>]

Stills become optimized PNGs at 4 px a LED. Animations become looping
GIFs, and with --post-dir also MP4s for social posts. Needs ffmpeg and
Pillow. Add a picture with one row in MEDIA.
"""

import argparse
import glob
import math
import os
import re
import shutil
import subprocess
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "docs", "wiki", "src", "assets", "panel")

# Review file -> docs name -> alt text
MEDIA = [
    # Play animations: the Try it kit, its SAMPLE caption
    ("anim_pass_128x64_navy.gif", "play-pass-128x64", "Touchdown pass animation on a 128x64 panel"),
    ("anim_pass_256x64_navy.gif", "play-pass-256x64", "Touchdown pass animation across four panels"),
    ("anim_pass_64x64_navy.gif", "play-pass-64x64", "Touchdown pass animation on one 64x64 panel"),
    ("anim_run_128x64_navy.gif", "play-run-128x64", "Rushing touchdown animation on a 128x64 panel"),
    ("anim_fg_128x64_navy.gif", "play-field-goal-128x64", "Field goal animation on a 128x64 panel"),
    ("anim_fg_256x64_navy.gif", "play-field-goal-256x64", "Field goal animation across four panels"),
    ("anim_hr_128x64_navy.gif", "play-home-run-128x64", "Home run animation on a 128x64 panel"),
    ("anim_soccer_128x64_navy.gif", "play-soccer-goal-128x64", "Soccer goal animation on a 128x64 panel"),
    ("anim_soccer_256x64_navy.gif", "play-soccer-goal-256x64", "Soccer goal animation across four panels"),
    ("anim_hockey_128x64_navy.gif", "play-hockey-goal-128x64", "Hockey goal animation on a 128x64 panel"),
    ("anim_hockey_128x128_navy.gif", "play-hockey-goal-128x128", "Hockey goal animation on a 2x2 panel"),
    # Field view and Game details: HOME, AWAY and SAMPLE
    ("field_try_sample_128x64.gif", "field-view-128x64", "Field view on a 128x64 panel"),
    ("field_try_sample_64x64.gif", "field-view-64x64", "Field view on one 64x64 panel"),
    ("field_try_sample_256x64.gif", "field-view-256x64", "Field view across four panels"),
    ("field_try_sample_128x64_large.gif", "field-view-large-text-128x64", "Field view with Large text"),
    ("detail_try_sample_128x64.gif", "game-details-128x64", "Game details in the second area"),
    # Start-up and setup
    ("boot_startup_128x64.png", "startup-128x64", "Start-up screen with Apollo and the progress bar"),
    ("boot_startup_64x64.gif", "startup-64x64", "Start-up on one 64x64 panel, Apollo and words taking turns"),
    ("boot_startup_256x64.png", "startup-256x64", "Start-up screen across four panels"),
    ("boot_startup_128x128.png", "startup-128x128", "Start-up screen on a 2x2 panel"),
    ("boot_connecting_128x64.png", "connecting-128x64", "Connecting to the home Wi-Fi"),
    ("boot_looking_128x64.png", "looking-up-scores-128x64", "Looking up scores"),
    ("boot_setup_128x64.png", "setup-qr-128x64", "Setup screen with the Wi-Fi join code"),
    ("boot_setup_256x64.png", "setup-qr-256x64", "Setup screen with the Wi-Fi join code across four panels"),
    ("boot_setup_turns_64x64.gif", "setup-turns-64x64", "Setup on one 64x64 panel: words, join code, hotspot name"),
    ("boot_join_wifi_128x64.png", "join-wifi-128x64", "The panel's hotspot name beside its join code"),
    ("boot_joining_128x64.png", "joining-128x64", "Joining the home Wi-Fi"),
    ("boot_cant_join_128x64.png", "cant-join-128x64", "Can't join the Wi-Fi, with the hotspot's join code"),
    ("boot_wifi_lost_fix_128x64.png", "wifi-lost-128x64", "Wi-Fi lost, with the hotspot's join code"),
    ("boot_signin_128x64.png", "wifi-sign-in-128x64", "Wi-Fi needs a sign-in, with the device page code"),
    ("boot_page_128x64.png", "device-page-qr-128x64", "Code for the device page: scan to pick your team"),
    ("boot_page_address_128x64.png", "device-page-address-128x64", "The device page's address"),
    ("boot_address_128x64.png", "button-address-128x64", "The address shown while the button is pressed"),
    ("boot_updating_128x64.png", "updating-128x64", "Updating: keep it plugged in"),
    ("boot_updating_64x64.png", "updating-64x64", "Updating on one 64x64 panel"),
    ("boot_updating_256x64.png", "updating-256x64", "Updating across four panels"),
    ("boot_updating_128x128.png", "updating-128x128", "Updating on a 2x2 panel"),
    # Weather pages and their turns
    ("weather_now_128x64.png", "weather-now-128x64", "Weather now: temperature, sky and wind"),
    ("weather_now_64x64.png", "weather-now-64x64", "Weather now on one 64x64 panel"),
    ("weather_now_128x128.png", "weather-now-128x128", "Weather now filling a 2x2 panel"),
    ("weather_hourly_128x64.png", "weather-hourly-128x64", "Hourly forecast with the temperature line"),
    ("weather_hourly_256x64.png", "weather-hourly-256x64", "Hourly forecast across four panels"),
    ("weather_daily_128x64.png", "weather-daily-128x64", "Daily forecast"),
    ("weather_air_128x64.png", "weather-air-128x64", "Air quality"),
    ("weather_alerts_128x64.png", "weather-warning-128x64", "A weather warning page"),
    ("weather_turns_128x64.gif", "weather-pages-128x64", "Weather pages taking turns"),
    # Flight Tracker cards and radar
    ("flights_card_128x64.png", "flights-card-128x64", "Nearest plane: callsign, airline, route, type, height"),
    ("flights_card_64x64.png", "flights-card-64x64", "Nearest plane on one 64x64 panel"),
    ("flights_list_128x64.png", "flights-list-128x64", "Planes nearby, as a list"),
    ("flights_list_64x64.png", "flights-list-64x64", "Planes nearby on one 64x64 panel"),
    ("flights_card_192x64.png", "flights-card-list-192x64", "Plane card and list side by side"),
    ("planes_28mi_256x64_turn1_land.png", "flights-radar-256x64", "Plane card beside the radar"),
    ("planes_28mi_128x128_turn1_land.png", "flights-radar-128x128", "Plane card over the radar on a 2x2 panel"),
    ("wide_found_256x64_turn1.png", "flights-wider-256x64", "A plane found past the chosen distance"),
    ("flights_nohome_128x64.png", "flights-no-location-128x64", "Set your location on the device page"),
    ("sky_card_128x64.gif", "flights-sky-128x64", "Plane card with the drawn plane flying"),
    ("sky_card_128x128.gif", "flights-sky-128x128", "Full-screen plane card on a 2x2 panel"),
    # F1 cards and a live order
    ("f1_next_128x64.png", "f1-next-128x64", "F1: the next session and its countdown"),
    ("f1_circuit_128x64.png", "f1-circuit-128x64", "F1: the circuit's outline and facts"),
    ("f1_circuit_256x64.png", "f1-circuit-256x64", "F1 circuit across four panels"),
    ("f1_drivers_128x64.png", "f1-drivers-128x64", "F1 drivers' standings"),
    ("f1_constructors_128x64.png", "f1-constructors-128x64", "F1 constructors' standings"),
    ("f1_last_race_128x64.png", "f1-last-race-128x64", "F1: the last race's results"),
    ("f1_weather_128x64.png", "f1-weather-128x64", "F1: the weather at the track"),
    ("f1_live_128x64.png", "f1-live-128x64", "F1 running order during a race"),
    ("f1_live_64x64.png", "f1-live-64x64", "F1 running order on one 64x64 panel"),
    ("f1_next_128x128.png", "f1-next-128x128", "F1 sessions filling a 2x2 panel"),
    ("f1_turns_128x64.gif", "f1-cards-128x64", "F1 cards taking turns"),
    # Stocks & Crypto
    ("markets_0_128x64.png", "markets-128x64", "Stocks & Crypto: prices, changes and a chart"),
    ("markets_0_64x64.png", "markets-64x64", "Stocks & Crypto on one 64x64 panel"),
    ("markets_1_256x64.png", "markets-256x64", "Stocks & Crypto across four panels"),
    ("markets_0_128x128.png", "markets-128x128", "Stocks & Crypto filling a 2x2 panel"),
    ("markets_turns_128x64.gif", "markets-turns-128x64", "Each symbol's chart taking its turn"),
]

LED = 4  # the docs' pixels a LED
GIF_TARGET = 500 * 1024
GIF_CAP = 2 * 1024 * 1024
POST_WIDTH = 1080  # social posts: at least this wide


def panel_size(name):
    m = re.search(r"(\d+)x(\d+)", name)
    return (int(m.group(1)), int(m.group(2))) if m else None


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


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("review_dir", help="make -C tests review's output")
    ap.add_argument("--out", default=OUT, help="where the docs' copies go")
    ap.add_argument("--post-dir", help="MP4s of the animations, outside the repo")
    ap.add_argument("--only", help="names containing this text")
    a = ap.parse_args()
    if shutil.which("ffmpeg") is None:
        sys.exit("ffmpeg is needed")
    os.makedirs(a.out, exist_ok=True)
    if a.post_dir:
        os.makedirs(a.post_dir, exist_ok=True)
    rows, missing = [], []
    for pattern, name, alt in MEDIA:
        if a.only and a.only not in name:
            continue
        found = sorted(glob.glob(os.path.join(a.review_dir, pattern)))
        if not found:
            missing.append(pattern)
            continue
        src = found[0]
        panel = panel_size(pattern)
        n = frames_of(src)
        if n <= 1:
            dst = os.path.join(a.out, name + ".png")
            save_png(led_still(src, panel), dst)
            rows.append((dst, 1, alt))
            continue
        dst = os.path.join(a.out, name + ".gif")
        # Plays run near 30 fps; the rest are slower
        fps = 20 if os.path.basename(src).startswith(("anim_", "sky_")) else 10
        _, shrink = make_gif(src, dst, fps)
        rows.append((dst, n, alt + ("" if shrink == 1 else " (half size)")))
        if a.post_dir:
            mp4 = os.path.join(a.post_dir, name + ".mp4")
            make_mp4(src, mp4)
            rows.append((mp4, n, alt))
    total = 0
    print("%-40s %10s  %-10s %6s  %s" % ("file", "bytes", "pixels", "frames", "alt"))
    for path, n, alt in rows:
        size = os.path.getsize(path)
        total += size
        dims = "%dx%d" % (video_size(path) if path.endswith(".mp4") else Image.open(path).size)
        print("%-40s %10d  %-10s %6d  %s" % (os.path.basename(path), size, dims, n, alt))
    print("%d files, %d bytes" % (len(rows), total))
    for m in missing:
        print("missing from the review output: %s" % m, file=sys.stderr)
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
