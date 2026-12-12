#!/usr/bin/env python3
"""Writes the host build of the scoreboard page: make -C tests board.

The page file (firmware/pages/gameday-live.yaml), the theme and the fonts are
the firmware's own; only the display, the component behind the page's
scripts (tests/board_host/board_host) and the fireworks
(tests/board_host/lvgl_canvas_fx) are stand-ins. Usage:

    make_config.py <out dir>

writes <out dir>/board.yaml and <out dir>/components/board_host/.
"""

import re
import shutil
import sys
from pathlib import Path

TESTS = Path(__file__).resolve().parent.parent
ROOT = TESTS.parent
FIRMWARE = ROOT / "firmware"
GAMEDAY = ROOT / "components" / "gameday"
HERE = TESTS / "board_host"

# The view code and what it links against, as the host tests build it
EXTRA_SOURCES = ["board_view.cpp", "scene_view.cpp"]


def makefile_sources() -> list[str]:
    text = (TESTS / "Makefile").read_text()
    m = re.search(r"^SRCS = (.*)$", text, re.M)
    if m is None:
        sys.exit("tests/Makefile has no SRCS line")
    return [Path(p).name for p in m.group(1).split() if p.startswith("../components/gameday/")]


def section(text: str, key: str) -> str:
    """One top-level block of a YAML file, as written."""
    m = re.search(rf"^{key}:\n(?:(?:[ #].*)?\n)*", text, re.M)
    if m is None:
        sys.exit(f"gameday-common.yaml has no {key}: block")
    lines = m.group(0).splitlines()
    # The next block's leading comment belongs to it
    while lines and (not lines[-1].strip() or lines[-1].startswith("#")):
        lines.pop()
    return "\n".join(lines) + "\n"


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = Path(sys.argv[1]).resolve()
    comp = out / "components" / "board_host"
    for name in ("board_host", "lvgl_canvas_fx"):
        dest = out / "components" / name
        if dest.exists():
            shutil.rmtree(dest)
        dest.mkdir(parents=True)
        for f in (HERE / name).iterdir():
            if f.is_file():
                shutil.copy(f, dest / f.name)
    for name in makefile_sources() + EXTRA_SOURCES:
        (comp / name).symlink_to(GAMEDAY / name)

    common = (FIRMWARE / "gameday-common.yaml").read_text()
    subs = section(common, "substitutions")
    fonts = section(common, "font").replace("file: fonts/", f"file: {FIRMWARE}/fonts/")
    pages = section(common, "lvgl_page_manager")
    images = section(common, "image").replace("file: images/", f"file: {FIRMWARE}/images/")
    refs = {}
    for name in ("lvgl-page-manager",):
        m = re.search(rf"github://pavlov-net/{name}@([0-9a-f]+)", common)
        if m is None:
            sys.exit(f"gameday-common.yaml does not pin {name}")
        refs[name] = m.group(1)
    hub75 = re.search(r"^  hub75_studio:\n(?:    .*\n)+", section(common, "packages"), re.M)
    if hub75 is None:
        sys.exit("gameday-common.yaml has no hub75_studio package")

    yaml = f"""# Written by tests/board_host/make_config.py; do not edit.
{subs}
esphome:
  name: board-host

host:

logger:
  level: WARN

external_components:
  - source:
      type: local
      path: {out / "components"}
    # The fireworks need ESP-IDF: a stand-in that draws nothing
    components: [board_host, lvgl_canvas_fx]
  - source: github://pavlov-net/lvgl-page-manager@{refs["lvgl-page-manager"]}
    components: [lvgl_page_manager]

packages:
{hub75.group(0)}  scoreboard: !include {FIRMWARE / "pages" / "gameday-live.yaml"}

{fonts}
{images}
time:
  - platform: host
    id: ha_time
    timezone: "CST6CDT,M3.2.0,M11.1.0"

globals:
  - id: gd_clock_date
    type: bool
    restore_value: no
    initial_value: 'true'

number:
  - platform: template
    id: shared_scroll_speed
    min_value: 1
    max_value: 10
    step: 1
    optimistic: true
    initial_value: 5

{pages}
display:
  - platform: board_host
    id: board_display
    update_interval: never

lvgl:
  byte_order: little_endian
  buffer_size: 100%
  displays:
    - board_display

board_host:
  id: gameday_ctl
  display_id: board_display
  tests_dir: {TESTS}
  gameday_dir: {GAMEDAY}
  run: !lambda |-
    if (x == "apply_layout") id(tt_apply_layout).execute();
    else if (x == "board") id(gd_board).execute();
    else if (x == "ticker_timing") id(tt_ticker_timing).execute();
    else if (x == "clock_date_on") id(gd_clock_date) = true;
    else if (x == "clock_date_off") id(gd_clock_date) = false;
"""
    (out / "board.yaml").write_text(yaml)
    print(out / "board.yaml")


if __name__ == "__main__":
    main()
