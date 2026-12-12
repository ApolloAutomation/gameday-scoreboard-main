#!/usr/bin/env python3
"""Builds the M-1 install walkthrough clip and its installer screenshots.

    (cd tests/web && node installer_shots.js <installer-dir> <shots>)
    python3 scripts/build_install_walkthrough.py [--shots-dir <shots>]

With --shots-dir, the raw installer screenshots become palette PNGs in
docs/wiki/src/assets/install. The clip is made from those, then the
panel renders in docs/wiki/src/assets/panel, one scene each with a
step caption: docs/site/media/install-walkthrough.mp4 (H.264, 1280x720,
no sound) and install-walkthrough-poster.png. Needs ffmpeg and Pillow.
"""

import argparse
import os
import shutil
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ASSETS = os.path.join(ROOT, "docs", "wiki", "src", "assets")
INSTALL = os.path.join(ASSETS, "install")
PANEL = os.path.join(ASSETS, "panel")
MEDIA = os.path.join(ROOT, "docs", "site", "media")

SHOTS = [
    "installer-pick-firmware",
    "installer-connect-button",
    "installer-dashboard",
    "installer-confirm",
    "installer-progress",
    "installer-complete",
    "installer-wifi",
    "installer-connected",
]

# (folder, file, caption, seconds)
SCENES = [
    (INSTALL, "installer-pick-firmware.png", "3. Pick Apollo Automation Pulse (formerly Game Day Scoreboard, Rev6 only)", 5),
    (INSTALL, "installer-connect-button.png", "4. Click Connect & Install, then pick the M-1", 5),
    (INSTALL, "installer-dashboard.png", "5. Click Install Apollo Automation Pulse", 4.5),
    (INSTALL, "installer-confirm.png", "6. Click Install", 4),
    (INSTALL, "installer-progress.png", "7. Wait about two minutes", 4),
    (INSTALL, "installer-complete.png", "8. Click Next", 4),
    (INSTALL, "installer-wifi.png", "9. Pick your Wi-Fi, type its password, click Connect", 5.5),
    (INSTALL, "installer-connected.png", "10. Click Visit Device", 4.5),
    (PANEL, "startup-128x64.png", "Meanwhile, on the panel: it starts up", 4),
    (PANEL, "joining-128x64.png", "On the panel: it joins your Wi-Fi", 4),
    (PANEL, "device-page-qr-128x64.png", "On the panel: its address; scan the code or type it", 5),
    (PANEL, "football-pregame-128x64.png", "Pick your team, and its next game shows", 4.5),
    (PANEL, "setup-qr-128x64.png", "No Wi-Fi step? Join the panel's Apollo Pulse hotspot, then 192.168.4.1", 6),
]

W, H, BAND, FPS = 1280, 720, 120, 30
BG, BAND_BG, TEXT = (11, 15, 20), (24, 30, 38), (242, 244, 247)
FONTS = [
    ("/System/Library/Fonts/Helvetica.ttc", 1),
    ("/System/Library/Fonts/Supplemental/Arial Bold.ttf", 0),
    ("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 0),
]


def font(size):
    for path, index in FONTS:
        if os.path.exists(path):
            return ImageFont.truetype(path, size, index=index)
    sys.exit("no caption font found")


def optimise(src, dst, limit=300_000):
    """Palette PNG, fewer colors until it fits."""
    im = Image.open(src).convert("RGB")
    for colors in (256, 128, 64):
        im.quantize(colors=colors, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).save(
            dst, optimize=True)
        if os.path.getsize(dst) < limit:
            return
    sys.exit(f"{dst} is over {limit} bytes")


def scene(folder, name, caption):
    im = Image.open(os.path.join(folder, name)).convert("RGB")
    box_w, box_h = W - 80, H - BAND - 60
    if folder == PANEL:
        k = max(1, min(box_w // im.width, box_h // im.height))
        im = im.resize((im.width * k, im.height * k), Image.Resampling.NEAREST)
    else:
        k = min(box_w / im.width, box_h / im.height, 1)
        im = im.resize((round(im.width * k), round(im.height * k)), Image.Resampling.LANCZOS)
    frame = Image.new("RGB", (W, H), BG)
    frame.paste(im, ((W - im.width) // 2, BAND + (H - BAND - im.height) // 2))
    draw = ImageDraw.Draw(frame)
    draw.rectangle([0, 0, W, BAND], fill=BAND_BG)
    size = 42
    while True:
        f = font(size)
        left, top, right, bottom = draw.textbbox((0, 0), caption, font=f)
        if right - left <= W - 80 or size <= 24:
            break
        size -= 2
    draw.text(((W - (right - left)) // 2 - left, (BAND - (bottom - top)) // 2 - top),
              caption, font=f, fill=TEXT)
    return frame


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--shots-dir", help="raw screenshots from tests/web/installer_shots.js")
    a = ap.parse_args()
    if not shutil.which("ffmpeg"):
        sys.exit("needs ffmpeg")

    os.makedirs(INSTALL, exist_ok=True)
    if a.shots_dir:
        for name in SHOTS:
            optimise(os.path.join(a.shots_dir, name + ".png"), os.path.join(INSTALL, name + ".png"))

    os.makedirs(MEDIA, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        lines = []
        for i, (folder, name, caption, secs) in enumerate(SCENES):
            path = os.path.join(tmp, f"{i:02d}.png")
            frame = scene(folder, name, caption)
            frame.save(path)
            if i == 0:
                frame.save(os.path.join(MEDIA, "install-walkthrough-poster.png"), optimize=True)
            lines += [f"file '{path}'", f"duration {secs}"]
        lines.append(f"file '{path}'")  # concat needs the last frame twice
        listing = os.path.join(tmp, "scenes.txt")
        with open(listing, "w") as fh:
            fh.write("\n".join(lines) + "\n")
        out = os.path.join(MEDIA, "install-walkthrough.mp4")
        subprocess.run([
            "ffmpeg", "-y", "-loglevel", "error", "-f", "concat", "-safe", "0", "-i", listing,
            "-vf", f"fps={FPS},format=yuv420p", "-c:v", "libx264", "-preset", "slow", "-crf", "24",
            "-tune", "stillimage", "-movflags", "+faststart", "-an",
            "-t", str(sum(s[3] for s in SCENES)), out,
        ], check=True)
    optimise(os.path.join(MEDIA, "install-walkthrough-poster.png"),
             os.path.join(MEDIA, "install-walkthrough-poster.png"))
    print("wrote", out)


if __name__ == "__main__":
    main()
