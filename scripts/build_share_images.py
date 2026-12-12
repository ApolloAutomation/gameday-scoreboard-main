#!/usr/bin/env python3
"""Builds the site's and the docs' share images, the demo clip and its poster.

Every picture comes from the panel renders in docs/wiki/src/assets/panel,
which the panel's own software drew. The live football board leads: its
ticker row is cut after "Ball on BUF 6", so a still never stops mid-word.

    python3 scripts/build_share_images.py          share images and poster
    python3 scripts/build_share_images.py --clip   the demo clip too (ffmpeg)

The title font is the first one found in FONTS, so the output differs a
little between machines. The script prints which one it used.
"""

import os
import shutil
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFont, ImageSequence

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PANEL = os.path.join(ROOT, "docs", "wiki", "src", "assets", "panel")
BOARD = "football-live-128x64.png"
SHARES = {
    os.path.join(ROOT, "docs", "site", "media", "og.jpg"): "Your team's live score, on your wall.",
    os.path.join(ROOT, "docs", "wiki", "public", "og.jpg"): "Live scores and more, on your wall.",
}
POSTER = os.path.join(ROOT, "docs", "site", "media", "demo-poster.png")
CLIP = os.path.join(ROOT, "docs", "site", "media", "demo.mp4")

# (bold, regular) as (path, index): macOS, then common Linux fonts
FONTS = [
    (("/System/Library/Fonts/HelveticaNeue.ttc", 1), ("/System/Library/Fonts/HelveticaNeue.ttc", 0)),
    (("/usr/share/fonts/opentype/inter/Inter-Bold.otf", 0), ("/usr/share/fonts/opentype/inter/Inter-Regular.otf", 0)),
    (("/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf", 0),
     ("/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf", 0)),
    (("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 0), ("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 0)),
]

LED = 4  # render pixels a LED
TICKER_ROWS = range(55, 64)  # LED rows of a 128x64 board's ticker

W, H = 1200, 630
BG = (7, 9, 13)
CLIP_W, CLIP_H, FPS = 1280, 640, 20


def lit(img, x, y):
    return sum(img.getpixel((x * LED + 1, y * LED + 1))) > 150


def clean_ticker(img):
    """Blanks the ticker after the last word before its first separator."""
    img = img.convert("RGB")
    cols = img.width // LED
    rows = [r for r in TICKER_ROWS if r != TICKER_ROWS[0]]
    sep = None
    for x in range(1, cols - 1):
        if (all(lit(img, x, y) for y in rows)
                and not any(lit(img, x - 1, y) or lit(img, x + 1, y) for y in rows)):
            sep = x
            break
    if sep is None:
        raise SystemExit(f"No ticker separator found in {BOARD}")
    end = max(x for x in range(sep) if any(lit(img, x, y) for y in rows))
    d = ImageDraw.Draw(img)
    d.rectangle(((end + 1) * LED, TICKER_ROWS[0] * LED, img.width - 1, img.height - 1), fill=(0, 0, 0))
    return img


def fonts():
    for bold, regular in FONTS:
        if os.path.exists(bold[0]) and os.path.exists(regular[0]):
            return bold, regular
    raise SystemExit("None of the fonts in FONTS is installed")


def share(board, tagline, bold, regular):
    img = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(img)
    panel = board.resize((board.width * 3 // 2, board.height * 3 // 2), Image.NEAREST)  # 6 px a LED
    px, py, pad = (W - panel.width) // 2, 46, 14
    d.rounded_rectangle((px - pad, py - pad, px + panel.width + pad - 1, py + panel.height + pad - 1),
                        radius=16, fill=(0, 0, 0), outline=(28, 34, 44), width=2)
    img.paste(panel, (px, py))
    title = ImageFont.truetype(bold[0], 60, index=bold[1])
    tag = ImageFont.truetype(regular[0], 30, index=regular[1])

    def center(text, font, y, fill):
        left, top, right, bottom = d.textbbox((0, 0), text, font=font)
        d.text(((W - (right - left)) // 2 - left, y - top), text, font=font, fill=fill)
        return y + bottom - top

    y = center("Apollo Automation Pulse", title, py + panel.height + pad + 34, (255, 255, 255))
    center(tagline, tag, y + 18, (154, 164, 178))
    return img


def place(im):
    im = im.convert("RGB")
    im = im.resize((im.width * 2, im.height * 2), Image.NEAREST)
    frame = Image.new("RGB", (CLIP_W, CLIP_H), (0, 0, 0))
    frame.paste(im, ((CLIP_W - im.width) // 2, (CLIP_H - im.height) // 2))
    return frame


def still(im, secs):
    return [place(im)] * int(round(secs * FPS))


def anim(name, start_s=0.0, secs=None):
    out, t = [], 0.0
    for fr in ImageSequence.Iterator(Image.open(os.path.join(PANEL, name))):
        f = place(fr)
        n0 = int(round(t * FPS))
        t += fr.info.get("duration", 50) / 1000.0
        out += [f] * (int(round(t * FPS)) - n0)
    a = int(round(start_s * FPS))
    return out[a:len(out) if secs is None else a + int(round(secs * FPS))]


def clip(board):
    """Opens on the poster's board; starting up closes the loop."""
    if shutil.which("ffmpeg") is None:
        raise SystemExit("--clip needs ffmpeg")
    seq = (still(board, 3.5)
           + anim("touchdown-128x64.gif", 0, 6.0)
           + still(Image.open(os.path.join(PANEL, "baseball-live-128x64.png")), 2.5)
           + anim("play-home-run-128x64.gif")
           + anim("flights-sky-128x64.gif", 0, 4.5)
           + anim("weather-pages-128x64.gif", 2.5, 5.0)
           + anim("f1-cards-128x64.gif", 7.5, 5.0)
           + still(Image.open(os.path.join(PANEL, "startup-128x64.png")), 2.0))
    with tempfile.TemporaryDirectory() as tmp:
        saved = {}
        for i, f in enumerate(seq):
            path = os.path.join(tmp, "%05d.png" % i)
            if id(f) in saved:
                os.link(saved[id(f)], path)
            else:
                f.save(path)
                saved[id(f)] = path
        subprocess.run([
            "ffmpeg", "-y", "-loglevel", "error", "-framerate", str(FPS), "-i", os.path.join(tmp, "%05d.png"),
            "-c:v", "libx264", "-preset", "veryslow", "-tune", "animation", "-crf", "14",
            "-pix_fmt", "yuv420p", "-profile:v", "high", "-movflags", "+faststart", "-an", CLIP,
        ], check=True)
    print(f"wrote {os.path.relpath(CLIP, ROOT)}: {len(seq) / FPS:.1f} s, {os.path.getsize(CLIP)} bytes")


def main():
    board = clean_ticker(Image.open(os.path.join(PANEL, BOARD)))
    bold, regular = fonts()
    print(f"font: {bold[0]} (index {bold[1]}) and {regular[0]} (index {regular[1]})")
    for path, tagline in SHARES.items():
        share(board, tagline, bold, regular).save(path, "JPEG", quality=90, optimize=True, progressive=True)
        print(f"wrote {os.path.relpath(path, ROOT)}")
    place(board).quantize(colors=64, method=Image.Quantize.MEDIANCUT).save(POSTER, optimize=True)
    print(f"wrote {os.path.relpath(POSTER, ROOT)}")
    if "--clip" in sys.argv:
        clip(board)
    return 0


if __name__ == "__main__":
    sys.exit(main())
