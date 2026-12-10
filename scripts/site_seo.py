#!/usr/bin/env python3
"""Check the site's search and sharing tags, and add what a deploy builds.

check <dir>: every page (an index.html outside firmware/) has its own title
and description, a canonical URL that matches where it lives, Open Graph and
Twitter card tags, a share image that exists in the site, and JSON-LD that
parses. An install button has no manifest until a board is picked, each
board choice names a known build, and the home page offers both boards.
The docs under docs/ (built from docs/wiki) need a title, a description, a
canonical URL where they live and a share image on this site; a moved
page's redirect only has to land on a docs page. CI runs it on
docs/site, and docs.yml on the built docs copied into a site's docs/.

build <dir>: check, then add the FAQPage JSON-LD to support/ from the page's
own cards, and write sitemap.xml and robots.txt (naming the docs' own
sitemap too). Both site deploys run it on the assembled site, after
docs/site and the docs are copied in.

    python3 scripts/site_seo.py check docs/site
    python3 scripts/site_seo.py build site
    python3 scripts/site_seo.py --selftest
"""

import json
import os
import re
import sys
import tempfile
from html.parser import HTMLParser
from urllib.parse import urlsplit

# The site's address with no trailing slash, the same value as site_base in
# firmware/gameday-common.yaml (CONTRIBUTING.md, "Moving to a new address").
# The site's own links are relative, so only these absolute tags name it.
BASE = "https://apolloautomation.github.io/gameday-scoreboard-main"
FAQ_PAGE = "support/index.html"
DOCS = "docs"  # the docs' folder, with its own sitemap
REQUIRED_PROPS = ["og:title", "og:description", "og:url", "og:image", "og:type"]
REQUIRED_NAMES = ["description", "twitter:card", "twitter:image"]
MANIFESTS = ["firmware/moonhub75/manifest.json", "firmware/moonhub75-2panel/manifest.json",
             "firmware/scoreboard75/manifest.json"]


class Head(HTMLParser):
    """The tags check() reads, from one page."""

    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.title = ""
        self.meta = {}
        self.canonical = None
        self.refresh = None
        self.ld = []
        self.preset = 0
        self.picks = []
        self._in = None
        self._svg = 0  # depth inside <svg>, whose <title> names the drawing

    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        if tag == "svg":
            self._svg += 1
        elif tag == "title" and not self._svg:
            self._in = "title"
        elif tag == "meta":
            key = a.get("property") or a.get("name")
            if (a.get("http-equiv") or "").lower() == "refresh":
                self.refresh = a.get("content", "")
            elif key:
                self.meta[key] = a.get("content", "")
        elif tag == "link" and a.get("rel") == "canonical":
            self.canonical = a.get("href")
        elif tag == "script" and a.get("type") == "application/ld+json":
            self._in = "ld"
            self.ld.append("")
        elif tag == "esp-web-install-button" and "manifest" in a:
            self.preset += 1
        if "data-manifest" in a:
            self.picks.append(a["data-manifest"] or "")

    def handle_endtag(self, tag):
        if tag == "svg" and self._svg:
            self._svg -= 1
        elif tag in ("title", "script"):
            self._in = None

    def handle_data(self, data):
        if self._in == "title":
            self.title += data
        elif self._in == "ld":
            self.ld[-1] += data


class Cards(HTMLParser):
    """Each <div class="card">'s h2 and the text of the rest of it."""

    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.cards = []
        self._depth = 0
        self._in_h2 = False

    def handle_starttag(self, tag, attrs):
        if tag == "div":
            if self._depth:
                self._depth += 1
            elif "card" in (dict(attrs).get("class") or "").split():
                self._depth = 1
                self.cards.append(["", ""])
        elif self._depth and tag == "h2":
            self._in_h2 = True
        elif self._depth and tag in ("p", "li"):
            self.cards[-1][1] += " "

    def handle_endtag(self, tag):
        if tag == "div" and self._depth:
            self._depth -= 1
        elif tag == "h2":
            self._in_h2 = False

    def handle_data(self, data):
        if not self._depth:
            return
        self.cards[-1][0 if self._in_h2 else 1] += data


def squash(s):
    return re.sub(r"\s+", " ", s).strip()


def pages(site, skip=("firmware", DOCS)):
    """(path under the site, URL) for every page, home first."""
    found = []
    for root, dirs, files in os.walk(site):
        dirs[:] = sorted(d for d in dirs if not (root == site and d in skip) and not d.startswith("."))
        if "index.html" in files:
            rel = os.path.relpath(os.path.join(root, "index.html"), site).replace(os.sep, "/")
            url = BASE + "/" + rel[: -len("index.html")]
            found.append((rel, url))
    return sorted(found, key=lambda p: (p[0] != "index.html", p[0]))


def check(site):
    errors = []
    seen_titles, seen_descs = {}, {}
    for rel, url in pages(site):
        with open(os.path.join(site, rel), encoding="utf-8") as f:
            head = Head()
            head.feed(f.read())
        title = squash(head.title)
        desc = head.meta.get("description", "")
        if not title:
            errors.append(f"{rel}: no <title>")
        elif title in seen_titles:
            errors.append(f"{rel}: same title as {seen_titles[title]}")
        else:
            seen_titles[title] = rel
        if desc in seen_descs:
            errors.append(f"{rel}: same description as {seen_descs[desc]}")
        if desc:
            seen_descs[desc] = rel
        if desc and not 50 <= len(desc) <= 160:
            errors.append(f"{rel}: description is {len(desc)} characters, keep it 50 to 160")
        for key in REQUIRED_NAMES + REQUIRED_PROPS:
            if not head.meta.get(key):
                errors.append(f"{rel}: no {key}")
        if head.canonical != url:
            errors.append(f"{rel}: canonical is {head.canonical}, should be {url}")
        if head.meta.get("og:url") and head.meta["og:url"] != url:
            errors.append(f"{rel}: og:url is {head.meta['og:url']}, should be {url}")
        for key in ("og:image", "twitter:image"):
            img = head.meta.get(key, "")
            if img and not (img.startswith(BASE + "/") and os.path.isfile(os.path.join(site, img[len(BASE) + 1 :]))):
                errors.append(f"{rel}: {key} {img} isn't a file on this site")
        for i, block in enumerate(head.ld):
            try:
                json.loads(block)
            except ValueError as e:
                errors.append(f"{rel}: JSON-LD block {i + 1} doesn't parse: {e}")
        if head.preset:
            errors.append(f"{rel}: Install button has a manifest before a board is picked")
        for m in head.picks:
            if not any(m.endswith(k) for k in MANIFESTS):
                errors.append(f"{rel}: board choice {m} isn't a known build")
        if rel == "index.html" and not (
            any(m.endswith(MANIFESTS[0]) or m.endswith(MANIFESTS[1]) for m in head.picks)
            and any(m.endswith(MANIFESTS[2]) for m in head.picks)
        ):
            errors.append(f"{rel}: home page doesn't offer both the M-1 and the scoreboard75 build")
    return errors + check_docs(site)


def check_docs(site):
    """The docs' pages, which Starlight writes, live where they say."""
    errors = []
    if not os.path.isdir(os.path.join(site, DOCS)):
        return errors
    for rel, url in pages(os.path.join(site, DOCS), skip=()):
        url = url.replace(BASE, f"{BASE}/{DOCS}", 1)
        rel = f"{DOCS}/{rel}"
        with open(os.path.join(site, rel), encoding="utf-8") as f:
            head = Head()
            head.feed(f.read())
        if head.refresh is not None:
            # A moved page's redirect needs only its target
            m = re.search(r"url\s*=\s*['\"]?([^'\"\s]+)", head.refresh, re.I)
            target = m.group(1) if m else ""
            path = urlsplit(target).path
            prefix = urlsplit(BASE).path.rstrip("/") + f"/{DOCS}/"
            if not path.startswith(prefix) or not os.path.isfile(
                os.path.join(site, DOCS, path[len(prefix):], "index.html")
            ):
                errors.append(f"{rel}: redirects to {target or 'nothing'}, which isn't a docs page")
            continue
        if not squash(head.title):
            errors.append(f"{rel}: no <title>")
        for key in REQUIRED_NAMES + REQUIRED_PROPS:
            if not head.meta.get(key):
                errors.append(f"{rel}: no {key}")
        if head.canonical != url:
            errors.append(f"{rel}: canonical is {head.canonical}, should be {url}")
        if head.meta.get("og:url") and head.meta["og:url"] != url:
            errors.append(f"{rel}: og:url is {head.meta['og:url']}, should be {url}")
        for key in ("og:image", "twitter:image"):
            img = head.meta.get(key, "")
            if img and not (img.startswith(BASE + "/") and os.path.isfile(os.path.join(site, img[len(BASE) + 1 :]))):
                errors.append(f"{rel}: {key} {img} isn't a file on this site")
    return errors


def faq(html):
    """The FAQPage JSON-LD for a page's cards, as a <script> tag."""
    cards = Cards()
    cards.feed(html)
    entities = [
        {"@type": "Question", "name": squash(q), "acceptedAnswer": {"@type": "Answer", "text": squash(a)}}
        for q, a in cards.cards
        if squash(q) and squash(a)
    ]
    ld = {"@context": "https://schema.org", "@type": "FAQPage", "mainEntity": entities}
    # "</" inside a script element would end it early.
    body = json.dumps(ld, ensure_ascii=False, indent=2).replace("</", "<\\/")
    return f'<script type="application/ld+json">\n{body}\n</script>\n'


def build(site):
    errors = check(site)
    if errors:
        return errors
    path = os.path.join(site, FAQ_PAGE)
    if os.path.isfile(path):
        with open(path, encoding="utf-8") as f:
            html = f.read()
        with open(path, "w", encoding="utf-8") as f:
            f.write(html.replace("</head>", faq(html) + "</head>", 1))
    urls = "".join(f"  <url><loc>{url}</loc></url>\n" for _, url in pages(site))
    with open(os.path.join(site, "sitemap.xml"), "w", encoding="utf-8") as f:
        f.write('<?xml version="1.0" encoding="UTF-8"?>\n')
        f.write(f'<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n{urls}</urlset>\n')
    # The firmware files are for panels and the installer, not search results.
    # Crawlers read robots.txt only at a host's root, so under a GitHub Pages
    # project path this file does nothing until the site has its own domain.
    prefix = urlsplit(BASE).path.rstrip("/")
    with open(os.path.join(site, "robots.txt"), "w", encoding="utf-8") as f:
        f.write(f"User-agent: *\nDisallow: {prefix}/firmware/\n\nSitemap: {BASE}/sitemap.xml\n")
        if os.path.isfile(os.path.join(site, DOCS, "sitemap-index.xml")):
            f.write(f"Sitemap: {BASE}/{DOCS}/sitemap-index.xml\n")
    return []


PICKER = "".join(f'<button class="panelpick" data-manifest="{m}"></button>' for m in MANIFESTS) + (
    "<esp-web-install-button></esp-web-install-button>")


def page(path, title, desc, extra="", body=""):
    url = BASE + "/" + path[: -len("index.html")]
    return f"""<!doctype html><html><head><title>{title}</title>
<meta name="description" content="{desc}"><link rel="canonical" href="{url}">
<meta property="og:title" content="{title}"><meta property="og:description" content="{desc}">
<meta property="og:url" content="{url}"><meta property="og:type" content="website">
<meta property="og:image" content="{BASE}/media/og.jpg"><meta name="twitter:card" content="summary_large_image">
<meta name="twitter:image" content="{BASE}/media/og.jpg">{extra}</head><body><main>{body}
<div class="card"><h2>Lines on the panel?</h2><p>Unplug it for <strong>10 seconds</strong>.</p>
<p class="note">Still there? Email <a href="mailto:x@y">support</a>.</p></div>
<div class="card"><h2>Outside?</h2><ol><li>Indoors only.</li><li>Keep it dry.</li></ol></div>
</main></body></html>"""


def selftest():
    # An inline SVG's <title> (its accessible name) is not the page's title.
    head = Head()
    head.feed('<html><head><title>Support</title></head><body><svg viewBox="0 0 1 1"><title>Logo</title>'
              '<path d="M0 0"/></svg><svg/><p>text</p></body></html>')
    assert squash(head.title) == "Support", head.title

    with tempfile.TemporaryDirectory() as site:
        desc = "A description long enough to pass the fifty character floor, page "
        for rel in ["index.html", "support/index.html", "install/diy/index.html", "firmware/x/index.html"]:
            os.makedirs(os.path.dirname(os.path.join(site, rel)) or site, exist_ok=True)
            with open(os.path.join(site, rel), "w", encoding="utf-8") as f:
                f.write(page(rel, "Page " + rel, desc + rel, body=PICKER if rel == "index.html" else ""))
        os.makedirs(os.path.join(site, "media"))
        open(os.path.join(site, "media/og.jpg"), "wb").close()
        assert [p for p, _ in pages(site)] == ["index.html", "install/diy/index.html", "support/index.html"]
        assert check(site) == [], check(site)
        assert build(site) == []

        with open(os.path.join(site, "support/index.html"), encoding="utf-8") as f:
            head = Head()
            head.feed(f.read())
        ld = json.loads(head.ld[0])
        assert ld["@type"] == "FAQPage"
        assert [q["name"] for q in ld["mainEntity"]] == ["Lines on the panel?", "Outside?"]
        assert ld["mainEntity"][0]["acceptedAnswer"]["text"] == "Unplug it for 10 seconds. Still there? Email support."
        assert ld["mainEntity"][1]["acceptedAnswer"]["text"] == "Indoors only. Keep it dry."
        with open(os.path.join(site, "sitemap.xml"), encoding="utf-8") as f:
            sitemap = f.read()
        assert f"<loc>{BASE}/</loc>" in sitemap and f"<loc>{BASE}/install/diy/</loc>" in sitemap
        assert "firmware" not in sitemap
        with open(os.path.join(site, "robots.txt"), encoding="utf-8") as f:
            robots = f.read()
        assert f"Sitemap: {BASE}/sitemap.xml" in robots
        assert f"Disallow: {urlsplit(BASE).path.rstrip('/')}/firmware/" in robots
        assert "/docs/sitemap-index.xml" not in robots

        # Docs pages checked in place, sitemap in robots.txt.
        os.makedirs(os.path.join(site, "docs/help"))
        open(os.path.join(site, "docs/og.jpg"), "wb").close()
        open(os.path.join(site, "docs/sitemap-index.xml"), "w").close()

        def docs_page(path, url, img):
            html = page("index.html", "Docs", desc).replace(f"{BASE}/media/og.jpg", img)
            with open(os.path.join(site, "docs", path), "w", encoding="utf-8") as f:
                f.write(html.replace(f'"{BASE}/"', f'"{url}"'))

        docs_page("index.html", f"{BASE}/docs/", f"{BASE}/docs/og.jpg")
        docs_page("help/index.html", f"{BASE}/docs/help/", f"{BASE}/docs/og.jpg")
        assert check(site) == [], check(site)
        assert [p for p, _ in pages(site)] == ["index.html", "install/diy/index.html", "support/index.html"]
        assert build(site) == []
        with open(os.path.join(site, "robots.txt"), encoding="utf-8") as f:
            assert f"Sitemap: {BASE}/docs/sitemap-index.xml" in f.read()
        docs_page("help/index.html", f"{BASE}/help/", f"{BASE}/docs/gone.jpg")
        errors = "\n".join(check(site))
        assert "docs/help/index.html: canonical is" in errors and "gone.jpg isn't a file" in errors, errors
        docs_page("help/index.html", f"{BASE}/docs/help/", f"{BASE}/docs/og.jpg")

        # A redirect passes when it lands on a docs page.
        def redirect(to):
            os.makedirs(os.path.join(site, "docs/old"), exist_ok=True)
            with open(os.path.join(site, "docs/old/index.html"), "w", encoding="utf-8") as f:
                f.write(f'<!doctype html><title>Redirecting to: {to}</title>'
                        f'<meta http-equiv="refresh" content="0;url={to}">')
            return "\n".join(check(site))

        path = urlsplit(BASE).path
        assert redirect(f"{path}/docs/help/") == "", redirect(f"{path}/docs/help/")
        assert "isn't a docs page" in redirect(f"{path}/docs/gone/")
        assert "isn't a docs page" in redirect("/help/")
        os.remove(os.path.join(site, "docs/old/index.html"))
        assert check(site) == [], check(site)

        # A copied page, a wrong canonical, a missing image and broken JSON-LD all fail.
        with open(os.path.join(site, "install/diy/index.html"), "w", encoding="utf-8") as f:
            f.write(page("index.html", "Page index.html", desc + "index.html", '<script type="application/ld+json">{</script>'))
        os.remove(os.path.join(site, "media/og.jpg"))
        errors = "\n".join(check(site))
        for want in ["same title", "same description", "canonical is", "og:url is", "isn't a file", "doesn't parse"]:
            assert want in errors, (want, errors)

        # A preset manifest, an unknown build and a home page missing a board fail.
        open(os.path.join(site, "media/og.jpg"), "wb").close()
        def home_errors(body):
            with open(os.path.join(site, "index.html"), "w", encoding="utf-8") as f:
                f.write(page("index.html", "Home", desc + "home", body=body))
            return "\n".join(e for e in check(site) if e.startswith("index.html"))

        assert home_errors(PICKER) == "", home_errors(PICKER)
        preset = PICKER.replace("<esp-web-install-button>", f'<esp-web-install-button manifest="{MANIFESTS[2]}">')
        assert "before a board is picked" in home_errors(preset)
        assert "isn't a known build" in home_errors(PICKER + '<button data-manifest="firmware/other/manifest.json">')
        no_m1 = PICKER.replace(MANIFESTS[0], MANIFESTS[2]).replace(MANIFESTS[1], MANIFESTS[2])
        assert "doesn't offer both" in home_errors(no_m1)
        assert "doesn't offer both" in home_errors(PICKER.replace(MANIFESTS[2], MANIFESTS[0]))
    print("selftest ok")


def main(argv):
    if argv[1:] == ["--selftest"]:
        selftest()
        return 0
    if len(argv) != 3 or argv[1] not in ("check", "build"):
        print(__doc__, file=sys.stderr)
        return 2
    errors = (check if argv[1] == "check" else build)(argv[2])
    for e in errors:
        print(f"::error::{e}")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
