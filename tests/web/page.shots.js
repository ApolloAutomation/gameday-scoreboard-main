// Device page screenshots for the docs (npm run shots)
const fs = require("fs");
const path = require("path");
const base = require("@playwright/test");
const { expect } = base;

const OUT = path.resolve(process.env.SHOTS_DIR || path.join(__dirname, "shots-out"));
fs.mkdirSync(OUT, { recursive: true });

// A Sunday morning before the mock's sample game
const NOW = new Date("2026-10-18T10:00:00-05:00");

const LOGO_HOSTS = ["a.espncdn.com", "midfield.mlbstatic.com", "assets.leaguestat.com"];
const BLANK_PNG = Buffer.from("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNgYGBgAAAABQABeqhXUAAAAABJRU5ErkJggg==", "base64");

// Nothing leaves the mock; expand opens every card
const test = base.test.extend({
  expand: [true, { option: true }],
  page: async ({ page, baseURL, expand }, use) => {
    if (expand) await page.addInitScript(() => { try { localStorage.setItem("gd.expand", "1"); } catch (_) {} });
    const errors = [];
    page.on("pageerror", (e) => errors.push(e.message));
    await page.route(
      (url) => url.origin !== new URL(baseURL).origin,
      (route) => route.fulfill({ status: 404, body: "" }),
    );
    await page.route("https://site.api.espn.com/**", (route) => route.fulfill({ json: { events: [] } }));
    // An empty logo, so no broken-image icon shows
    for (const host of LOGO_HOSTS)
      await page.route(`https://${host}/**`, (route) => route.fulfill({ contentType: "image/png", body: BLANK_PNG }));
    await page.clock.setFixedTime(NOW);
    await use(page);
    expect(errors, "uncaught errors on the page").toEqual([]);
  },
});

const reset = (request, state) => request.post("/_reset", { data: { state } });
const sample = async (request) => (await (await request.get("/gameday/state")).json());

const LIVE = {
  s: "IN", ts: 14, os: 10, p: 1, tt: 2, ot: 3, rz: true,
  c: "8:12 - 2nd", d: "3rd & 4 at PHI 18", lp: "Prescott pass to Lamb for 12 yards",
};
const DISPLAYS = [
  { id: 0, key: "gameday", name: "Game Day", split: 5 },
  { id: 1, key: "f1", name: "F1", split: 6 },
  { id: 2, key: "markets", name: "Stocks & Crypto", split: 7 },
  { id: 3, key: "flights", name: "Flight Tracker", split: 8 },
  { id: 4, key: "weather", name: "Weather", split: 9 },
];
const HOME = { home: "38.9399,-119.9772", place: "South Lake Tahoe, California, United States" };
const HEALTHY = { up: 7260, start: "update", boots: 1, heap_kb: 143.2, block_kb: 40.0, psram_kb: 4100.5, rssi: -58,
                  espn: 200, espn_ago: 9, version: "1.5.4", built: 1792285260, channel: "stable",
                  temp: 46.5, heat: 0, brownouts: 0, power: "ok" };

const open = async (page) => {
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await page.evaluate(() => document.fonts.ready);
};

// Union of the elements' boxes, padded, in page coordinates
const shot = async (page, testInfo, name, targets, pad = 12) => {
  const list = Array.isArray(targets) ? targets : [targets];
  for (const t of list) await expect(t).toBeVisible();
  await list[0].scrollIntoViewIfNeeded();
  const boxes = [];
  for (const t of list) {
    boxes.push(await t.evaluate((el) => {
      const sy = window.scrollY;
      const shown = (n) => n.getBoundingClientRect().height > 0;
      // Nearest shown neighbor, so padding never takes in its edge
      const near = (n, dir) => {
        for (let at = n; at && at !== document.body; at = at.parentElement) {
          for (let s = at[dir]; s; s = s[dir]) if (shown(s)) return s.getBoundingClientRect();
        }
        return null;
      };
      const r = el.getBoundingClientRect();
      const up = near(el, "previousElementSibling");
      const down = near(el, "nextElementSibling");
      return { x: r.left + window.scrollX, y: r.top + sy, r: r.right + window.scrollX, b: r.bottom + sy,
               lo: up && up.bottom <= r.top ? up.bottom + sy : -Infinity,
               hi: down && down.top >= r.bottom ? down.top + sy : Infinity };
    }));
  }
  const width = await page.evaluate(() => document.documentElement.scrollWidth);
  const first = boxes.reduce((a, c) => (c.y < a.y ? c : a));
  const last = boxes.reduce((a, c) => (c.b > a.b ? c : a));
  const x = Math.max(0, Math.min(...boxes.map((b) => b.x)) - pad);
  const y = Math.max(0, Math.min(first.y, first.lo + 2), first.y - pad);
  const r = Math.min(width, Math.max(...boxes.map((b) => b.r)) + pad);
  const b = Math.min(Math.max(last.b, last.hi - 2), last.b + pad);
  await save(page, testInfo, name, { fullPage: true, clip: { x, y, width: r - x, height: b - y } });
};
// Pointer off the page, so nothing shows a hover
const save = async (page, testInfo, name, opts) => {
  await page.mouse.move(0, 0);
  await page.screenshot({ path: path.join(OUT, `page-${name}-${testInfo.project.name}.png`),
                    animations: "disabled", caret: "hide", ...opts });
};

// The picker floats over the page, so shoot the sheet alone
const sheetShot = async (page, testInfo, name, sheet) => {
  // Its round corners would show the page behind
  await page.addStyleTag({ content: ".wrap { visibility: hidden; }" });
  await page.mouse.move(0, 0);
  await sheet.screenshot({ path: path.join(OUT, `page-${name}-${testInfo.project.name}.png`),
                           animations: "disabled", caret: "hide" });
};

test.describe("whole page", () => {
  test.use({ expand: false });

  test("home with a live game", async ({ page, request }, testInfo) => {
    await reset(request);
    const g = (await sample(request)).game;
    await reset(request, { game: { ...g, ...LIVE }, status: "DAL 14 PHI 10 | 8:12 2nd | 3rd & 4 at PHI 18",
                           health: HEALTHY });
    await open(page);
    await expect(page.locator("#gstate")).toHaveText("LIVE");
    await expect(page.locator("#upnextList .un")).toHaveCount(2);
    await save(page, testInfo, "home-live", { fullPage: true });
    await shot(page, testInfo, "home-live-top", [page.locator("header.top"), page.locator("#upnext")]);
  });
});

test("live board", async ({ page, request }, testInfo) => {
  await reset(request);
  const g = (await sample(request)).game;
  await reset(request, { game: { ...g, ...LIVE }, status: "DAL 14 PHI 10 | 8:12 2nd | 3rd & 4 at PHI 18" });
  await open(page);
  await expect(page.locator("#gstate")).toHaveText("LIVE");
  await expect(page.locator("#play")).toContainText("Prescott");
  await shot(page, testInfo, "board-live", page.locator("#board"));
});

test("pre-game board", async ({ page, request }, testInfo) => {
  await reset(request);
  await open(page);
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await expect(page.locator("#down")).toHaveText("on FOX");
  await shot(page, testInfo, "board-pregame", page.locator("#board"));
});

test("team picker", async ({ page, request }, testInfo) => {
  await reset(request);
  await open(page);
  await page.locator("#pick").click();
  await expect(page.locator("#modal")).toHaveClass(/open/);
  await expect(page.locator(".tabs button.on")).toHaveText("NFL");
  await expect(page.locator("#tiles .tile").first()).toBeVisible();
  const sheet = page.locator("#modal .sheet");
  await sheetShot(page, testInfo, "team-picker", sheet);
  await page.locator("#q").fill("eagles");
  await expect(page.locator("#tiles .tile .n")).toContainText(["Philadelphia Eagles"]);
  await page.locator("#q").blur();
  await sheetShot(page, testInfo, "team-picker-search", sheet);
});

test("modes", async ({ page, request }, testInfo) => {
  await reset(request);
  await open(page);
  const modes = page.locator("#modes");
  await expect(page.locator("#modes button.on")).toHaveText("My team");
  await shot(page, testInfo, "modes-my-team", [modes, page.locator("#teambar"), page.locator("#upnext")]);

  await reset(request, { mode: 5, live: ["nfl", "ncaa", "nba"], live_auto: false });
  await page.reload();
  await expect(page.locator("#modes button.on")).toHaveText("Live games");
  await expect(page.locator("#livebar")).toBeVisible();
  await shot(page, testInfo, "modes-live-games", [modes, page.locator("#livebar")]);

  const t = (abbr, name, id) => ({ l: "nfl", id, abbr, name });
  await reset(request, { mode: 4, shown: 2, locked: true, next: [
    { slot: 1, t: t("DAL", "Dallas Cowboys", 6), id: "1", s: "PRE", kick: 1792531500, oi: 21, oa: "PHI",
      ts: 0, os: 0, tv: "FOX", detail: "" },
    { slot: 2, t: t("HOU", "Houston Texans", 34), id: "5", s: "IN", kick: 1792520000, oi: 30, oa: "JAX",
      ts: 14, os: 10, tv: "CBS", detail: "8:12 - 2nd" },
  ] });
  await page.reload();
  await expect(page.locator("#modes button.on")).toHaveText("Favorite teams");
  await expect(page.locator("#favName")).toHaveText("Locked on Houston Texans");
  await expect(page.locator("#upnextList .un.fav")).toHaveCount(2);
  await shot(page, testInfo, "modes-favorite-teams", [modes, page.locator("#favbar"), page.locator("#upnext")]);
});

test("quick settings", async ({ page, request }, testInfo) => {
  await reset(request);
  await open(page);
  await expect(page.locator("#idleCtls")).toBeVisible();
  await shot(page, testInfo, "quick-settings", page.locator("#quick"));

  // Four wide: the second area's Shows
  await reset(request, { panels: 4, split: 3 });
  await page.reload();
  await expect(page.locator("#splitCtls")).toBeVisible();
  await expect(page.locator("#areaDetailRow")).toBeVisible();
  await shot(page, testInfo, "quick-settings-second-area", page.locator("#quick"));
});

test("favorites card", async ({ page, request }, testInfo) => {
  await reset(request, { favs: [
    { l: "nfl", id: 6, abbr: "DAL", name: "Dallas Cowboys" }, { l: "nba", id: 6, abbr: "DAL", name: "Dallas Mavericks" },
    { l: "ncaa", id: 251, abbr: "TEX", name: "Texas Longhorns" }, { l: "mlb", id: 13, abbr: "TEX", name: "Texas Rangers" },
  ] });
  await open(page);
  await expect(page.locator("#favCtls .ctl.fav")).toHaveCount(4);
  await shot(page, testInfo, "favorites", page.locator("#favCard"));
});

test("ticker card", async ({ page, request }, testInfo) => {
  await reset(request);
  await open(page);
  await expect(page.getByRole("switch", { name: "Game leaders" })).toBeVisible();
  await expect(page.getByRole("switch", { name: "Other scores" })).toBeVisible();
  await shot(page, testInfo, "ticker", page.locator("#tickerCard"));
});

test("celebrations card", async ({ page, request }, testInfo) => {
  await reset(request);
  await open(page);
  await expect(page.locator("#animTryRow")).toBeVisible();
  await expect(page.locator("#alertCtls .ctl").first()).toBeVisible();
  await shot(page, testInfo, "celebrations", page.locator("#celebCard"));
  await shot(page, testInfo, "celebrations-animations", [page.locator("#animRow"), page.locator("#animTryRow")]);
});

test("panel card", async ({ page, request }, testInfo) => {
  await reset(request, { night: true });
  await open(page);
  await expect(page.locator("#sportCtls")).toBeVisible();
  await expect(page.locator("#nightRows")).toBeVisible();
  await expect(page.getByRole("combobox", { name: "Showing" })).toBeVisible();
  await shot(page, testInfo, "panel", page.locator("#panelCard"));
  await shot(page, testInfo, "panel-game-board", page.locator("#sportCtls"));
  await shot(page, testInfo, "panel-night-hours", page.locator("#nightCtls"));
});

test("setup card", async ({ page, request }, testInfo) => {
  await reset(request);
  await open(page);
  await expect(page.locator("#panels .panelpick.on")).toHaveAttribute("data-cols", "2");
  await shot(page, testInfo, "setup", page.locator("#setupCard"));
  await shot(page, testInfo, "setup-matrix", [page.locator("#setupCard .sub", { hasText: "Matrix" }), page.locator("#panels")]);
});

test("F1 on the board", async ({ page, request }, testInfo) => {
  await reset(request, { displays: DISPLAYS, display: 1, display_now: "f1" });
  await open(page);
  await expect(page.getByRole("combobox", { name: "Showing" })).toHaveValue("display:1");
  await shot(page, testInfo, "showing-f1", page.locator("#panelCtls"));
});

test("flight tracker card", async ({ page, request }, testInfo) => {
  await reset(request, { displays: DISPLAYS, display: 3, display_now: "flights",
                         flights: { ...HOME, status: "ok", source: "fr24", planes: 7, radius: 25 } });
  await open(page);
  await expect(page.locator("#flightHomeRow")).toBeVisible();
  await expect(page.locator("#flightNow")).not.toHaveText("");
  await shot(page, testInfo, "flight-tracker", page.locator("#flightCard"));
});

test("weather card", async ({ page, request }, testInfo) => {
  await reset(request, { displays: DISPLAYS, display: 4, display_now: "weather", flights: HOME,
                         weather: { status: "ok", temp: "31°F", sky: "Cloudy", source: "open-meteo", alerts: 1,
                                    alert: "Winter Storm Warning", aqi: 41, ticker: 1 } });
  await open(page);
  await expect(page.locator("#wxNow")).toContainText("Winter Storm Warning");
  await shot(page, testInfo, "weather", page.locator("#wxCard"));
});

test("stocks and crypto card", async ({ page, request }, testInfo) => {
  await reset(request, { displays: DISPLAYS, display: 2, display_now: "markets" });
  await open(page);
  await expect(page.locator("#mktList .mktrow")).toHaveCount(4);
  await shot(page, testInfo, "stocks-crypto", page.locator("#mktCard"));
});

test("device card with an update ready", async ({ page, request }, testInfo) => {
  await reset(request, { health: HEALTHY });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE",
               value: "1.5.5", current_version: "1.5.4", summary: "", release_url: "" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: fw }));
  await open(page);
  await expect(page.locator("#updBar")).toContainText("Update available: v1.5.5");
  await expect(page.locator("#fwText")).toHaveText("Update available: v1.5.5");
  await shot(page, testInfo, "update-bar", page.locator("#updBar"));
  await shot(page, testInfo, "firmware-update", [page.locator("#fw"), page.locator("#betaRow")]);
  await shot(page, testInfo, "device", page.locator("#deviceCard"));
});

test("wi-fi networks", async ({ page, request }, testInfo) => {
  await reset(request, { health: HEALTHY });
  await open(page);
  await expect(page.locator("#nets .ctl")).toHaveCount(2);
  await shot(page, testInfo, "wifi-networks", page.locator("#netsCard"));
});

test("diagnostics", async ({ page, request }, testInfo) => {
  await reset(request, { health: HEALTHY });
  await open(page);
  await expect(page.locator("#health")).toBeVisible();
  await expect(page.locator("#wifiSparkBox")).toBeVisible();
  const title = page.locator("#deviceCard .sub", { hasText: "Diagnostics" });
  await shot(page, testInfo, "diagnostics", [title, page.locator("#espnData").locator("..")]);
});
