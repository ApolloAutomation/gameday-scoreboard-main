#!/usr/bin/env python3
"""Print the CHANGELOG.md section for one version, or render the site's changelog page.

    python scripts/release_notes.py v0.2.2            # full section body
    python scripts/release_notes.py v0.2.2 --summary  # one line for the firmware manifest (warns when cut)
    python scripts/release_notes.py --page site/changelog/index.html [--dates releases.json] [--date v0.2.2=2026-10-20]
    python scripts/release_notes.py --selftest

Exits non-zero when the section is missing, which is what makes a tag without
release notes fail CI.

--page fills the <!-- RELEASES --> marker in that file (a copy of
docs/site/changelog/index.html) with every release, newest first. --dates is
`gh release list --json tagName,publishedAt`; --date adds one the list doesn't
have yet, like the tag being released in this run.
"""

import html
import json
import re
import sys
from datetime import date, datetime
from pathlib import Path
from zoneinfo import ZoneInfo

CHANGELOG = Path(__file__).resolve().parent.parent / "CHANGELOG.md"
HEADING = re.compile(r"^## (v\d+(?:\.\d+)+)\s*$", re.M)
MARKER = "<!-- RELEASES -->"
# Release dates are shown in the business's own time zone, so an evening
# release isn't dated the next day.
ZONE = ZoneInfo("America/Chicago")


def section(version: str) -> str:
    version = version if version.startswith("v") else "v" + version
    text = CHANGELOG.read_text(encoding="utf-8")
    m = re.search(rf"^## {re.escape(version)}\s*$(.*?)(?=^## |\Z)", text, re.M | re.S)
    if not m or not m.group(1).strip():
        raise SystemExit(f"CHANGELOG.md has no '## {version}' section. Add one before tagging.")
    return m.group(1).strip() + "\n"


SUMMARY_LIMIT = 240


def full_summary(body: str) -> str:
    """The section's lead line, else its bullets joined with " | " (the page splits on it)."""
    if lead(body):
        return lead(body)
    bullets = [ln[2:].strip() for ln in body.splitlines() if ln.startswith("- ")]
    return " | ".join(bullets) if bullets else body.strip().splitlines()[0]


def summary(body: str, limit: int = SUMMARY_LIMIT) -> str:
    """full_summary() cut at a whole word to fit an ESPHome text field."""
    out = full_summary(body)
    if len(out) <= limit:
        return out
    cut = out[: limit - 3]
    if " " in cut:
        cut = cut[: cut.rindex(" ")]
    return cut.rstrip(" ,;:|-") + "..."


def releases() -> list[tuple[str, str]]:
    """(version, body) for every section, newest version first."""
    text = CHANGELOG.read_text(encoding="utf-8")
    heads = list(HEADING.finditer(text))
    out = []
    for i, m in enumerate(heads):
        end = heads[i + 1].start() if i + 1 < len(heads) else len(text)
        body = text[m.end():end].strip()
        if body:
            out.append((m.group(1), body))
    return sorted(out, key=lambda r: [int(n) for n in r[0][1:].split(".")], reverse=True)


def lead(body: str) -> str:
    """The plain lines above the section's bullets, as one line."""
    out = []
    for ln in body.splitlines():
        if ln.startswith("- "):
            break
        if ln.strip():
            out.append(ln.strip())
    return " ".join(out)


def headline(body: str) -> str:
    """The section's one-line summary: a plain line above the bullets if it has one, else the first bullet's first sentence."""
    if lead(body):
        return lead(body)
    first = next((ln[2:].strip() for ln in body.splitlines() if ln.startswith("- ")), "")
    m = re.match(r"(.+?[.!?])\s+(?=[A-Z\"])", first)
    return m.group(1) if m else first


def release_dates(path: str | None, extra: list[str]) -> dict[str, date]:
    dates = {}
    if path:
        for r in json.loads(Path(path).read_text(encoding="utf-8")):
            published = r.get("publishedAt") or ""
            # A draft isn't published: gh gives it Go's zero time (year 1,
            # which has no date in Chicago) or nothing. It shows no date.
            if not published or published.startswith("0001-"):
                continue
            when = datetime.fromisoformat(published.replace("Z", "+00:00"))
            dates[r["tagName"]] = when.astimezone(ZONE).date()
    for item in extra:
        tag, _, day = item.partition("=")
        dates[tag] = date.fromisoformat(day)
    return dates


def inline(text: str) -> str:
    """Escaped HTML, with **bold** and `code` as tags."""
    out = html.escape(text, quote=False)
    out = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", out)
    return re.sub(r"`([^`]+)`", r"<code>\1</code>", out)


def render(dates: dict[str, date]) -> str:
    parts = []
    for i, (version, body) in enumerate(releases()):
        bullets = [ln[2:].strip() for ln in body.splitlines() if ln.startswith("- ")]
        line = headline(body)
        when = dates.get(version)
        meta = f'<p class="when">{when:%B} {when.day}, {when.year}</p>' if when else ""
        card = [f'<section class="card" id="{version}">',
                f'  <h2><a href="#{version}">{version}</a></h2>{meta}',
                f'  <p class="sum">{inline(line)}</p>']
        if bullets and bullets != [line]:
            n = len(bullets)
            items = "\n".join(f"      <li>{inline(b)}</li>" for b in bullets)
            card += [f'  <details{" open" if i == 0 else ""}>',
                     f'    <summary>{"The change" if n == 1 else f"All {n} changes"}</summary>',
                     f"    <ul>\n{items}\n    </ul>",
                     "  </details>"]
        card.append("</section>")
        parts.append("\n".join(card))
    return "\n\n".join(parts)


def page(out: str, dates: dict[str, date]) -> None:
    path = Path(out)
    text = path.read_text(encoding="utf-8")
    if MARKER not in text:
        raise SystemExit(f"{out} has no {MARKER} marker to fill.")
    path.write_text(text.replace(MARKER, render(dates)), encoding="utf-8", newline="\n")
    print(f"wrote {out} ({len(releases())} releases)")


def option(name: str) -> list[str]:
    return [sys.argv[i + 1] for i, a in enumerate(sys.argv[:-1]) if a == name]


def selftest() -> None:
    import tempfile

    # gh lists a draft release with Go's zero time (year 1) as its publish
    # date, or with none. It has no date to show, and must not stop the page.
    listed = [
        {"tagName": "v2026.11.0", "publishedAt": "0001-01-01T00:00:00Z"},
        {"tagName": "v2026.10.1", "publishedAt": None},
        {"tagName": "v2026.10.0", "publishedAt": "2026-10-20T03:00:00Z"},
    ]
    with tempfile.TemporaryDirectory() as d:
        path = Path(d, "releases.json")
        path.write_text(json.dumps(listed), encoding="utf-8")
        dates = release_dates(str(path), ["v2026.11.0=2026-11-02"])
    # An evening release keeps Chicago's date, and --date adds the tag being released.
    assert dates == {"v2026.10.0": date(2026, 10, 19), "v2026.11.0": date(2026, 11, 2)}, dates

    assert summary("- One.\n- Two.\n") == "One. | Two."
    assert summary("The lead.\n\n- One.\n- Two.\n") == "The lead."
    trimmed = summary("- " + "x" * 300)
    assert len(trimmed) == 240 and trimmed.endswith("..."), trimmed
    # A long lead line ends on a whole word.
    text = "Kicks, home runs and goals " * 20
    words = summary(text + "\n\n- A bullet.\n")
    core = words[:-3]
    assert len(words) <= 240 and words.endswith("...") and text.startswith(core) and text[len(core)] in " ,", words
    assert summary("- " + "word, " * 60).endswith("word..."), summary("- " + "word, " * 60)
    assert headline("A lead line.\n\n- A bullet. More.\n") == "A lead line."
    assert headline("- First sentence. Second one.\n") == "First sentence."
    assert inline("Say **Ball on UK 40** & `a<b`") == "Say <strong>Ball on UK 40</strong> &amp; <code>a&lt;b</code>"
    assert inline("A lone ** stays") == "A lone ** stays"
    print("selftest ok")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    if sys.argv[1] == "--selftest":
        selftest()
        raise SystemExit(0)
    if sys.argv[1] == "--page":
        dates_file = option("--dates")
        page(sys.argv[2], release_dates(dates_file[0] if dates_file else None, option("--date")))
        raise SystemExit(0)
    body = section(sys.argv[1])
    if "--summary" in sys.argv:
        n = len(full_summary(body))
        if n > SUMMARY_LIMIT:
            print(f"::warning file=CHANGELOG.md::The {sys.argv[1]} summary is {n} characters; the update manifest "
                  f"shows the first {SUMMARY_LIMIT}, cut at a word. Keep the section's lead line to "
                  f"{SUMMARY_LIMIT}.", file=sys.stderr)
        print(summary(body), end="")
    else:
        print(body, end="")
