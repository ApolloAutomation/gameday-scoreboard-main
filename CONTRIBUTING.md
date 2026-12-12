# Contributing

Thanks for helping with Apollo Automation Pulse. Bug reports from people
running it are the most useful thing you can send.

## Where help is wanted

The firmware is open source so anyone with an ESP32-S3 and a HUB75 panel
can run it, and so the people running it can make it better. You don't
need to know ESPHome to help. These are the places where help goes
furthest right now:

- Watch a game on it and tell us what it got wrong. Live scoring is
  where the bugs are: overtime, a rain delay, a postponed game, a score
  ESPN takes back a play later. An issue with the league, the time and a
  photo of the panel is enough to go on.
- Record the ESPN response for a game we have no test for. The host tests
  run against real ESPN documents in `tests/fixtures`. Its README lists
  the ones we have and how each was recorded: `curl` with the User-Agent
  ESPN accepts, while the game is in the state you want. A rain delay, a
  suspended baseball game, an NFL game in overtime or a college
  basketball game in progress, saved as a fixture with a test for what
  the panel should show, stays covered from then on. This one needs only
  curl, g++ and some C++.
- Get it running on a board we haven't tested, like the Waveshare
  ESP32-S3 RGB Matrix. A pin map in `firmware/controllers/` and a line on
  the [DIY page](docs/site/diy/index.html) make a good first pull
  request. Say which panel you used and how long it ran.
- The device page is plain HTML and JavaScript in `firmware/web`, with
  browser tests in `tests/web`. Fixes for small phones, keyboard use and
  screen readers are welcome.
- If a step in the README or on the site tripped you up, a fix to the
  wording helps the next person as much as a code change.

A new league, a new screen or anything else that changes what the panel
shows: open an issue first so we can agree on it before you build it.

## Reporting a bug or asking for a feature

[Open an issue](https://github.com/ApolloAutomation/gameday-scoreboard-main/issues/new/choose)
and pick the bug or feature form. For a bug, the firmware version (the
Firmware row on the panel's page), the controller and the panel layout
save a round of questions. A photo or short video of the panel helps
more than anything.

Issues are public. Leave out Wi-Fi passwords and anything else private.

Need help with a panel? The [docs](https://apolloautomation.github.io/gameday-scoreboard-main/docs/) cover
setup, every setting and the common fixes, and the
[support page](https://apolloautomation.github.io/gameday-scoreboard-main/support/) has the quick answers.

## Changing the code

1. Fork the repo and branch from `dev`.
2. Make the change and test it (below).
3. Open a pull request against `dev`. `beta` and `main` only take
   promotion PRs from the maintainers, and CI fails anything else.

For anything bigger than a fix, open an issue first so we can agree on
the shape before you spend the time.

### Branches and ESPHome versions

Work lands in `dev`, moves to `beta` (the test channel that the bar
panels install from), and then to `main`, which customers run. `dev` and
`beta` may build on an ESPHome beta. `main`, and so every release tag and
the update feed, builds only on a final ESPHome release. CI checks it: the
pin is `ESPHOME_VERSION` at the top of `.github/workflows/build.yml`, and
the Branch rules job fails a PR into `main` or a release tag when that pin
isn't a final release like `2026.10.0`.

```mermaid
flowchart LR
    dev["dev<br/>changes merge here<br/>ESPHome beta allowed"]
    beta["beta<br/>bar panels, test channel<br/>ESPHome beta allowed"]
    main["main<br/>customers<br/>final ESPHome only"]
    tag["Release tag<br/>zip and site manifests"]
    dev -- "promotion PR, CI green" --> beta
    beta -- "ship it, pin must be final" --> main
    main --> tag
```

What customers get is what the beta channel ran for a night. The Branch
rules job fails a PR into `main`, and the release tag on its merge, until
the beta channel published the PR's commit at least 12 hours earlier and
the bar panels' 3 to 5 AM install window (08:00 to 13:00 UTC, every US
time zone) has passed since. Re-run the job once it has. For a fix
customers can't wait for, the maintainer adds the `no-soak-ok` label to
the promotion PR and re-runs the job; the tag on its merge passes too.

When `dev` is on a beta pin, the final ships first: the pin moves on
`dev`, `dev` is promoted to `beta`, the bar panels run it for a night, and
then `beta` is promoted to `main`.

A fix we want that is only in an ESPHome beta, in order:

1. Copy the component into `components/` and stay on the final release.
   The Bluetooth setup component is carried this way today.
2. Wait for the final, or ask upstream for a backport to a patch release.
   An ESPHome beta runs about two weeks.
3. The maintainer's `esphome-beta-ok` label on the promotion PR, for a
   fix customers can't wait for. Add it, then re-run the Branch rules job;
   the release tag on that PR's merge passes too.

### Release versions and betas

A release sets `version` in `firmware/gameday-common.yaml`, adds its
`## vX.Y.Z` section to CHANGELOG.md, goes from `dev` to `beta` to `main`,
and gets its `vX.Y.Z` tag on `main`. Between releases, `version` stays at
the last release's number. A panel puts every beta before the release with
its number: 2026.10.1-beta.20 comes after 2026.10.1-beta.19 and before
2026.10.1. So `scripts/beta_version.sh` names each build of `beta` for a
release still to come: `<version>-beta.<run>` while that version has no
tag, on its way to release, and the next patch number once it's released,
so 2026.10.1 builds 2026.10.2-beta.<run>. A bar build from any other branch
is `<version>-beta.0`, so a bar panel flashed from it takes the next beta.

### Taking a release back

Once a panel installs a release it never goes back to an older one, so a
bad release is stopped from reaching more panels and then fixed forward:

1. `gh release edit vX.Y.Z --prerelease`. The site and the update
   manifests are built from the latest release, which is now the one
   before it.
2. `gh workflow run site.yml --ref main` republishes the site from that
   release. Its "The update feed is live" step fails if Pages didn't
   take the deploy; run it again if so. Panels that haven't installed
   vX.Y.Z stop being offered it, and an offer they already read fails at
   once, because its file is gone from the site.
3. Panels already on vX.Y.Z need a higher version: ship the fix as the
   next patch release, with the `no-soak-ok` label on its promotion PR if
   it can't wait a night.

Until that release, `main`'s version has no live release, so a beta
publish or a `docs/site` change doesn't redeploy the site by itself (see
the top of `site.yml`); run step 2's command after one when it should go
live.

### Setup

- [ESPHome](https://esphome.io/) 2026.10.2, the version CI builds with.
- g++ for the host tests.
- Node and Python 3 for the device page tests.

### Build and test

```
esphome compile firmware/gameday.yaml
esphome compile firmware/gameday-scoreboard75.yaml
make -C tests
```

Use `compile`, not `config`: `config` doesn't catch C++ errors.

The device page has browser tests against a mock panel. In `tests/web`,
run `npm ci` and `npx playwright install chromium` once, then `npm test`.

If you edit `firmware/web/app.js`, `app.css` or `demo.js`, run
`python3 scripts/build_web.py` and commit the regenerated `bundle.js` and
`bundle-demo.js`. CI fails the PR if either is stale.

A pull request that has to grow a firmware or parser figure by more than
`max_growth` in `firmware/budget.json` gets the maintainer's
`size-growth-ok` label instead of raising `max_growth`, then a re-run of
the Size budget job (adding a label starts no run); the budget ceilings
still apply. A PR into `main` fails while `max_growth` differs
from `GROWTH_DEFAULTS` in `scripts/size_budget.py`.

If you change what the panel does, run it on a panel for a while
(during a game if the change touches live scoring) and say in the PR
what you tested on: controller, layout, how long, what it showed.

### Docs

The docs are built from `docs/wiki` (Astro + Starlight); the pages are
the markdown under [docs/wiki/src/content/docs/](docs/wiki/src/content/docs/).
They're published with the project's site, under `/docs/` at
https://apolloautomation.github.io/gameday-scoreboard-main/docs/, by the same deploys that
publish the site from `main` and release tags, and CI builds them on every
pull request that touches them. On GitHub the pages read as plain markdown:
links between pages and the note boxes only work in the built site, which
`npm run dev` in `docs/wiki` previews. If your change alters what
the panel shows, a setting, a button hold or anything else an owner or
DIY builder would notice, update or add the page for it under
`docs/wiki/src/content/docs/` in the same pull request. CI fails a PR
into `dev` that changes `firmware/` or `components/` without a docs
change; a maintainer adds the label `docs: not needed` when nothing
visible changed. `docs/wiki/README.md` has the page conventions, and
`npm install` then `npm run dev` in `docs/wiki` previews the site.

### Style

- Match the code around your change.
- Commit messages are one plain sentence about what changed for the
  person watching the panel, like "Name each panel's hotspot after its
  suffix".
- Leave the version number and CHANGELOG.md alone; the maintainers write
  both when a release goes out.

### Things we won't merge

- Passwords or keys on OTA, the ESPHome API or the device page in the
  default build. The panel trusts the home network on purpose; the README
  section "On your network" explains the trade. Build from YAML if you
  want them on your own panel.
- League or team logos committed to the repo. The panel fetches logos
  from ESPN at runtime.

## Moving to a new address

The project's site is the repo's GitHub Pages address today,
https://apolloautomation.github.io/gameday-scoreboard-main. The installer,
the changelog and every update manifest the panels read live under it.
Moving to another address (a domain of its own, say) is a short edit in
these places:

- `site_base` in `firmware/gameday-common.yaml`. Every update URL is built
  from it, the bar builds' included.
- `SITE_URL` in the `env:` block of `.github/workflows/build.yml`,
  `.github/workflows/site.yml` and `.github/workflows/docs.yml`, and the
  fallback for it in `docs/wiki/astro.config.mjs`, which builds the docs
  for that address's `/docs/`.
- `SITE_URL` in `firmware/web/app.js` (the device page's changelog link
  and its map landmark files).
  Run `python3 scripts/build_web.py` afterwards and commit both bundles.
- `BASE` in `scripts/site_seo.py`, then the canonical, `og:url`,
  `og:image` and `twitter:image` tags in each `docs/site` page, which must
  be absolute. `python3 scripts/site_seo.py check docs/site` lists every
  tag that doesn't match yet. The site's own links are relative, so they
  need nothing.
- The links in the README, this file, `docs/wiki` and
  `.github/ISSUE_TEMPLATE`, and the expectations in `tests/web/page.spec.js`
  and the `--selftest` of `scripts/factory_flash.py`:
  `git grep apolloautomation.github.io` finds them all.
- The custom domain in the repo's Pages settings, and its DNS.

Panels already running firmware keep reading the old address until they
install a release built with the new one, so keep the old address serving
the update manifests (or redirecting to the new ones) until they have.

## Map landmark files

The towns, borders, coastlines and highways under the radars come from
`docs/site/land/1/`, prebuilt files the device page reads from the site:
one per 4-degree square, `index.json` listing them and `LICENSE.txt` with
the sources' terms. `python3 scripts/build_landmarks.py` downloads Natural
Earth (a pinned tag, checked by hash) and GeoNames' cities500 and rewrites
the folder; run it when Natural Earth tags a release or about yearly, and
commit the folder. `--check` (also in CI) reads the committed files,
checks a few homes and fails when `index.json`'s `rules` hash no longer
matches the script's rules, so a rule changed without a rebuild is
caught; `--check --cache DIR` also rebuilds from the
downloads kept in `DIR` and compares. A wrong town is fixed with a line in
the script's `DROP` table and a rebuild. Changing the file format means a
new folder (`land/2/`) and a new `LAND_URL` in `app.js`, never an edit of
`land/1/`, since panels on older firmware keep reading it.

A local build reads the live site's files. To try files that aren't on the
site yet, run `python3 scripts/build_landmarks.py --serve` and paste the
line it prints into the device page's browser console; it sets
`localStorage["gd.landBase"]`, which the page reads instead of the site.
`localStorage.removeItem("gd.landBase")` goes back.

## Airport names

The Flight Tracker names a route's airports by their city, like **SDF
Louisville**, from a table in the firmware. `firmware/data/airports.tsv`
holds it as text, one airport a line, and
`components/gameday/flight_airports.h` packs it for the panel; both come
from `python3 scripts/build_airports.py`, which downloads OurAirports'
`airports.csv` (public domain) and keeps every airport with an IATA code
and scheduled flights, and every large one. Run it with `--cache DIR` to
keep the download, review the `.tsv`'s diff and commit both files. A wrong
city is fixed with a line in the script's `CITY` table, an airport's own
name where a city has two in its `PART` table, then a rerun. A former
code OurAirports keeps in an airport's keywords with its ICAO form (PBI
and KPBI for DJT) gets its own line, so routes that still send it find
the name. `--check`
(also in CI) fails when the header isn't what the `.tsv` packs to or the
`.tsv` was made by other rules; `--check --cache DIR` also remakes the
`.tsv` from the kept download and compares.

## License

By contributing you agree that your work is released under this repo's
[MIT license](LICENSE).
