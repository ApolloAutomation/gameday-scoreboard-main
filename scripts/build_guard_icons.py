#!/usr/bin/env python3
"""Draws the heat and power warning icons and the blank logo.

pages/guard.yaml shows one of the icons in the panel's top right corner
while it holds the brightness down: a thermometer for heat, a plug for
power. gameday-common.yaml uses the blank logo, a fully clear 32x32
image, where a team has no logo. Each icon is drawn below as rows of
letters, one letter a pixel, '.' clear.

    python3 scripts/build_guard_icons.py             write the PNGs
    python3 scripts/build_guard_icons.py --check     fail when a PNG is stale
    python3 scripts/build_guard_icons.py --selftest  check the drawings
"""

import os
import struct
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IMAGES = os.path.join(ROOT, "firmware", "images")

# 7x13: glass tube with a scale, red bulb
HEAT = (
    {
        "o": (0xFF, 0x80, 0x00),  # glass, the heat label's orange
        "m": (0xFF, 0x30, 0x00),  # mercury
        "t": (0xA0, 0x48, 0x00),  # scale marks
        "k": (0x00, 0x00, 0x00),  # black backing
    },
    [
        "kkookkk",
        "kokkokk",
        "kokkokt",
        "kokkokk",
        "kokkokt",
        "kommokk",
        "kommokt",
        "kommokk",
        "ommmmok",
        "ommmmok",
        "ommmmok",
        "kommokk",
        "kkookkk",
    ],
)

# 9x13: two prongs, plug body, cord
POWER = (
    {
        "p": (0xFF, 0xA0, 0x90),  # prongs
        "r": (0xFF, 0x20, 0x20),  # body, the power label's red
        "c": (0xC0, 0x18, 0x18),  # cord
        "k": (0x00, 0x00, 0x00),  # black backing
    },
    [
        "kkpkkkpkk",
        "kkpkkkpkk",
        "kkpkkkpkk",
        "rrrrrrrrr",
        "rrrrrrrrr",
        "krrrrrrrk",
        "krrrrrrrk",
        "krrrrrrrk",
        "kkrrrrrkk",
        "kkkrrrkkk",
        "kkkkckkkk",
        "kkkkckkkk",
        "kkkkckkkk",
    ],
)

BLANK = ({}, ["." * 32] * 32)

FILES = {
    "guard-heat.png": HEAT,
    "guard-power.png": POWER,
    "logo-blank.png": BLANK,
}


def pixels(drawing):
    palette, rows = drawing
    width = len(rows[0])
    out = []
    for y, row in enumerate(rows):
        if len(row) != width:
            raise ValueError(f"row {y} is {len(row)} wide, not {width}")
        line = []
        for x, ch in enumerate(row):
            if ch == ".":
                line.append((0, 0, 0, 0))
            elif ch in palette:
                line.append(palette[ch] + (0xFF,))
            else:
                raise ValueError(f"unknown letter {ch!r} at {x},{y}")
        out.append(line)
    return width, len(rows), out


def png_bytes(w, h, px):
    def chunk(tag, data):
        body = tag + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))
    raw = b"".join(b"\x00" + bytes(c for p in row for c in p) for row in px)
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def build():
    return {name: png_bytes(*pixels(d)) for name, d in FILES.items()}


def selftest():
    w, h, px = pixels(HEAT)
    assert (w, h) == (7, 13), (w, h)
    w, h, px = pixels(POWER)
    assert (w, h) == (9, 13), (w, h)
    w, h, px = pixels(BLANK)
    assert (w, h) == (32, 32) and all(p[3] == 0 for row in px for p in row)
    try:
        pixels(({}, ["..", "..."]))
        raise AssertionError("ragged rows passed")
    except ValueError:
        pass
    try:
        pixels(({}, ["x"]))
        raise AssertionError("unknown letter passed")
    except ValueError:
        pass
    data = png_bytes(2, 1, [[(1, 2, 3, 255), (0, 0, 0, 0)]])
    assert data.startswith(b"\x89PNG") and data == png_bytes(2, 1, [[(1, 2, 3, 255), (0, 0, 0, 0)]])
    print("build_guard_icons selftest: ok")


def decoded(png):
    """Header and pixel bytes, whatever the compressor."""
    out, idat, at = b"", b"", 8
    while at < len(png):
        size = int.from_bytes(png[at:at + 4], "big")
        kind, body = png[at + 4:at + 8], png[at + 8:at + 8 + size]
        if kind == b"IHDR":
            out = body
        elif kind == b"IDAT":
            idat += body
        at += size + 12
    return out + zlib.decompress(idat)


def main():
    if "--selftest" in sys.argv:
        selftest()
        return 0
    check = "--check" in sys.argv
    stale = []
    for name, data in build().items():
        path = os.path.join(IMAGES, name)
        if check:
            with open(path, "rb") as f:
                if decoded(f.read()) != decoded(data):
                    stale.append(name)
        else:
            with open(path, "wb") as f:
                f.write(data)
    if stale:
        print("Stale, run python3 scripts/build_guard_icons.py: " + ", ".join(stale))
        return 1
    print("guard icons are current" if check else "wrote " + ", ".join(FILES))
    return 0


if __name__ == "__main__":
    sys.exit(main())
