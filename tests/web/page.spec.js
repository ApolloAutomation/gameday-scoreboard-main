// Device page (firmware/web/bundle.js) against mock_device.py. Each test
// resets the mock, optionally with state overrides, and checks what the page
// shows and what it posts back to /gameday/set.
const base = require("@playwright/test");
const { expect } = base;

// Answer every off-device request locally so the suite needs no network.
// ESPN's scoreboard feeds the picker's "On now" tab and has no games unless a test routes one.
// Uncaught page errors fail the test.
// expand opens every folding card so tests reach controls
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
    await use(page);
    expect(errors, "uncaught errors on the page").toEqual([]);
  },
});

// wifi: the saved network list the mock answers with; undefined keeps the
// mock's default, null is firmware without the list.
const reset = (request, state, fail, wifi) =>
  request.post("/_reset", { data: wifi === undefined ? { state, fail } : { state, fail, wifi } });
const sets = async (request) =>
  (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/set").map((p) => p.q);
const expectSet = (request, q) => expect.poll(() => sets(request)).toContainEqual(q);
const deviceState = async (request) => (await request.get("/gameday/state")).json();
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

// A busy panel answers late. Each /gameday/state read is taken when it
// arrives and handed to the page `ms` later, so a read that left before a tap
// comes back with the settings from before it.
const slowReads = (page, ms) =>
  page.route("**/gameday/state*", async (route) => {
    const res = await route.fetch();
    await sleep(ms);
    await route.fulfill({ response: res });
  });
// Holds the first /gameday/set for `ms` before it reaches the mock, so a later
// post sent alongside it would land first.
const slowFirstPost = (page, ms) => {
  let first = true;
  return page.route("**/gameday/set*", async (route) => {
    if (first) { first = false; await sleep(ms); }
    await route.continue();
  });
};
// Checks the texts every 100 ms for `ms`, so a late read that redraws the old
// value fails the test instead of slipping between two checks.
const staysAs = async (locator, texts, ms) => {
  for (const end = Date.now() + ms; Date.now() < end; await sleep(100))
    expect(await locator.allTextContents()).toEqual(texts);
};

const LIVE = {
  s: "IN", ts: 14, os: 10, p: 1, tt: 2, ot: 3, rz: true,
  c: "8:12 - 2nd", d: "3rd & 4 at PHI 18", lp: "Prescott pass to Lamb for 12 yards",
};

test("shows a live game and the settings from /gameday/state", async ({ page, request }) => {
  await reset(request);
  const g = (await (await request.get("/gameday/state")).json()).game;
  await reset(request, { game: { ...g, ...LIVE }, odds: false, status: "DAL 14 PHI 10 | 8:12 2nd" });
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await expect(page.locator("#gstate")).toHaveText("LIVE");
  await expect(page.locator("#tA .abbr")).toHaveText("DAL");
  await expect(page.locator("#tA .abbr")).toHaveClass(/poss/);
  await expect(page.locator("#tB .abbr")).toHaveText("PHI");
  await expect(page.locator("#sA")).toHaveText("14");
  await expect(page.locator("#sB")).toHaveText("10");
  await expect(page.locator("#clock")).toHaveText("8:12 - 2nd");
  await expect(page.locator("#down")).toHaveText("3rd & 4 at PHI 18");
  await expect(page.locator("#down")).toHaveClass(/rz/);
  await expect(page.locator("#tA .pips i.on")).toHaveCount(2);
  await expect(page.locator("#play")).toHaveText("Last play: Prescott pass to Lamb for 12 yards");
  await expect(page.locator("#ticker")).toHaveText("DAL 14 PHI 10 | 8:12 2nd");

  await expect(page.locator("#modes button.on")).toHaveText("My team");
  await expect(page.locator("#teambar")).toBeVisible();
  await expect(page.locator("#curName")).toHaveText("Dallas Cowboys");
  await expect(page.locator('.sw[data-set="down"]')).toHaveClass(/\bon\b/);
  await expect(page.locator('.sw[data-set="odds"]')).not.toHaveClass(/\bon\b/);
  // One situation switch per sport, shown for the sports the panel follows:
  // this one follows only football.
  await expect(page.getByRole("switch", { name: "Down and distance", exact: true })).toHaveAttribute("data-set", "down");
  await expect(page.getByRole("switch", { name: "Count and at-bat" })).toBeHidden();
  await expect(page.getByRole("switch", { name: "Match stats" })).toBeHidden();
  await expect(page.locator("#favCtls .ctl.fav label")).toHaveText([
    /^1\. Dallas Cowboys/, /^2\. Houston Texans/, /^3\. Ole Miss Rebels/,
  ]);
  await expect(page.locator('.sw[data-set="today"]')).not.toHaveClass(/\bon\b/);
  await expect(page.locator("#panels .panelpick.on")).toHaveAttribute("data-cols", "2");
  await expect(page.locator("#tzline")).toContainText("US Central");
  await expect(page.locator("#hostname")).toHaveText("gameday-2f6a70.local");
  await expect(page.locator("#ver")).toHaveText("v1.5.4");
  // The game on the board is left out of Up next.
  await expect(page.locator("#upnextList .un .n")).toHaveText(["@ Commanders", "vs Texans"]);
});

test("an upcoming game shows kickoff and network", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await expect(page.locator("#clock")).toHaveText("Sun 3:25 PM");
  await expect(page.locator("#down")).toHaveText("on FOX");
  await expect(page.locator("#msg")).toBeHidden();
  await expect(page.locator("#board .score")).toBeHidden();
  const g = (await deviceState(request)).game;
  await reset(request, { game: { ...g, ...LIVE } });
  await page.goto("/");
  await expect(page.locator("#board .score")).toBeVisible();
});

// ESPN lists a game with no kickoff time yet at midnight Eastern (Friday 11 PM
// in the page's US Central) and the panel marks it tbd: its day and "TBD".
test("a game with no kickoff time yet shows its day and TBD", async ({ page, request }) => {
  const sat = 1792814400; // 2026-10-24T04:00Z
  await reset(request);
  const g = (await deviceState(request)).game;
  await reset(request, {
    game: { ...g, id: "1", oa: "MINN", kick: sat, tbd: true, k: "Oct 24 TBD", detail: "TBD" },
    next: [
      { id: "1", kick: sat, tbd: true, oi: 135, oa: "MINN", on: "Minnesota", home: false, neutral: false, tv: "" },
      { id: "2", kick: sat + 7 * 86400, tbd: true, oi: 356, oa: "ILL", on: "Illinois", home: true, neutral: false, tv: "" },
      { id: "3", kick: 1795798800, oi: 2509, oa: "PUR", on: "Purdue", home: true, neutral: false, tv: "BTN" },
    ],
  });
  await page.goto("/");
  await expect(page.locator("#clock")).toHaveText("Oct 24 TBD");
  await expect(page.locator("#upnextList .un .w")).toHaveText(["Sat, Oct 31 TBD", /^Fri, Nov 27 11:00\sAM · BTN$/]);

  const t = (abbr, name, id) => ({ l: "ncaa", id, abbr, name });
  await reset(request, {
    mode: 4,
    next: [{ slot: 1, t: t("IOWA", "Iowa Hawkeyes", 2294), id: "1", s: "PRE", kick: sat, tbd: true, oi: 135, oa: "MINN", ts: 0, os: 0, tv: "", detail: "TBD" }],
  });
  await page.reload();
  await expect(page.locator("#upnextList .un.fav .w")).toHaveText("Sat, Oct 24 TBD");
});

test("a favorite says no game scheduled only once ESPN said so", async ({ page, request }) => {
  const t = (abbr, name, id) => ({ l: "nfl", id, abbr, name });
  await reset(request, {
    mode: 4,
    game: { s: "NOT_FOUND", l: "nfl", why: "Can't reach ESPN" },
    next: [
      { slot: 1, t: t("DAL", "Dallas Cowboys", 6) },
      { slot: 2, t: t("HOU", "Houston Texans", 34), none: true },
    ],
  });
  await page.goto("/");
  await expect(page.locator("#msg")).toHaveText("Can't reach ESPN");
  await expect(page.locator("#upnextList .un.fav .w")).toHaveText(["Not checked yet", "No game scheduled"]);
});

test("a bowl or playoff game shows its name, other games none", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await expect(page.locator("#gname")).toBeHidden();

  const g = (await (await request.get("/gameday/state")).json()).game;
  await reset(request, { game: { ...g, gn: "Super Bowl LX" } });
  await page.reload();
  await expect(page.locator("#gname")).toBeVisible();
  await expect(page.locator("#gname")).toHaveText("Super Bowl LX");

  await reset(request, { game: { ...g, ...LIVE, gn: "Rose Bowl" } });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("LIVE");
  await expect(page.locator("#gname")).toHaveText("Rose Bowl");

  await reset(request, { game: { s: "NOT_FOUND", l: "nfl", gn: "Rose Bowl" }, next: [] });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("NO GAME");
  await expect(page.locator("#gname")).toBeHidden();
});

test("no game renders the empty board for my team and for live modes", async ({ page, request }) => {
  await reset(request, { game: { s: "NOT_FOUND", l: "nfl" }, next: [] });
  await page.goto("/");
  await expect(page.locator("#board")).toHaveClass(/empty/);
  await expect(page.locator("#gstate")).toHaveText("NO GAME");
  await expect(page.locator("#msg")).toHaveText("No upcoming game for this team");
  await expect(page.locator("#upnext")).toBeHidden();

  await reset(request, { mode: 2, game: { s: "NOT_FOUND", l: "ncaa" }, next: [] });
  await page.reload();
  await expect(page.locator("#msg")).toHaveText("No live games right now");
  await expect(page.locator("#livebar")).toBeVisible();

  await reset(request, { mode: 4, game: { s: "NOT_FOUND", l: "nfl" }, next: [] });
  await page.reload();
  await expect(page.locator("#msg")).toHaveText("None of your favorites has a game coming up");
  await expect(page.locator("#favbar")).toBeVisible();

  // No team picked: My team runs the live board, so it says the same
  await reset(request, { mode: 0, team: {}, game: { s: "NOT_FOUND", l: "nfl" }, next: [] });
  await page.reload();
  await expect(page.locator("#msg")).toHaveText("No live games right now");
  await expect(page.locator("#curName")).toHaveText("No team chosen");
});

test("Favorite teams with no favorites follows the team, and the page says so", async ({ page, request }) => {
  const none = [{}, {}, {}, {}];
  await reset(request, { mode: 4, favs: none, game: { s: "NOT_FOUND", l: "nfl" }, next: [] });
  await page.goto("/");
  await expect(page.locator("#msg")).toHaveText("No upcoming game for this team");
  await expect(page.locator("#favName")).toHaveText("No favorites set yet");

  // The team's next games, as in My team.
  await reset(request, { mode: 4, favs: none });
  await page.reload();
  await expect(page.locator("#upnextList .un .n")).toHaveText(["@ Commanders", "vs Texans"]);

  // No team either: the live board.
  await reset(request, { mode: 4, favs: none, team: {}, game: { s: "NOT_FOUND", l: "nfl" }, next: [] });
  await page.reload();
  await expect(page.locator("#msg")).toHaveText("No live games right now");
});

test("an empty board shows the panel's reason, and the default only when the panel has none", async ({ page, request }) => {
  await reset(request, { game: { s: "NOT_FOUND", l: "nfl", why: "Can't reach ESPN" }, next: [] });
  await page.goto("/");
  await expect(page.locator("#board")).toHaveClass(/empty/);
  await expect(page.locator("#gstate")).toHaveText("NO GAME");
  await expect(page.locator("#msg")).toHaveText("Can't reach ESPN");

  await reset(request, { game: { s: "NOT_FOUND", l: "nfl", why: "Getting ready" }, next: [] });
  await page.reload();
  await expect(page.locator("#msg")).toHaveText("Getting ready");

  // Favorites with teams has its own default, but the panel's reason wins
  await reset(request, { mode: 4, game: { s: "NOT_FOUND", l: "nfl", why: "Can't reach ESPN" }, next: [] });
  await page.reload();
  await expect(page.locator("#msg")).toHaveText("Can't reach ESPN");

  await reset(request, { game: { s: "NOT_FOUND", l: "nfl" }, next: [] });
  await page.reload();
  await expect(page.locator("#msg")).toHaveText("No upcoming game for this team");
});

test("a device that never answers /gameday/state leaves the page waiting, not broken", async ({ page, request }) => {
  await reset(request, {}, ["state"]);
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await expect(page.locator("#gstate")).toHaveText("WAITING");
  await expect(page.locator("#board")).toHaveClass(/empty/);
  await expect(page.locator("#curName")).toHaveText("No team chosen");
  await expect(page.locator("#modes button")).toHaveText(["My team", "Live games", "Favorite teams"]);
  // Entity controls still come from the event stream.
  await expect(page.locator("#quickCtls .ctl")).toHaveCount(2);
  await expect(page.locator("#panelCtls .ctl")).toHaveCount(2);
});

test("Diagnostics shows the Wi-Fi history, its drops and the weak-signal hint", async ({ page, request }) => {
  await reset(request, {});
  await page.goto("/");
  await expect(page.locator("#rssi")).toHaveText("-61 dBm");
  await expect(page.locator("#wifiWeak")).toBeHidden();
  // Up an hour: every drop since start is in the day.
  await expect(page.locator("#wifiDrops")).toHaveText("1 since start");
  await expect(page.locator("#wifiLast")).toHaveText("Last: signal lost, 40 min ago, back in 42 s");
  await expect(page.locator("#wifiSpark .ln")).toHaveCount(1);
  await expect(page.locator("#wifiSpark .gap")).toHaveCount(1);
  await expect(page.locator("#wifiSpark")).toHaveAttribute("aria-label", "Signal over the last 1 h: -64 to -58 dBm");
  await expect(page.locator("#wifiFrom")).toHaveText("1 h ago");

  // A full day, weak for the last stretch, three drops in it of two kinds.
  const hist = Array(288).fill(-66);
  for (let i = 270; i < 288; i++) hist[i] = -80;
  await reset(request, { wifi: {
    rssi: -81, step: 300, hist, weak: true, drops: 5, day: 3, causes: { signal: 2, router: 1, roam: 4 },
    last: "router", last_ago: 7300,
  } });
  await page.reload();
  await expect(page.locator("#wifiWeak")).toBeVisible();
  await expect(page.locator("#wifiWeak")).toHaveText(/Move the panel closer to the router/);
  await expect(page.locator("#wifiDrops")).toHaveText("3 in 24 h");
  await expect(page.locator("#wifiLast")).toHaveText(
    "Last: dropped by the router, 2 h 2 min ago. 2 signal lost, 1 dropped by the router");
  await expect(page.locator("#wifiSpark")).toHaveAttribute("aria-label", /weak for 1 h 30 min$/);
  await expect(page.locator("#wifiFrom")).toHaveText("24 h ago");

  // No drops, and only a few minutes of history: no line yet.
  await reset(request, { wifi: { rssi: -55, step: 300, hist: [-55], weak: false, drops: 0, day: 0, causes: {} } });
  await page.reload();
  await expect(page.locator("#wifiDrops")).toHaveText("None");
  await expect(page.locator("#wifiLast")).toHaveText("");
  await expect(page.locator("#wifiSparkBox")).toBeHidden();

  // Firmware before the history: the rows stay hidden, Signal still comes from the RSSI sensor.
  await reset(request, { wifi: null });
  await page.reload();
  await expect(page.locator("#hostname")).toHaveText("gameday-2f6a70.local");
  await expect(page.locator("#wifiDiag")).toBeHidden();
});

test("a failed settings post is retried once, then reported", async ({ page, request }) => {
  await reset(request, {}, ["set"]);
  await page.goto("/");
  await expect(page.locator('.sw[data-set="opp"]')).toHaveClass(/\bon\b/);
  await page.locator('.sw[data-set="opp"]').click();
  await expect(page.locator("#toast")).toHaveText("Device did not respond (HTTP 500). Try again.");
  expect(await sets(request)).toEqual([{ opp: "0" }, { opp: "0" }]);
  // The switch shows what the panel still has.
  await expect(page.locator('.sw[data-set="opp"]')).toHaveClass(/\bon\b/);
});

test("mode pills post the mode and swap the settings bar", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#modes button.on")).toHaveText("My team");
  await page.locator('#modes button[data-mode="5"]').click();
  await expectSet(request, { mode: "5" });
  await expect(page.locator("#modes button.on")).toHaveText("Live games");
  await expect(page.locator("#livebar")).toBeVisible();
  await expect(page.locator("#teambar")).toBeHidden();

  await expect(page.locator("#rotate")).toHaveValue("60");
  const choices = await page.locator("#rotate option").allTextContents();
  expect(choices.slice(0, 3)).toEqual(["30 s", "1 min", "2 min"]);
  expect(choices).toHaveLength(31);
  expect(choices[30]).toBe("30 min");
  await page.locator("#rotate").selectOption("30");
  await expectSet(request, { rotatesec: "30" });
  await expect(page.locator("#rotate")).toHaveValue("30");
  // Old pages read rotate, in whole minutes
  await expect.poll(async () => (await deviceState(request)).rotatesec).toBe(30);
  expect((await deviceState(request)).rotate).toBe(1);
  await page.locator("#rotate").selectOption("1800");
  await expectSet(request, { rotatesec: "1800" });
  await expect.poll(async () => (await deviceState(request)).rotate).toBe(30);

  await page.locator('#modes button[data-mode="0"]').click();
  await expectSet(request, { mode: "0" });
  await expect(page.locator("#teambar")).toBeVisible();
  await expect(page.locator("#livebar")).toBeHidden();
});

test("favorite teams mode shows each favorite and posts its settings", async ({ page, request }) => {
  const t = (abbr, name, id) => ({ l: "nfl", id, abbr, name });
  await reset(request, {
    mode: 4,
    shown: 2,
    locked: true,
    next: [
      { slot: 1, t: t("DAL", "Dallas Cowboys", 6), id: "1", s: "PRE", kick: 1792531500, oi: 21, oa: "PHI", ts: 0, os: 0, tv: "FOX", detail: "" },
      { slot: 2, t: t("HOU", "Houston Texans", 34), id: "5", s: "IN", kick: 1792520000, oi: 30, oa: "JAX", ts: 14, os: 10, tv: "CBS", detail: "8:12 - 2nd" },
    ],
  });
  await page.goto("/");
  await expect(page.locator("#favbar")).toBeVisible();
  await expect(page.locator("#favName")).toHaveText("Locked on Houston Texans");
  await expect(page.locator("#upnextList .un.fav .n")).toHaveText(["DAL vs PHI", "HOU vs JAX"]);
  await expect(page.locator("#upnextList .un.shown .w")).toHaveText("14 - 10 · 8:12 - 2nd");

  await page.locator("#lockon").fill("200");
  await page.locator("#lockon").press("Enter");
  await expectSet(request, { lockon: "120" });
  await page.locator("#release").selectOption("300");
  await expectSet(request, { release: "300" });
  await expect(page.locator("#favrotate")).toBeHidden();
  await page.locator("#collide").selectOption("1");
  await expectSet(request, { collide: "1" });
  await expect(page.locator("#favrotate")).toBeVisible();
  await page.locator("#favrotate").selectOption("300");
  await expectSet(request, { rotatesec: "300" });
  await page.locator("#favrotate").selectOption("30");
  await expectSet(request, { rotatesec: "30" });
  await expect(page.locator("#favrotate")).toHaveValue("30");
});

test("Switch every and Alternate every show the panel's setting, 30 seconds too", async ({ page, request }) => {
  await reset(request, { mode: 5, rotate: 1, rotatesec: 30, collide: 1 });
  await page.goto("/");
  await expect(page.locator("#rotate")).toHaveValue("30");
  await expect(page.locator("#rotate option:checked")).toHaveText("30 s");
  await expect(page.locator("#favrotate")).toHaveValue("30");
  // A minute setting from the panel.
  await reset(request, { mode: 5, rotate: 7 });
  await page.reload();
  await expect(page.locator("#rotate")).toHaveValue("420");
  await expect(page.locator("#rotate option:checked")).toHaveText("7 min");
  // Firmware from before 30 seconds sends only the minutes.
  await reset(request, { mode: 5, rotate: 12, rotatesec: null });
  await page.reload();
  await expect(page.locator("#rotate")).toHaveValue("720");
});

test("the team picker searches the team list and posts the team", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#curName")).toHaveText("Dallas Cowboys");
  await page.locator("#pick").click();
  await expect(page.locator("#modal")).toHaveClass(/open/);
  await expect(page.locator(".tabs button.on")).toHaveText("NFL");
  await page.locator("#q").fill("eagles");
  await expect(page.locator("#tiles .tile .n")).toContainText(["Philadelphia Eagles", "Boston College Eagles"]);
  await page.locator("#tiles .tile", { hasText: "Philadelphia Eagles" }).click();
  await expectSet(request, { team: "nfl:21" });
  await expect(page.locator("#modal")).not.toHaveClass(/open/);
  await expect(page.locator("#curName")).toHaveText("Philadelphia Eagles");
});

test("the board lifts a dark team color the way the panel does, so the name shows on black", async ({ page, request }) => {
  await reset(request);
  const g = (await deviceState(request)).game;
  await reset(request, { game: { ...g, ...LIVE, tc: "000000", oc: "021018" } });
  await page.goto("/");
  await expect(page.locator("#tA .abbr")).toHaveCSS("color", "rgb(255, 255, 255)");
  await expect(page.locator("#tB .abbr")).toHaveCSS("color", "rgb(16, 128, 192)");
  // A bright color stays as it is
  await reset(request, { game: { ...g, ...LIVE, tc: "FFB612", oc: "C0C0C0" } });
  await page.reload();
  await expect(page.locator("#tA .abbr")).toHaveCSS("color", "rgb(255, 182, 18)");
  await expect(page.locator("#tB .abbr")).toHaveCSS("color", "rgb(192, 192, 192)");
});

// A phone, with no ESPHome page script
test.describe("a phone", () => {
  test.use({ viewport: { width: 375, height: 812 }, isMobile: true, hasTouch: true });

  test("the page sets its own phone width, language and title", async ({ page, request }) => {
    await reset(request);
    await page.goto("/");
    await expect(page.locator("#tA .abbr")).toHaveText("DAL");
    await expect(page.locator('meta[name="viewport"]')).toHaveAttribute("content", "width=device-width, initial-scale=1");
    expect(await page.evaluate(() => [innerWidth, matchMedia("(max-width: 560px)").matches])).toEqual([375, true]);
    await expect(page).toHaveTitle("Apollo Pulse 2f6a70");
    // The heading's own text, on one line at phone width
    expect(await page.locator(".brand h1").evaluate((h) => {
      const r = document.createRange();
      r.selectNodeContents(h.firstChild);
      return [h.firstChild.textContent, r.getClientRects().length];
    })).toEqual(["Apollo Automation Pulse", 1]);
    await expect(page.locator(".brand .mark")).toHaveText("AP");
    await expect(page.locator(".brand .mark")).toHaveCSS("background-color", "rgb(67, 121, 170)");
    await expect(page.locator("html")).toHaveAttribute("lang", "en");
    expect(await page.evaluate(() => getComputedStyle(document.querySelector(".grid")).gridTemplateColumns.split(" ").length)).toBe(1);
    expect(await page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth)).toBeLessThanOrEqual(0);
  });

  test("the status word clears the logo, hints get their row and a switch's words flip it", async ({ page, request }) => {
    await reset(request);
    const g = (await deviceState(request)).game;
    for (const s of ["PRE", "IN"]) {
      await reset(request, { game: { ...g, s } });
      await page.goto("/");
      await expect(page.locator("#gstate")).toHaveText(s === "IN" ? "LIVE" : "UPCOMING");
      const [word, logo] = await Promise.all([page.locator("#gstate").boundingBox(), page.locator("#tA img").boundingBox()]);
      expect(word.y + word.height).toBeLessThanOrEqual(logo.y);
    }
    // A hinted select goes under its words
    const [label, select] = await Promise.all([page.locator('label[for="idle"]').boundingBox(), page.locator("#idle").boundingBox()]);
    expect(label.width).toBeGreaterThan(300);
    expect(select.y).toBeGreaterThanOrEqual(label.y + label.height);
    expect(await page.locator("#idle").evaluate((n) => getComputedStyle(n).fontSize)).toBe("16px");
    // The words and the hint beside a switch flip it
    await page.locator("#nightCtls .ctl label").first().click();
    await expectSet(request, { night: "1" });
    await expect(page.getByRole("switch", { name: "Night hours" })).toHaveAttribute("aria-checked", "true");
    await page.locator("#nightCtls .ctl label small").first().click();
    await expectSet(request, { night: "0" });
    // Not a button's words
    await page.locator("#animTryRow label").click();
    await sleep(300);
    expect((await (await request.get("/_log")).json()).filter((q) => q.path === "/gameday/action")).toEqual([]);
    // No game: no empty logo frames
    await reset(request, { game: { s: "NOT_FOUND", l: "nfl" }, next: [] });
    await page.reload();
    await expect(page.locator("#gstate")).toHaveText("NO GAME");
    await expect(page.locator("#tA img")).toHaveCSS("visibility", "hidden");
  });
});

test("the picker opens on today's live games and follows a side", async ({ page, request }) => {
  const side = (homeAway, id, abbr, name, score) => ({ homeAway, score, team: { id, abbreviation: abbr, shortDisplayName: name } });
  await page.route("https://site.api.espn.com/apis/site/v2/sports/football/nfl/scoreboard*", (route) =>
    route.fulfill({
      json: {
        events: [{
          id: "401772001",
          date: "2026-10-11T20:25Z",
          status: { type: { state: "in", shortDetail: "8:12 - 2nd" } },
          competitions: [{ competitors: [side("home", "6", "DAL", "Cowboys", "14"), side("away", "21", "PHI", "Eagles", "10")] }],
        }],
      },
    }),
  );
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#curName")).toHaveText("Dallas Cowboys");
  await page.locator("#pick").click();
  await expect(page.locator(".tabs button.on")).toHaveText("On now");
  await expect(page.locator("#tiles .gh")).toHaveText(["Live now"]);
  await expect(page.locator("#tiles .side.on .n")).toHaveText("Cowboys");
  await page.locator("#tiles .side", { hasText: "Eagles" }).click();
  await expectSet(request, { team: "nfl:21" });
  await expect(page.locator("#modal")).not.toHaveClass(/open/);
});

test("the picker opens within a second when ESPN doesn't answer, and On now gives up on it", async ({ page, request }) => {
  // ESPN's scoreboards never answer
  await page.route("https://site.api.espn.com/apis/site/v2/sports/**", () => {});
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#curName")).toHaveText("Dallas Cowboys");
  const t0 = Date.now();
  await page.locator("#pick").click();
  await expect(page.locator("#modal")).toHaveClass(/open/, { timeout: 1800 });
  expect(Date.now() - t0).toBeLessThan(1800);
  await expect(page.locator(".tabs button.on")).toHaveText("NFL");
  await expect(page.locator("#tiles .tile.on .n")).toHaveText("Dallas Cowboys");
  await page.getByRole("tab", { name: "On now" }).click();
  await expect(page.locator("#tiles")).toHaveText("Loading today's games");
  await expect(page.locator("#tiles")).toHaveText("No games today", { timeout: 9000 });
});

test("the On now tab asks ESPN for every college game, not the Top 25", async ({ page, request }) => {
  // Without groups= the college basketball scoreboard lists only ranked teams' games.
  const side = (homeAway, id, abbr, name) => ({ homeAway, score: "40", team: { id, abbreviation: abbr, shortDisplayName: name } });
  const asked = {};
  for (const [lg, path] of [["mcbb", "basketball/mens-college-basketball"], ["ncaa", "football/college-football"]]) {
    await page.route(`https://site.api.espn.com/apis/site/v2/sports/${path}/scoreboard*`, (route) => {
      asked[lg] = new URL(route.request().url()).searchParams;
      const events = lg !== "mcbb" ? [] : [{
        id: "401820001",
        date: "2026-02-14T19:00Z",
        status: { type: { state: "in", shortDetail: "12:30 - 2nd Half" } },
        competitions: [{ competitors: [side("home", "2006", "AKR", "Akron"), side("away", "2000", "ACU", "Abilene Chrstn")] }],
      }];
      return route.fulfill({ json: { events } });
    });
  }
  await reset(request);
  await page.goto("/");
  await page.locator("#pick").click();
  await expect(page.locator(".tabs button.on")).toHaveText("On now");
  await expect(page.locator("#tiles .side .n")).toHaveText(["Abilene Chrstn", "Akron"]);
  expect(asked.mcbb.get("groups")).toBe("50");
  expect(asked.mcbb.get("limit")).toBe("300");
  expect(asked.mcbb.get("dates")).toMatch(/^\d{8}$/);
  expect(asked.ncaa.get("groups")).toBe("80");
});

test("a college team's rank shows before its abbreviation on the board and in the lists", async ({ page, request }) => {
  // ESPN's curatedRank is 99 for an unranked side
  const side = (homeAway, id, abbr, name, rank) =>
    ({ homeAway, score: "0", curatedRank: { current: rank }, team: { id, abbreviation: abbr, shortDisplayName: name } });
  await page.route("https://site.api.espn.com/apis/site/v2/sports/football/college-football/scoreboard*", (route) =>
    route.fulfill({
      json: {
        events: [{
          id: "401856723",
          date: "2026-10-17T23:30Z",
          status: { type: { state: "in", shortDetail: "8:12 - 2nd" } },
          competitions: [{ competitors: [side("home", "2633", "TENN", "Tennessee", 14), side("away", "2", "AUB", "Auburn", 99)] }],
        }],
      },
    }),
  );
  const g = (await deviceState(request)).game;
  await reset(request, {
    team: { l: "ncaa", id: 194, abbr: "OSU", name: "Ohio State Buckeyes" },
    game: { ...g, l: "ncaa", ta: "OSU", ti: 194, tr: "9-1", trk: 5, oa: "MICH", oi: 130, or: "8-2", ork: 12, tc: "BA0C2F", oc: "00274C" },
    favs: [{}, {}, {}, {}],
  });
  await page.goto("/");
  await expect(page.locator("#tA .abbr")).toHaveText("#5 OSU");
  await expect(page.locator("#tA .abbr .rk")).toHaveText("#5");
  await expect(page.locator("#tA .rec")).toHaveText("9-1");
  await expect(page.locator("#tB .abbr")).toHaveText("#12 MICH");

  await page.locator("#pick").click();
  await expect(page.locator(".tabs button.on")).toHaveText("On now");
  await expect(page.locator("#tiles .side .a")).toHaveText(["AUB", "#14 TENN"]);
  await page.keyboard.press("Escape");
  await expect(page.locator("#modal")).not.toHaveClass(/open/);

  // Unranked: the abbreviation alone
  await reset(request, { game: { ...g, ork: undefined } });
  await page.reload();
  await expect(page.locator("#tA .abbr")).toHaveText("DAL");
  await expect(page.locator("#tA .abbr .rk")).toHaveCount(0);

  // Favorite teams: each favorite's game with its ranks
  const t = (l, abbr, name, id) => ({ l, id, abbr, name });
  await reset(request, {
    mode: 4,
    shown: 1,
    favs: [t("ncaa", "OSU", "Ohio State Buckeyes", 194), t("nfl", "DAL", "Dallas Cowboys", 6), {}, {}],
    next: [
      { slot: 1, t: t("ncaa", "OSU", "Ohio State Buckeyes", 194), id: "1", s: "PRE", kick: 1792531500, oi: 130, oa: "MICH", trk: 5, ork: 12, ts: 0, os: 0, tv: "FOX", detail: "" },
      { slot: 2, t: t("nfl", "DAL", "Dallas Cowboys", 6), id: "2", s: "PRE", kick: 1792531500, oi: 21, oa: "PHI", ts: 0, os: 0, tv: "CBS", detail: "" },
    ],
  });
  await page.reload();
  await expect(page.locator("#upnextList .un.fav .n")).toHaveText(["#5 OSU vs #12 MICH", "DAL vs PHI"]);

  // Up next: a ranked opponent's rank before its name
  await reset(request, {
    team: { l: "ncaa", id: 103, abbr: "BC", name: "Boston College Eagles" },
    favs: [{}, {}, {}, {}],
    game: { ...g, l: "ncaa", id: "401858214", ta: "BC", ti: 103, oa: "RUTG", oi: 164 },
    next: [
      { id: "401858214", kick: 1792531500, oi: 164, oa: "RUTG", on: "Rutgers", home: true, neutral: false, tv: "ESPN2" },
      { id: "401858242", kick: 1793136300, oi: 259, oa: "VT", on: "Virginia Tech", home: true, neutral: false, tv: "" },
      { id: "401858246", kick: 1793741100, oi: 2567, oa: "SMU", on: "SMU", ork: 17, home: false, neutral: false, tv: "ACCN" },
    ],
  });
  await page.reload();
  await expect(page.locator("#upnextList .un .n")).toHaveText(["vs Virginia Tech", "@ #17 SMU"]);
});

test("a rank that doesn't fit the board's team column on a narrow phone is left out", async ({ page, request }) => {
  await reset(request);
  const g = (await deviceState(request)).game;
  await reset(request, {
    team: { l: "ncaa", id: 26, abbr: "UCLA", name: "UCLA Bruins" },
    favs: [{}, {}, {}, {}],
    game: { ...g, l: "ncaa", ta: "UCLA", ti: 26, tr: "9-1", trk: 12, oa: "MICH", oi: 130, or: "8-2", ork: 25 },
  });
  await page.setViewportSize({ width: 320, height: 800 });
  await page.goto("/");
  await expect(page.locator("#tA .abbr")).toHaveText("UCLA", { useInnerText: true });
  await expect(page.locator("#tA .abbr .rk")).toBeHidden();
  await expect(page.locator("#tB .abbr .rk")).toBeHidden();
  // One line: no rank wrapping above the name
  const one = await page.locator("#tA .abbr").evaluate((a) => a.getClientRects().length === 1 && a.offsetHeight < 40);
  expect(one).toBe(true);
  // Turned to a wider screen, it comes back.
  await page.setViewportSize({ width: 768, height: 800 });
  await expect(page.locator("#tA .abbr")).toHaveText("#12 UCLA");
  await expect(page.locator("#tA .abbr .rk")).toBeVisible();
  await expect(page.locator("#tB .abbr")).toHaveText("#25 MICH");
});

test("standing next to pro teams: the record by default, posts seed and place, hidden where it doesn't apply", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  const sel = page.getByLabel("Standing next to pro teams");
  await expect(page.locator("#standingRow")).toBeVisible();
  // Named like the other settings, the help as its description
  await expect(page.getByRole("combobox", { name: "Standing next to pro teams", exact: true })).toBeVisible();
  await expect(sel).toHaveAccessibleDescription(/its playoff seed, or its place/);
  await expect(sel).toHaveValue("0");
  await sel.selectOption("1");
  await expectSet(request, { standing: "1" });
  await expect(sel).toHaveValue("1");
  await sel.selectOption({ label: "Place" });
  await expectSet(request, { standing: "2" });
  expect((await deviceState(request)).standing).toBe(2);

  // The panel's standing text shows under the team
  const g = (await deviceState(request)).game;
  await reset(request, { standing: 2, game: { ...g, tr: "1st NFCE" } });
  await page.reload();
  await expect(sel).toHaveValue("2");
  await expect(page.locator("#tA .rec")).toHaveText("1st NFCE");
  await expect(page.locator("#tB .rec")).toHaveText("0-1");

  // Only college teams: they have a rank instead
  await reset(request, { team: { l: "ncaa", id: 194, abbr: "OSU", name: "Ohio State Buckeyes" }, favs: [{}, {}, {}, {}] });
  await page.reload();
  await expect(page.locator("#hostname")).not.toBeEmpty();
  await expect(page.locator("#standingRow")).toBeHidden();
  // MLB gives minor league teams no seed or place
  await reset(request, { team: { l: "milb", id: 234, abbr: "DUR", name: "Durham Bulls" }, favs: [{}, {}, {}, {}] });
  await page.reload();
  await expect(page.locator("#hostname")).not.toBeEmpty();
  await expect(page.locator("#standingRow")).toBeHidden();
  // A pro favorite brings it back
  await reset(request, { team: { l: "milb", id: 234, abbr: "DUR", name: "Durham Bulls" },
    favs: [{ l: "nfl", id: 6, abbr: "DAL", name: "Dallas Cowboys" }, {}, {}, {}] });
  await page.reload();
  await expect(page.locator("#standingRow")).toBeVisible();
  await expect(sel).toHaveAccessibleDescription(/minor league teams always their record/);
  // AHL and ECHL teams have none from HockeyTech either.
  await reset(request, { team: { l: "ahl", id: 324, abbr: "SYR", name: "Syracuse Crunch" },
    favs: [{ l: "echl", id: 70, abbr: "RC", name: "Rapid City Rush" }, { l: "milb", id: 234, abbr: "DUR", name: "Durham Bulls" }, {}, {}] });
  await page.reload();
  await expect(page.locator("#hostname")).not.toBeEmpty();
  await expect(page.locator("#standingRow")).toBeHidden();
  // Nothing followed yet: shown.
  await reset(request, { team: {}, favs: [{}, {}, {}, {}] });
  await page.reload();
  await expect(page.locator("#standingRow")).toBeVisible();
  // Firmware from before the setting sends none.
  await reset(request, { standing: null });
  await page.reload();
  await expect(page.locator("#hostname")).not.toBeEmpty();
  await expect(page.locator("#standingRow")).toBeHidden();
});

test("clock size and text size: normal by default, each posts large and back, hidden on older firmware", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#sizeCtls")).toBeVisible();
  const clock = page.getByRole("combobox", { name: "Clock size", exact: true });
  const text = page.getByRole("combobox", { name: "Text size", exact: true });
  await expect(clock).toHaveAccessibleDescription(/^The game clock during a game, .* bigger where they fit\.$/);
  await expect(text).toHaveAccessibleDescription(/bigger letters/);
  await expect(clock).toHaveValue("0");
  await expect(text).toHaveValue("0");
  await clock.selectOption({ label: "Large" });
  await expectSet(request, { clocksize: "1" });
  await expect(clock).toHaveValue("1");
  await text.selectOption({ label: "Large" });
  await expectSet(request, { textsize: "1" });
  let s = await deviceState(request);
  expect([s.clocksize, s.textsize]).toEqual([1, 1]);
  await clock.selectOption({ label: "Normal" });
  await expectSet(request, { clocksize: "0" });
  await expect.poll(async () => (await deviceState(request)).clocksize).toBe(0);
  s = await deviceState(request);
  expect(s.textsize).toBe(1);
  // What the panel has shows after a reload.
  await page.reload();
  await expect(text).toHaveValue("1");
  await expect(clock).toHaveValue("0");
  // Firmware from before the settings sends neither.
  await reset(request, { clocksize: null, textsize: null });
  await page.reload();
  await expect(page.locator("#hostname")).not.toBeEmpty();
  await expect(page.locator("#sizeCtls")).toBeHidden();
});

test("game board: the scoreboard by default, the Field view posts and back, Try it asks for a sample, hidden on older firmware", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#sportCtls")).toBeVisible();
  const board = page.getByRole("combobox", { name: "Game board", exact: true });
  await expect(board).toHaveAccessibleDescription(/^How a football game in progress shows on the main board\. .* keep the scoreboard\.$/);
  await expect(board).toHaveValue("0");
  await expect(board.locator("option")).toHaveText(["Scoreboard", "Field view"]);
  await board.selectOption({ label: "Field view" });
  await expectSet(request, { sportview: "1" });
  await expect.poll(async () => (await deviceState(request)).sportview).toBe(1);
  await page.reload();
  await expect(board).toHaveValue("1");
  await board.selectOption({ label: "Scoreboard" });
  await expectSet(request, { sportview: "0" });
  await expect.poll(async () => (await deviceState(request)).sportview).toBe(0);
  // The sizes stay as they were
  const s = await deviceState(request);
  expect([s.clocksize, s.textsize]).toEqual([0, 0]);
  await page.locator("#sportCtls").getByRole("button", { name: "Field view", exact: true }).click();
  await expect
    .poll(async () => (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/action").map((p) => p.q.do))
    .toContain("field");
  // Firmware from before the Field view sends no game board.
  await reset(request, { sportview: null, areadetail: null });
  await page.reload();
  await expect(page.locator("#hostname")).not.toBeEmpty();
  await expect(page.locator("#sportCtls")).toBeHidden();
});

test("game details: a switch under a second area's clock, scores, team or live games, off by default, never with a display", async ({ page, request }) => {
  await reset(request, { panels: 2, rows: 2 });
  await page.goto("/");
  const sw = page.getByRole("switch", { name: "Game details", exact: true });
  // Off on two rows of two is the clock
  await expect(page.locator("#areaDetailRow")).toBeVisible();
  await expect(sw).not.toBeChecked();
  await sw.click();
  await expectSet(request, { areadetail: "1" });
  await expect(sw).toBeChecked();
  await expect.poll(async () => (await deviceState(request)).areadetail).toBe(true);
  // The choice under it stays
  expect((await deviceState(request)).split).toBe(0);
  const split = page.getByRole("combobox", { name: /^Shows/ });
  for (const v of ["1", "2", "3", "4"]) {
    await split.selectOption(v);
    await expect(page.locator("#areaDetailRow")).toBeVisible();
    // Each post lands before the next reset
    await expect.poll(async () => (await deviceState(request)).split).toBe(Number(v));
  }
  await reset(request, { panels: 4, display: 1, split: 5, areadetail: true,
                         displays: [{ id: 0, key: "gameday", name: "Scoreboard", split: 5 }, { id: 1, key: "f1", name: "F1", split: 6 }] });
  await page.reload();
  await expect(page.locator("#splitCtls")).toBeVisible();
  await expect(page.locator("#areaDetailRow")).toBeHidden();
  // Nothing in the area: nothing to switch
  await reset(request, { panels: 4, split: 0 });
  await page.reload();
  await expect(page.locator("#splitCtls")).toBeVisible();
  await expect(page.locator("#areaDetailRow")).toBeHidden();
  await reset(request, { panels: 4, split: 4, split_now: "detail", areadetail: true });
  await page.reload();
  await expect(page.locator("#areaDetailRow")).toBeVisible();
  // Older firmware: no switch
  await reset(request, { panels: 4, split: 4, areadetail: null });
  await page.reload();
  await expect(page.locator("#splitCtls")).toBeVisible();
  await expect(page.locator("#areaDetailRow")).toBeHidden();
});

const PGA = { l: "pga", id: 1106, abbr: "PGA", name: "PGA Tour" };

test("a golf tour is a team on the Golf tab, and its leaderboard shows on the board", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await page.locator("#pick").click();
  await page.locator(".tabs button", { hasText: "Golf" }).click();
  await expect(page.locator(".tabs button.on")).toHaveText("Golf");
  await expect(page.locator("#tiles .tile .n")).toHaveText(["PGA Tour", "LPGA Tour"]);
  await expect(page.locator("#tiles .tile .a")).toHaveText(["Golf · PGA", "Golf · LPGA"]);
  await page.locator("#tiles .tile", { hasText: "PGA Tour" }).first().click();
  await expectSet(request, { team: "pga:1106" });

  await reset(request, {
    team: PGA, next: [], status: "World Wide Technology Championship | Round 2 | 1 James -15",
    game: {
      s: "IN", l: "pga", sport: 5, gn: "World Wide Technology Championship", id: "401850979",
      golf: { st: "Round 2", ph: 1, round: 2, rows: [
        { p: "1", n: "James", s: "-15", t: "F" }, { p: "2", n: "Malnati", s: "-14", t: "12" },
        { p: "T4", n: "McCarthy", s: "E", t: "F" }, { p: "T4", n: "Jaeger", s: "+2", t: "8:27p" }] },
    },
  });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("LIVE");
  await expect(page.locator("#gname")).toHaveText("World Wide Technology Championship");
  await expect(page.locator("#golf")).toBeVisible();
  await expect(page.locator("#golfSt")).toHaveText("Round 2");
  await expect(page.locator("#golfRows li")).toHaveCount(4);
  await expect(page.locator("#golfRows .n")).toHaveText(["James", "Malnati", "McCarthy", "Jaeger"]);
  await expect(page.locator("#golfRows .p")).toHaveText(["1", "2", "T4", "T4"]);
  await expect(page.locator("#golfRows .s.u")).toHaveText(["-15", "-14"]);
  await expect(page.locator("#golfRows .s.o")).toHaveText(["+2"]);
  await expect(page.locator("#golfRows .t")).toHaveText(["F", "12", "F", "8:27p"]);
  await expect(page.locator("#board .row")).toBeHidden();
  await expect(page.locator("#curName")).toHaveText("PGA Tour");
  await expect(page.locator("#curLg")).toHaveText("Golf");
  await expect(page.locator("#upnext")).toBeHidden();

  // The picker opens on the Golf tab for a tour, LPGA's included
  await reset(request, { team: { l: "lpga", id: 1107, abbr: "LPGA", name: "LPGA Tour" }, next: [] });
  await page.reload();
  await page.locator("#pick").click();
  await expect(page.locator(".tabs button.on")).toHaveText("Golf");
  await expect(page.locator("#tiles .tile.on .n")).toHaveText("LPGA Tour");
  await page.getByRole("button", { name: "Close" }).click();

  // Nothing listed for the tour
  await reset(request, { team: PGA, next: [], game: { s: "NOT_FOUND", l: "pga" } });
  await page.reload();
  await expect(page.locator("#msg")).toHaveText("No upcoming event for this tour");
  await expect(page.locator("#golf")).toBeHidden();
});

test("a golf event before it starts shows its dates, and a final the next event", async ({ page, request }) => {
  await reset(request, {
    team: PGA, next: [], tz_iana: "America/Chicago",
    game: { s: "PRE", l: "pga", sport: 5, gn: "Charles Schwab Cup Championship", id: "401832050",
            golf: { st: "Upcoming", ph: 0, start: 1794459600, end: 1794718800, rows: [] } },
  });
  await page.goto("/");
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await expect(page.locator("#golfWhen")).toHaveText("Nov 12-15");
  await expect(page.locator("#golfRows li")).toHaveCount(0);

  await reset(request, {
    team: PGA, next: [], tz_iana: "America/Chicago",
    game: { s: "POST", l: "pga", sport: 5, gn: "Korn Ferry Tour Championship", id: "401837451", done: true,
            golf: { st: "Final", ph: 3, rows: [{ p: "1", n: "Hitt", s: "-20", t: "", w: true }, { p: "2", n: "Brown", s: "-18", t: "" }],
                    next: { name: "The RSM Classic", start: 1795064400, end: 1795323600 } } },
  });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("FINAL");
  await expect(page.locator("#golfWhen")).toHaveText("Next: The RSM Classic, Nov 19-22");
  await expect(page.locator("#golfRows li.w .n")).toHaveText("Hitt");
});

const F1 = { l: "f1", id: 2030, abbr: "F1", name: "Formula 1" };

test("a racing series is a team on the Racing tab, and its session's order shows on the board", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await page.locator("#pick").click();
  await page.locator(".tabs button", { hasText: "Racing" }).click();
  await expect(page.locator(".tabs button.on")).toHaveText("Racing");
  await expect(page.locator("#tiles .tile .n")).toHaveText(["Formula 1", "NASCAR Cup Series"]);
  await expect(page.locator("#tiles .tile .a")).toHaveText(["Racing · F1", "Racing · NASCAR"]);
  // ESPN has no NASCAR logo: its tile shows none rather than a broken image
  await expect(page.locator("#tiles .tile", { hasText: "NASCAR" }).locator("img")).toBeHidden();
  await expect(page.locator("#tiles .tile", { hasText: "Formula 1" }).locator("img")).toHaveAttribute("src", /leagues\/500-dark\/f1\.png$/);
  await page.locator("#tiles .tile", { hasText: "Formula 1" }).first().click();
  await expectSet(request, { team: "f1:2030" });

  // Between sessions: the last one's order, car numbers and gaps, and the next session
  await reset(request, {
    team: F1, next: [], tz_iana: "America/Chicago",
    status: "MSC Cruises Sao Paulo Grand Prix | Practice 2 final | 1 Antonelli 1:10.763",
    game: {
      s: "IN", l: "f1", sport: 6, gn: "MSC Cruises Sao Paulo Grand Prix", id: "600057448",
      race: { st: "Practice 2 final", ph: 2, start: 1793979000, end: 1794157200, loc: "Autodromo Jose Carlos Pace",
              nx: "Practice 3", at: 1794065400, rows: [
                { p: "1", n: "Antonelli", v: "12", d: "1:10.763" }, { p: "2", n: "Norris", v: "1", d: "+0.253" },
                { p: "3", n: "Verstappen", v: "3", d: "+0.259" }] },
    },
  });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("PRACTICE 2 FINAL");
  await expect(page.locator("#gname")).toHaveText("MSC Cruises Sao Paulo Grand Prix");
  await expect(page.locator("#golf")).toBeVisible();
  await expect(page.locator("#golf")).toHaveClass(/race/);
  await expect(page.locator("#golfSt")).toHaveText("Practice 2 final");
  await expect(page.locator("#golfWhen")).toHaveText("Next: Practice 3, Sat 9:30 AM");
  await expect(page.locator("#golfRows .p")).toHaveText(["1", "2", "3"]);
  await expect(page.locator("#golfRows .n")).toHaveText(["Antonelli", "Norris", "Verstappen"]);
  await expect(page.locator("#golfRows .s")).toHaveText(["12", "1", "3"]);
  await expect(page.locator("#golfRows .t")).toHaveText(["1:10.763", "+0.253", "+0.259"]);
  await expect(page.locator("#board .row")).toBeHidden();
  await expect(page.locator("#curName")).toHaveText("Formula 1");
  await expect(page.locator("#curLg")).toHaveText("Racing");

  // The race final: the winner in gold, and the next race weekend
  await reset(request, {
    team: F1, next: [], tz_iana: "America/Chicago",
    game: {
      s: "POST", l: "f1", sport: 6, gn: "MSC Cruises Sao Paulo Grand Prix", id: "600057448", done: true,
      race: { st: "Final", ph: 3, rows: [{ p: "1", n: "Antonelli", v: "12", d: "", w: true }, { p: "2", n: "Norris", v: "1", d: "+3.120" }],
              next: { name: "Heineken Las Vegas Grand Prix", start: 1795134600, end: 1795320000 } },
    },
  });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("FINAL");
  await expect(page.locator("#golfRows li.w .n")).toHaveText("Antonelli");
  await expect(page.locator("#golfWhen")).toHaveText("Next: Heineken Las Vegas Grand Prix, Nov 19-21");

  // The picker opens on the Racing tab for a series, NASCAR's included
  await reset(request, { team: { l: "nascar", id: 2021, abbr: "NASCAR", name: "NASCAR Cup Series" }, next: [] });
  await page.reload();
  await expect(page.locator("#curLogo")).toBeHidden();
  await page.locator("#pick").click();
  await expect(page.locator(".tabs button.on")).toHaveText("Racing");
  await expect(page.locator("#tiles .tile.on .n")).toHaveText("NASCAR Cup Series");
  await page.getByRole("button", { name: "Close" }).click();

  // Nothing listed for the series
  await reset(request, { team: F1, next: [], game: { s: "NOT_FOUND", l: "f1" } });
  await page.reload();
  await expect(page.locator("#msg")).toHaveText("No upcoming race for this series");
  await expect(page.locator("#golf")).toBeHidden();
});

test("golf and racing stay out of favorites, Live games and On now", async ({ page, request }) => {
  let golfReads = 0;
  await page.route("https://site.api.espn.com/apis/site/v2/sports/golf/**", (route) => {
    golfReads++;
    return route.fulfill({ json: { events: [] } });
  });
  await page.route("https://site.api.espn.com/apis/site/v2/sports/racing/**", (route) => {
    golfReads++;
    return route.fulfill({ json: { events: [] } });
  });
  await reset(request);
  await page.goto("/");
  // Adding a favorite: no Golf or Racing tab, and no tour or series in the search
  await page.locator("#favAdd").click();
  await expect(page.locator("#modal")).toHaveClass(/open/);
  await expect(page.locator(".tabs button", { hasText: "Golf" })).toBeHidden();
  await expect(page.locator(".tabs button", { hasText: "Racing" })).toBeHidden();
  // "pga", not "tour": the Asheville Tourists are a team
  for (const q of ["pga", "golf", "racing", "formula", "nascar"]) {
    await page.locator("#q").fill(q);
    await expect(page.locator("#tiles .none")).toHaveText("No team matches");
  }
  await page.getByRole("button", { name: "Close" }).click();
  // Choosing the team: the Golf tab is back, and the tour is found by its
  // name or by "golf"
  await page.locator("#pick").click();
  await expect(page.locator(".tabs button", { hasText: "Golf" })).toBeVisible();
  await page.locator("#q").fill("pga tour");
  await expect(page.locator("#tiles .tile .n")).toHaveText(["PGA Tour", "LPGA Tour"]);
  await page.locator("#q").fill("golf");
  await expect(page.locator("#tiles .tile .n")).toHaveText(["PGA Tour", "LPGA Tour"]);
  await expect(page.locator(".tabs button", { hasText: "Racing" })).toBeVisible();
  await page.locator("#q").fill("racing");
  await expect(page.locator("#tiles .tile .n")).toHaveText(["Formula 1", "NASCAR Cup Series"]);
  await page.locator("#q").fill("formula");
  await expect(page.locator("#tiles .tile .n")).toHaveText(["Formula 1"]);
  await page.locator("#q").fill("nascar");
  await expect(page.locator("#tiles .tile .n")).toHaveText(["NASCAR Cup Series"]);
  // On now never reads a golf or racing scoreboard
  await page.locator(".tabs button", { hasText: "On now" }).click();
  await expect(page.locator("#tiles .none")).toHaveText("No games today");
  expect(golfReads).toBe(0);
  await page.getByRole("button", { name: "Close" }).click();
  // Live games' chips are the twelve leagues it scans
  await reset(request, { mode: 5, live: ["mlb"], live_auto: false });
  await page.reload();
  await expect(page.locator("#liveChips .chip")).toHaveText(["NFL", "NCAAF", "MLB", "MiLB", "MLS", "EPL", "NBA", "WNBA", "NCAAM", "NHL", "AHL", "ECHL"]);
  expect(golfReads).toBe(0);
});

test("ticker, celebration and startup switches post 0 and 1", async ({ page, request }) => {
  await reset(request, { play: false });
  await page.goto("/");
  await expect(page.locator('.sw[data-set="down"]')).toHaveClass(/\bon\b/);
  await page.locator('.sw[data-set="down"]').click();
  await expectSet(request, { down: "0" });
  await page.locator('.sw[data-set="play"]').click();
  await expectSet(request, { play: "1" });
  await page.locator('.sw[data-set="bootaddr"]').click();
  await expectSet(request, { bootaddr: "0" });
  await page.locator('.sw[data-set="today"]').click();
  await expectSet(request, { today: "1" });
  await expect(page.locator('.sw[data-set="down"]')).not.toHaveClass(/\bon\b/);
  await expect(page.locator('.sw[data-set="play"]')).toHaveClass(/\bon\b/);
});

test("big-play switches post the alert mask, for the sports the panel follows", async ({ page, request }) => {
  const sw = (name) => page.getByRole("switch", { name, exact: true });
  const ALL = 1048575;  // every alert type on (kAlertBits in set_request.h)
  // A Cowboys panel with no favorites: football's switches only.
  await reset(request, { favs: [{}, {}, {}, {}] });
  await page.goto("/");
  await expect(sw("Football: Touchdown")).toBeChecked();
  await expect(sw("Football: Fumble recovery")).toBeChecked();
  await expect(sw("Baseball: Walk-off")).toBeHidden();
  await expect(sw("Basketball: Lead change")).toBeHidden();
  await expect(sw("Favorite teams only")).not.toBeChecked();
  // Interception is bit 5, safety bit 4.
  await sw("Football: Interception").click();
  await expectSet(request, { alerts: String(ALL - 32) });
  await expect(sw("Football: Interception")).not.toBeChecked();
  await sw("Football: Safety").click();
  await expectSet(request, { alerts: String(ALL - 32 - 16) });
  await expect(sw("Football: Safety")).not.toBeChecked();
  await expect(sw("Football: Touchdown")).toBeChecked();
  expect((await deviceState(request)).alerts).toBe(ALL - 48);
  await sw("Football: Interception").click();
  await expectSet(request, { alerts: String(ALL - 16) });
  await sw("Favorite teams only").click();
  await expectSet(request, { alertfav: "1" });
  await expect(sw("Favorite teams only")).toBeChecked();
  // Play animations: on by default
  await expect(sw("Play animations")).toBeChecked();
  await sw("Play animations").click();
  await expectSet(request, { anim: "0" });
  await expect(sw("Play animations")).not.toBeChecked();
  await page.locator("#animTryRow").getByRole("button", { name: "Run", exact: true }).click();
  await expect
    .poll(async () => (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/action").map((p) => p.q.play))
    .toContain("run");
  await page.locator("#animTryRow").getByRole("button", { name: "Field goal" }).click();
  await expect
    .poll(async () => (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/action").map((p) => p.q.play))
    .toContain("fg");
  await page.locator("#animTryRow").getByRole("button", { name: "2-pt" }).click();
  await expect
    .poll(async () => (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/action").map((p) => p.q.play))
    .toContain("two");
  await page.locator("#animTryRow").getByRole("button", { name: "Goal (soccer)" }).click();
  await expect
    .poll(async () => (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/action").map((p) => p.q.play))
    .toContain("soccer");
  await page.locator("#animTryRow").getByRole("button", { name: "Goal (hockey)" }).click();
  await expect
    .poll(async () => (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/action").map((p) => p.q.play))
    .toContain("hockey");

  // A Yankees panel with an Arsenal and a Pacers favorite.
  await reset(request, {
    team: { l: "mlb", id: 10, abbr: "NYY", name: "New York Yankees" },
    favs: [{ l: "epl", id: 359, abbr: "ARS", name: "Arsenal" }, { l: "nba", id: 11, abbr: "IND", name: "Indiana Pacers" }, {}, {}],
    alerts: ALL - (1 << 18),
  });
  await page.reload();
  await expect(sw("Football: Touchdown")).toBeHidden();
  await expect(sw("Hockey: Goal")).toBeHidden();
  await expect(sw("Baseball: Grand slam")).toBeChecked();
  await expect(sw("Soccer: Red card")).toBeChecked();
  await expect(sw("Basketball: Final")).not.toBeChecked();
  await sw("Basketball: Final").click();
  await expectSet(request, { alerts: String(ALL) });
  await expect(sw("Basketball: Final")).toBeChecked();

  // A minor league team alone counts as baseball
  await reset(request, { team: { l: "milb", id: 234, abbr: "DUR", name: "Durham Bulls" }, favs: [{}, {}, {}, {}] });
  await page.reload();
  await expect(sw("Baseball: Runs")).toBeVisible();
  await expect(sw("Baseball: Walk-off")).toBeChecked();
  await expect(sw("Football: Touchdown")).toBeHidden();
  await expect(sw("Soccer: Goal")).toBeHidden();
  await expect(sw("Count and at-bat")).toBeVisible();
  await expect(sw("Down and distance")).toBeHidden();
  // Favorite players' switch shows whatever the sports.
  await expect(page.locator("#alertCtls .alertSport:visible .sub")).toHaveText(["Baseball", "Favorite players"]);
  await expect(page.locator("#alertCtls .alertSport:visible").first()).toContainText("every minor league run");
  // Same with MiLB as the only Live games league
  await reset(request, { team: {}, favs: [{}, {}, {}, {}], live_auto: false, live: ["milb"] });
  await page.reload();
  await expect(sw("Baseball: Grand slam")).toBeVisible();
  await expect(sw("Hockey: Goal")).toBeHidden();

  // An AHL or ECHL team counts as hockey
  await reset(request, { team: { l: "ahl", id: 324, abbr: "SYR", name: "Syracuse Crunch" }, favs: [{}, {}, {}, {}] });
  await page.reload();
  await expect(sw("Hockey: Goal")).toBeVisible();
  await expect(sw("Baseball: Runs")).toBeHidden();
  await expect(sw("Football: Touchdown")).toBeHidden();
  await expect(sw("Count and at-bat")).toBeHidden();
  await expect(page.locator("#alertCtls .alertSport:visible .sub")).toHaveText(["Hockey", "Favorite players"]);
  await expect(page.locator("#alertCtls .alertSport:visible").first()).toContainText("AHL and ECHL games too");
  await reset(request, { team: {}, favs: [{}, {}, {}, {}], live_auto: false, live: ["echl"] });
  await page.reload();
  await expect(sw("Hockey: Goal")).toBeVisible();
  await expect(sw("Soccer: Goal")).toBeHidden();

  // Nothing picked: every sport's.
  await reset(request, { team: {}, favs: [{}, {}, {}, {}] });
  await page.reload();
  await expect(sw("Hockey: Goal")).toBeVisible();
  await expect(sw("Soccer: Goal")).toBeVisible();
  await expect(page.locator("#alertCtls .ctl")).toHaveCount(20);
  // Headings keep the other cards' spacing above them
  const heads = page.locator("#alertCtls .alertSport .sub");
  await expect(heads).toHaveCount(6);
  // Favorite players' switch is the last bit, whatever the sports.
  await expect(sw("Favorite players: Scores")).toBeChecked();
  await sw("Favorite players: Scores").click();
  await expectSet(request, { alerts: String(ALL - (1 << 19)) });
  await expect(sw("Favorite players: Scores")).not.toBeChecked();
  for (const h of await heads.all()) await expect(h).toHaveCSS("margin-top", "14px");

  // Firmware from before alerts: no switches, no Favorite teams only.
  await reset(request, { alerts: null, alertfav: null, anim: null });
  await page.reload();
  await expect(sw("Opponent scores too")).toBeVisible();
  await expect(page.locator("#alertCtls")).toBeHidden();
  await expect(page.locator("#alertFavRow")).toBeHidden();
  await expect(page.locator("#animRow")).toBeHidden();
  await expect(page.locator("#animTryRow")).toBeHidden();
});

test("Try it says what it plays, and plays nothing off the Scoreboard page", async ({ page, request }) => {
  const actions = async () => (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/action").map((p) => p.q);
  await reset(request);
  await page.goto("/");
  const row = page.locator("#animTryRow");
  // The hints say what shows: a live game, or SAMPLE
  await expect(row.locator("label small")).toHaveText(/^Plays a sample now .* marked SAMPLE, /);
  await expect(page.locator("#sportCtls .ctl").filter({ has: page.locator("#fieldTry") }).locator("label small"))
    .toHaveText(/^During a football game, shows that game's own field .* for 15 seconds\. With no football game on, shows a sample marked SAMPLE\./);
  // The hint keeps the row; the buttons go under it
  const [label, buttons] = await Promise.all([row.locator("label").boundingBox(), row.locator(".trybtns").boundingBox()]);
  expect(label.width).toBeGreaterThan(300);
  expect(buttons.y).toBeGreaterThanOrEqual(label.y + label.height);
  await row.getByRole("button", { name: "Extra point" }).click();
  await expect(page.locator("#toast")).toHaveText("Playing on the panel");
  await expect.poll(actions).toContainEqual({ do: "anim", play: "pat" });
  await row.getByRole("button", { name: "Return" }).click();
  await expect.poll(actions).toContainEqual({ do: "anim", play: "ret" });
  await page.locator("#fieldTry").click();
  await expect(page.locator("#toast")).toHaveText("Showing the Field view on the panel");
  await expect.poll(actions).toContainEqual({ do: "field" });

  // Weather on the main board: no sample field
  await reset(request, { displays: WX_DISPLAYS, display: 4 });
  await page.reload();
  await expect(page.getByRole("combobox", { name: "Showing" })).toHaveValue("display:4");
  await page.locator("#fieldTry").click();
  await expect(page.locator("#toast")).toHaveText("Set Showing to Scoreboard to try it");
  // The Clock page: no play either
  await reset(request);
  const clock = { id: "select/Select Page", domain: "select", name: "Select Page", state: "Clock", value: "Clock", option: ["Scoreboard", "Clock"] };
  await page.route("**/events", (route) => route.fulfill({
    status: 200, contentType: "text/event-stream", body: "event: state\ndata: " + JSON.stringify(clock) + "\n\n",
  }));
  await page.reload();
  await expect(page.getByRole("combobox", { name: "Showing" })).toHaveValue("Clock");
  await row.getByRole("button", { name: "Pass" }).click();
  await expect(page.locator("#toast")).toHaveText("Set Showing to Scoreboard to try it");
  await sleep(300);
  expect(await actions()).toEqual([]);
});

test("big plays in other games: the switches and the stay post their settings", async ({ page, request }) => {
  const sw = (name) => page.getByRole("switch", { name, exact: true });
  const stay = page.getByRole("combobox", { name: "Stay on a big play" });
  await reset(request, {});
  await page.goto("/");
  await expect(sw("Switch to big plays in other games")).toBeChecked();
  await expect(sw("Switch from my team")).not.toBeChecked();
  await expect(stay).toHaveValue("60");
  await sw("Switch to big plays in other games").click();
  await expectSet(request, { watch: "0" });
  await expect(sw("Switch to big plays in other games")).not.toBeChecked();
  await sw("Switch from my team").click();
  await expectSet(request, { watchmine: "1" });
  await expect(sw("Switch from my team")).toBeChecked();
  await stay.selectOption("180");
  await expectSet(request, { watchstay: "180" });
  await expect.poll(async () => (await deviceState(request)).watchstay).toBe(180);

  // A stay the list doesn't have still shows.
  await reset(request, { watchstay: 40 });
  await page.reload();
  await expect(stay).toHaveValue("40");

  // Firmware from before the watcher: none of the three.
  await reset(request, { watch: null, watchstay: null, watchmine: null });
  await page.reload();
  await expect(sw("Opponent scores too")).toBeVisible();
  await expect(page.locator("#watchRow")).toBeHidden();
  await expect(page.locator("#watchStayRow")).toBeHidden();
  await expect(page.locator("#watchMineRow")).toBeHidden();
});

test("a screen reader gets each control's name, role and state", async ({ page, request }) => {
  await reset(request, { play: false });
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/on/);
  await expect(page.locator("#conn")).toHaveAttribute("aria-live", "polite");
  await expect(page.locator("#toast")).toHaveAttribute("role", "status");

  await expect(page.getByRole("switch", { name: "Down and distance" })).toBeChecked();
  await expect(page.getByRole("switch", { name: "Last play" })).not.toBeChecked();
  await page.getByRole("switch", { name: "Last play" }).click();
  await expectSet(request, { play: "1" });
  await expect(page.getByRole("switch", { name: "Last play" })).toBeChecked();
  // The entity controls built from the event stream
  await expect(page.getByRole("switch", { name: "Panel on" })).toBeChecked();
  await expect(page.getByRole("slider", { name: "Brightness", exact: true })).toHaveValue("128");
  await expect(page.getByRole("combobox", { name: /^Idle display/ })).toHaveValue("0");
  await expect(page.getByRole("switch", { name: "Night hours" })).not.toBeChecked();
  await expect(page.getByRole("slider", { name: "Ticker speed" })).toHaveValue("5");
  await expect(page.getByRole("combobox", { name: "Showing" })).toHaveValue("Scoreboard");

  const modes = page.getByRole("group", { name: "Mode" });
  await expect(modes.getByRole("button", { pressed: true })).toHaveText("My team");
  await expect(modes.getByRole("button", { pressed: false })).toHaveText(["Live games", "Favorite teams"]);
  await expect(page.getByRole("button", { name: /^One 128x64 panel/ })).toHaveAttribute("aria-pressed", "true");
  await expect(page.getByRole("button", { name: "One 64x64 panel" })).toHaveAttribute("aria-pressed", "false");

  // The picker's league tabs: one selected, in the Tab order, the arrow keys move between them.
  await page.getByRole("button", { name: "Change team" }).click();
  await expect(page.getByRole("searchbox", { name: "Search teams" })).toBeFocused();
  const tabs = page.getByRole("tablist", { name: "Leagues" });
  await expect(tabs.getByRole("tab", { selected: true })).toHaveText("NFL");
  await expect(tabs.locator('[tabindex="0"]')).toHaveText("NFL");
  await tabs.getByRole("tab", { name: "NFL" }).press("ArrowRight");
  await expect(tabs.getByRole("tab", { selected: true })).toHaveText("NCAAF");
  await expect(tabs.getByRole("tab", { name: "NCAAF" })).toBeFocused();
  await expect(page.getByRole("tabpanel").locator(".tile .a").first()).toContainText("NCAAF");
  await page.keyboard.press("End");
  await expect(tabs.getByRole("tab", { selected: true })).toHaveText("Racing");
  await page.keyboard.press("ArrowRight");
  await expect(tabs.getByRole("tab", { selected: true })).toHaveText("On now");
  await expect(tabs.locator('[tabindex="0"]')).toHaveText("On now");
  await page.getByRole("button", { name: "Close" }).click();

  await reset(request, { mode: 5, live: ["mlb", "nhl"], live_auto: false });
  await page.reload();
  await expect(modes.getByRole("button", { pressed: true })).toHaveText("Live games");
  const chips = page.getByRole("group", { name: "Leagues" });
  await expect(chips.getByRole("button", { pressed: true })).toHaveText(["MLB", "NHL"]);
  await chips.getByRole("button", { name: "NBA", exact: true }).click();
  await expectSet(request, { live: "mlb,nhl,nba" });
  await expect(chips.getByRole("button", { pressed: true })).toHaveText(["MLB", "NBA", "NHL"]);
});

test("bar build: no switch, a bar beta note and an email with the panel's name", async ({ page, request }) => {
  await reset(request, { autoupd: null, bar: { report: "support@example.com" } });
  await page.goto("/");
  await expect(page.locator("#hostname")).not.toBeEmpty();
  await expect(page.locator("#autoupdRow")).toBeHidden();
  await expect(page.locator("#barRow")).toBeVisible();
  await expect(page.locator("#barReport")).toBeVisible();
  const href = await page.locator("#barReport").getAttribute("href");
  expect(href).toMatch(/^mailto:support@example\.com\?subject=Bar%20panel%20gameday-2f6a70&body=/);
  expect(decodeURIComponent(href.split("body=")[1])).toContain("Panel: gameday-2f6a70");

  // No report address: the note stays, the button goes.
  await reset(request, { autoupd: null, bar: {} });
  await page.goto("/");
  await expect(page.locator("#hostname")).not.toBeEmpty();
  await expect(page.locator("#barRow")).toBeVisible();
  await expect(page.locator("#barReport")).toBeHidden();

  await reset(request);
  await page.goto("/");
  await expect(page.locator("#hostname")).not.toBeEmpty();
  await expect(page.locator("#barRow")).toBeHidden();
});

test("favorites post the whole list in order on add, move and remove", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  const rows = page.locator("#favCtls .ctl.fav");
  await expect(rows).toHaveCount(3);
  await expect(rows.nth(0).locator("small")).toHaveText("NFL · remote button 1");

  await page.locator("#favAdd").click();
  await expect(page.locator("#modal")).toHaveClass(/open/);
  await page.locator(".tabs button", { hasText: "MLB" }).click();
  await page.locator("#tiles .tile", { hasText: "New York Yankees" }).click();
  await expectSet(request, { favs: "nfl:6,nfl:34,ncaa:145,mlb:10" });
  await expect(page.locator("#modal")).not.toHaveClass(/open/);
  await expect(rows).toHaveCount(4);
  await expect(rows.nth(3).locator("label")).toHaveText(/^4\. New York Yankees/);

  await rows.nth(0).getByRole("button", { name: "Move down" }).click();
  await expectSet(request, { favs: "nfl:34,nfl:6,ncaa:145,mlb:10" });
  await rows.nth(2).getByRole("button", { name: "Remove" }).click();
  await expectSet(request, { favs: "nfl:34,nfl:6,mlb:10" });
  await expect(page.locator("#favCtls .ctl.fav label")).toHaveText([
    /^1\. Houston Texans/, /^2\. Dallas Cowboys/, /^3\. New York Yankees/,
  ]);
});

test("moving and removing favorites from the keyboard keeps the focus on the list", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  const rows = page.locator("#favCtls .ctl.fav");
  await expect(rows).toHaveCount(3);
  // Move down follows the team it moved, so Enter again moves it on.
  await rows.nth(0).getByRole("button", { name: "Move down" }).focus();
  await page.keyboard.press("Enter");
  await expectSet(request, { favs: "nfl:34,nfl:6,ncaa:145" });
  await expect(rows.nth(1).getByRole("button", { name: "Move down" })).toBeFocused();
  await page.keyboard.press("Enter");
  await expectSet(request, { favs: "nfl:34,ncaa:145,nfl:6" });
  await expect(rows.nth(2).getByRole("button", { name: "Move down" })).toBeFocused();
  // Remove lands on the row that took its place, or on the one above for the last row.
  await rows.nth(0).getByRole("button", { name: "Remove" }).focus();
  await page.keyboard.press("Enter");
  await expectSet(request, { favs: "ncaa:145,nfl:6" });
  await expect(rows.nth(0).getByRole("button", { name: "Remove" })).toBeFocused();
  await rows.nth(1).getByRole("button", { name: "Remove" }).focus();
  await page.keyboard.press("Enter");
  await expectSet(request, { favs: "ncaa:145" });
  await expect(rows.nth(0).getByRole("button", { name: "Remove" })).toBeFocused();
  await page.keyboard.press("Enter");
  await expectSet(request, { favs: "" });
  await expect(page.locator("#favAdd")).toBeFocused();
  await expect(page.locator("#favCtls .ctl.fav label")).toHaveCount(0);
});

test("the favorites list stops offering Add a favorite at the panel's limit", async ({ page, request }) => {
  const mlb = (n) => Array.from({ length: n }, (_, i) => ({ l: "mlb", id: i + 1 }));
  await reset(request, { favs: mlb(15) });
  await page.goto("/");
  await expect(page.locator("#favCtls .ctl.fav")).toHaveCount(15);
  await expect(page.locator("#favAdd")).toBeVisible();

  await reset(request, { favs: mlb(16) });
  await page.reload();
  await expect(page.locator("#favCtls .ctl.fav")).toHaveCount(16);
  await expect(page.locator("#favAdd")).toBeHidden();
  // Past the four remote slots a row has no remote button.
  await expect(page.locator("#favCtls .ctl.fav").nth(4).locator("small")).toHaveText("MLB");
});

test("a favorite names the remote button the panel gives it, with an empty slot before it", async ({ page, request }) => {
  // Slots 1 and 3 emptied on their own (fav1=none, fav3=none): the panel keeps
  // the Texans on button 2 and the Cowboys on button 4.
  await reset(request, { favs: [{}, { l: "nfl", id: 34 }, {}, { l: "nfl", id: 6 }] });
  await page.goto("/");
  const rows = page.locator("#favCtls .ctl.fav");
  await expect(rows.locator("label")).toHaveText([/^1\. Houston Texans/, /^2\. Dallas Cowboys/]);
  await expect(rows.locator("small")).toHaveText(["NFL · remote button 2", "NFL · remote button 4"]);

  // A move posts the whole list, which the panel saves from slot 1.
  await rows.nth(0).getByRole("button", { name: "Move down" }).click();
  await expectSet(request, { favs: "nfl:6,nfl:34" });
  await expect(rows.locator("small")).toHaveText(["NFL · remote button 1", "NFL · remote button 2"]);
});

test("Live games chips post the leagues, and move an old live mode to mode 5", async ({ page, request }) => {
  await reset(request, { mode: 5, live: ["mlb", "nhl"], live_auto: false });
  await page.goto("/");
  await expect(page.locator("#livebar")).toBeVisible();
  await expect(page.locator("#modes button.on")).toHaveText("Live games");
  await expect(page.locator("#liveChips .chip")).toHaveText(["NFL", "NCAAF", "MLB", "MiLB", "MLS", "EPL", "NBA", "WNBA", "NCAAM", "NHL", "AHL", "ECHL"]);
  await expect(page.locator("#liveChips .chip.on")).toHaveText(["MLB", "NHL"]);
  await page.locator("#liveChips .chip", { hasText: /^NBA$/ }).click();
  await expectSet(request, { live: "mlb,nhl,nba" });
  await expect(page.locator("#liveChips .chip.on")).toHaveText(["MLB", "NBA", "NHL"]);

  // The last league can't be switched off.
  await reset(request, { mode: 5, live: ["mlb"], live_auto: false });
  await page.reload();
  await page.locator("#liveChips .chip", { hasText: /^MLB$/ }).click();
  await expect(page.locator("#toast")).toHaveText("Pick at least one league");
  expect(await sets(request)).toEqual([]);

  // Mode 2 (live college football, from before) reads as Live games with NCAAF on.
  await reset(request, { mode: 2 });
  await page.reload();
  await expect(page.locator("#modes button.on")).toHaveText("Live games");
  await expect(page.locator("#liveChips .chip.on")).toHaveText(["NCAAF"]);
  await page.locator("#liveChips .chip", { hasText: /^NFL$/ }).click();
  await expectSet(request, { live: "ncaa,nfl", mode: "5" });
});

const chip = (page, tab) => page.locator("#liveChips .chip", { hasText: new RegExp("^" + tab + "$") });
const chipsOn = (page) => page.locator("#liveChips .chip.on");

test("Live games chips match the panel through taps, a slow re-read, mode switches and a reload", async ({ page, request }) => {
  // The steps from the reported bug: an old Live college panel, MLB on, NCAAF off,
  // Favorite teams and back. The re-read after each tap is still out when
  // the next tap comes.
  await reset(request, { mode: 2 });
  await page.goto("/");
  await expect(chipsOn(page)).toHaveText(["NCAAF"]);
  await slowReads(page, 1000);
  await chip(page, "MLB").click();
  await expect(chipsOn(page)).toHaveText(["NCAAF", "MLB"]);
  await sleep(600);
  await chip(page, "NCAAF").click();
  await expect(chipsOn(page)).toHaveText(["MLB"]);
  await staysAs(chipsOn(page), ["MLB"], 2500);

  await page.locator('#modes button[data-mode="4"]').click();
  await expect(page.locator("#favbar")).toBeVisible();
  await sleep(600);
  await page.locator('#modes button[data-mode="5"]').click();
  await expect(page.locator("#livebar")).toBeVisible();
  await staysAs(chipsOn(page), ["MLB"], 2500);

  expect(await sets(request)).toEqual([{ live: "ncaa,mlb", mode: "5" }, { live: "mlb" }, { mode: "4" }, { mode: "5" }]);
  const st = await deviceState(request);
  expect([st.mode, st.live]).toEqual([5, ["mlb"]]);
  await page.reload();
  await expect(chipsOn(page)).toHaveText(["MLB"]);
});

test("chip taps faster than the page re-reads each save the list on screen", async ({ page, request }) => {
  await reset(request, { mode: 5, live: ["mlb"], live_auto: false });
  await page.goto("/");
  await expect(chipsOn(page)).toHaveText(["MLB"]);
  await slowReads(page, 1000);
  await chip(page, "NBA").click();
  await chip(page, "NHL").click();
  await chip(page, "MLB").click();
  await expect(chipsOn(page)).toHaveText(["NBA", "NHL"]);
  await expect.poll(() => sets(request)).toEqual([{ live: "mlb,nba" }, { live: "mlb,nba,nhl" }, { live: "nba,nhl" }]);
  await staysAs(chipsOn(page), ["NBA", "NHL"], 2500);
  expect((await deviceState(request)).live).toEqual(["nba", "nhl"]);
});

test("a league chip keeps the keyboard focus through its post and the re-reads after it", async ({ page, request }) => {
  await reset(request, { mode: 5, live: ["mlb"], live_auto: false });
  await page.goto("/");
  await expect(chipsOn(page)).toHaveText(["MLB"]);
  await chip(page, "NBA").focus();
  await page.keyboard.press("Enter");
  await expectSet(request, { live: "mlb,nba" });
  await expect(chipsOn(page)).toHaveText(["MLB", "NBA"]);
  // A Game Status event re-reads the state document, as a live game does every few seconds.
  await sleep(800);
  await expect(chip(page, "NBA")).toBeFocused();
  await page.keyboard.press("Tab");
  await expect(chip(page, "WNBA")).toBeFocused();
  await page.keyboard.press("Space");
  await expectSet(request, { live: "mlb,nba,wnba" });
  await sleep(800);
  await expect(chip(page, "WNBA")).toBeFocused();
});

test("Live games bar says when the leagues are automatic, and goes back to automatic", async ({ page, request }) => {
  const lg = page.locator("#liveLg");
  const back = page.locator("#liveAuto");
  // Nothing picked: the leagues of the team and favorites (NFL and NCAAF in the mock), drawn as a suggestion.
  await reset(request, { mode: 5 });
  await page.goto("/");
  await expect(lg).toHaveText("Moves on when it ends, or after Switch every. Leagues follow your team and favorites. Tap a league to choose by hand:");
  await expect(page.locator("#liveChips")).toHaveClass(/auto/);
  await expect(chipsOn(page)).toHaveText(["NFL", "NCAAF"]);
  await expect(back).toBeHidden();

  // The first tap posts the whole list with the tap applied, and the bar
  // turns manual before the device answers.
  await slowReads(page, 1000);
  await chip(page, "MLB").click();
  await expect(lg).toHaveText("Moves on when it ends, or after Switch every. Leagues:");
  await expect(page.locator("#liveChips")).not.toHaveClass(/auto/);
  await expect(back).toBeVisible();
  await expectSet(request, { live: "nfl,ncaa,mlb" });
  await staysAs(lg, ["Moves on when it ends, or after Switch every. Leagues:"], 1500);
  expect((await deviceState(request)).live_auto).toBe(false);

  // Back to automatic posts an empty list and the device works the leagues out again.
  await back.click();
  await expectSet(request, { live: "" });
  await expect(lg).toContainText("Leagues follow your team and favorites.");
  await expect(back).toBeHidden();
  await staysAs(lg, ["Moves on when it ends, or after Switch every. Leagues follow your team and favorites. Tap a league to choose by hand:"], 1500);
  await expect(chipsOn(page)).toHaveText(["NFL", "NCAAF"]);
  const st = await deviceState(request);
  expect([st.live_auto, st.live]).toEqual([true, ["nfl", "ncaa"]]);
  expect(await sets(request)).toEqual([{ live: "nfl,ncaa,mlb" }, { live: "" }]);

  // An old football live mode has fixed leagues: no automatic wording, no link.
  await reset(request, { mode: 2 });
  await page.reload();
  await expect(lg).toHaveText("Moves on when it ends, or after Switch every. Leagues:");
  await expect(back).toBeHidden();
});

test("Live games bar says when nothing is live and the panel shows your team or finals", async ({ page, request }) => {
  const name = page.locator("#liveName");
  await reset(request, { mode: 5, live: ["mlb"], live_auto: false });
  await page.goto("/");
  await expect(name).toHaveText("Following a random game in progress");

  await reset(request, { mode: 5, live: ["mlb"], live_auto: false, fallback: true });
  await page.reload();
  await expect(name).toHaveText("No live game right now, showing your team until one starts");
  await expect(page.locator("#liveLg")).toHaveText("Leagues:");

  await reset(request, { mode: 5, team: {}, recap: true, game: { s: "POST", l: "mlb" } });
  await page.reload();
  await expect(name).toHaveText("No live game right now, showing recent finals");
  await expect(page.locator("#liveLg")).toHaveText("Leagues follow your team and favorites. Tap a league to choose by hand:");
});

test("Follow this game shows in Live games and Favorite teams with a game up, and posts follow 1 and 0", async ({ page, request }) => {
  const bar = page.locator("#followbar");
  const sw = page.getByRole("switch", { name: "Follow this game" });
  const name = page.locator("#followName");
  // My team follows one team already
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await expect(bar).toBeHidden();

  // Live games, on a game it picked
  const g = (await deviceState(request)).game;
  await reset(request, { mode: 5, game: { ...g, ...LIVE } });
  await page.reload();
  await expect(bar).toBeVisible();
  await expect(sw).not.toBeChecked();
  await expect(name).toHaveText("Follow this game");
  await expect(page.locator("#followLg")).toHaveText("Keep this game on the panel until it ends, instead of switching to another game.");
  await sw.click();
  await expectSet(request, { follow: "1" });
  await expect(sw).toBeChecked();
  await expect(name).toHaveText("Following this game");
  await expect(page.locator("#followLg")).toHaveText(/Turn this off to go back to switching games\.$/);
  await expect(bar).toHaveClass(/\bon\b/);
  await expect(page.locator("#liveName")).toHaveText("Staying on the game you follow");
  await expect(page.locator("#liveLg")).toHaveText("Leagues follow your team and favorites. Tap a league to choose by hand:");
  await expect.poll(async () => (await deviceState(request)).follow).toBe(true);
  await sw.click();
  await expectSet(request, { follow: "0" });
  await expect(sw).not.toBeChecked();
  await expect(name).toHaveText("Follow this game");
  await expect(page.locator("#liveName")).toHaveText("Following a random game in progress");
  await expect.poll(async () => (await deviceState(request)).follow).toBe(false);

  // Old football live modes count as Live games
  await reset(request, { mode: 2 });
  await page.reload();
  await expect(bar).toBeVisible();

  // Hidden over a fallback card, recent finals or no game
  await reset(request, { mode: 5, fallback: true });
  await page.reload();
  await expect(page.locator("#liveName")).toHaveText("No live game right now, showing your team until one starts");
  await expect(bar).toBeHidden();
  await reset(request, { mode: 5, team: {}, recap: true, game: { s: "POST", l: "mlb" } });
  await page.reload();
  await expect(page.locator("#liveName")).toHaveText("No live game right now, showing recent finals");
  await expect(bar).toBeHidden();
  await reset(request, { mode: 5, game: { s: "NOT_FOUND" } });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("NO GAME");
  await expect(bar).toBeHidden();

  // Favorite teams: the favorite on the board
  const t = (abbr, tname, id) => ({ l: "nfl", id, abbr, name: tname });
  await reset(request, {
    mode: 4,
    shown: 1,
    next: [{ slot: 1, t: t("DAL", "Dallas Cowboys", 6), id: "401772001", s: "PRE", kick: 1792531500, oi: 21, oa: "PHI", ts: 0, os: 0, tv: "FOX", detail: "" }],
  });
  await page.reload();
  await expect(page.locator("#favName")).toHaveText("Cycling through your favorites");
  await expect(bar).toBeVisible();
  await expect(page.locator("#followLg")).toHaveText("Keep this game on the panel until its final has been up for After the final, instead of moving to another favorite.");
  await sw.click();
  await expectSet(request, { follow: "1" });
  await expect(sw).toBeChecked();
  await expect(page.locator("#favName")).toHaveText("Following Dallas Cowboys");
  await expect(page.locator("#followLg")).toHaveText("The panel stays on this game until its final has been up for After the final. Turn this off to go back to your favorites.");

  // A favorite's last final is over already: nothing to follow
  await reset(request, {
    mode: 4,
    shown: 1,
    game: { ...g, s: "POST", ts: 24, os: 17 },
    next: [{ slot: 1, t: t("DAL", "Dallas Cowboys", 6), id: "401772001", s: "POST", kick: 1792531500, oi: 21, oa: "PHI", ts: 24, os: 17, tv: "FOX", detail: "Final" }],
  });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("FINAL");
  await expect(page.locator("#favName")).toHaveText("Cycling through your favorites");
  await expect(bar).toBeHidden();
  // Nor a Live games final before it moves on
  await reset(request, { mode: 5, game: { ...g, ...LIVE, s: "POST" } });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("FINAL");
  await expect(bar).toBeHidden();

  // Favorite teams with no favorites runs as My team
  await reset(request, { mode: 4, favs: [{}, {}, {}, {}] });
  await page.reload();
  await expect(page.locator("#favName")).toHaveText("No favorites set yet");
  await expect(bar).toBeHidden();

  // Firmware from before the switch
  await reset(request, { mode: 5, game: { ...g, ...LIVE }, follow: null });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("LIVE");
  await expect(bar).toBeHidden();
});

test("Follow this game during another game's big play follows the game the panel was showing", async ({ page, request }) => {
  const bar = page.locator("#followbar");
  const sw = page.getByRole("switch", { name: "Follow this game" });
  await reset(request);
  const g = (await deviceState(request)).game;
  // A big-play visit, even to a game just ended
  await reset(request, { mode: 5, game: { ...g, ...LIVE, s: "POST" }, visit: true, visit_follow: true });
  await page.goto("/");
  await expect(page.locator("#gstate")).toHaveText("FINAL");
  await expect(bar).toBeVisible();
  await expect(sw).not.toBeChecked();
  await expect(page.locator("#followLg")).toHaveText("The panel is showing a big play in another game. Turn this on to go straight back to the game it was showing and keep it on the panel until it ends.");
  await sw.click();
  await expectSet(request, { follow: "1" });
  await expect.poll(async () => (await deviceState(request)).visit).toBe(false);
  await expect(sw).toBeChecked();
  await expect(page.locator("#followLg")).toHaveText("The panel stays on this game until it ends. Turn this off to go back to switching games.");
  // Favorite teams says After the final
  await reset(request, { mode: 4, shown: 1, game: { ...g, ...LIVE }, visit: true, visit_follow: true });
  await page.reload();
  await expect(bar).toBeVisible();
  await expect(page.locator("#followLg")).toHaveText("The panel is showing a big play in another game. Turn this on to go straight back to the game it was showing and keep it on the panel until its final has been up for After the final.");
  // Hidden when the shown game can no longer be followed
  await reset(request, { mode: 5, game: { ...g, ...LIVE }, visit: true, visit_follow: false });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("LIVE");
  await expect(bar).toBeHidden();
  await reset(request, { mode: 4, shown: 1, game: { ...g, ...LIVE }, visit: true, visit_follow: false });
  await page.reload();
  await expect(bar).toBeHidden();
  // Not in My team, which has nothing to follow
  await reset(request, { mode: 0, visit: true, visit_follow: true });
  await page.reload();
  await expect(bar).toBeHidden();
});

test("Follow this game shows what the panel has, turns off on an open page when the panel lets go, and a follow the panel ignored goes back off", async ({ page, request }) => {
  const sw = page.getByRole("switch", { name: "Follow this game" });
  const bar = page.locator("#followbar");
  const name = page.locator("#followName");
  await reset(request);
  const g = (await deviceState(request)).game;
  // Following, as the state document says
  await reset(request, { mode: 5, game: { ...g, ...LIVE }, follow: true });
  await page.clock.install();
  await page.goto("/");
  await expect(sw).toBeChecked();
  await expect(name).toHaveText("Following this game");
  await expect(page.locator("#followLg")).toHaveText("The panel stays on this game until it ends. Turn this off to go back to switching games.");

  // Game ended: the switch stays on over the final
  await reset(request, { mode: 5, game: { ...g, ...LIVE, s: "POST" }, follow: true });
  await page.clock.fastForward(16000);
  await expect(page.locator("#gstate")).toHaveText("FINAL");
  await expect(bar).toBeVisible();
  await expect(sw).toBeChecked();
  // Panel let go after the final: the switch hides
  await reset(request, { mode: 5, game: { ...g, ...LIVE, s: "POST" }, follow: false });
  await page.clock.fastForward(16000);
  await expect(bar).toBeHidden();

  // Panel let go mid-game, as over the API: switch off
  await reset(request, { mode: 5, game: { ...g, ...LIVE }, follow: true });
  await page.clock.fastForward(16000);
  await expect(sw).toBeChecked();
  await reset(request, { mode: 5, game: { ...g, ...LIVE }, follow: false });
  await page.clock.fastForward(16000);
  await expect(sw).not.toBeChecked();
  await expect(name).toHaveText("Follow this game");
  await expect(page.locator("#liveName")).toHaveText("Following a random game in progress");

  // Answered but not taken: the tap shows, then reverts
  await page.route("**/gameday/set*", (route) => route.fulfill({ json: { ok: true } }));
  const posted = page.waitForRequest((r) => r.url().includes("/gameday/set?follow=1"));
  await sw.click();
  expect(await sw.getAttribute("aria-checked")).toBe("true");
  await posted;
  await expect(sw).not.toBeChecked();
  await expect(page.locator("#followName")).toHaveText("Follow this game");
});

test("a slow settings post isn't overtaken by the next tap's", async ({ page, request }) => {
  await reset(request, { mode: 5, live: ["mlb"], live_auto: false });
  await page.goto("/");
  await expect(chipsOn(page)).toHaveText(["MLB"]);
  await slowFirstPost(page, 800);
  await chip(page, "NBA").click();
  await chip(page, "NHL").click();
  await expect.poll(() => sets(request)).toEqual([{ live: "mlb,nba" }, { live: "mlb,nba,nhl" }]);
  expect((await deviceState(request)).live).toEqual(["mlb", "nba", "nhl"]);
  await expect(chipsOn(page)).toHaveText(["MLB", "NBA", "NHL"]);
});

test("switching modes away and back before the page re-reads saves the last mode", async ({ page, request }) => {
  await reset(request, { mode: 5, live: ["mlb"], live_auto: false });
  await page.goto("/");
  await expect(page.locator("#livebar")).toBeVisible();
  await slowReads(page, 1000);
  // Straight through: each tap's bar shows at once, before any re-read.
  await page.locator('#modes button[data-mode="4"]').click();
  expect(await page.locator("#favbar").isVisible()).toBe(true);
  await page.locator('#modes button[data-mode="0"]').click();
  expect(await page.locator("#teambar").isVisible()).toBe(true);
  await page.locator('#modes button[data-mode="5"]').click();
  expect(await page.locator("#livebar").isVisible()).toBe(true);
  await expect.poll(() => sets(request)).toEqual([{ mode: "4" }, { mode: "0" }, { mode: "5" }]);
  await staysAs(page.locator("#modes button.on"), ["Live games"], 2500);
  await expect(chipsOn(page)).toHaveText(["MLB"]);
  expect((await deviceState(request)).mode).toBe(5);
});

test("a chip tap the panel never got goes back to what the panel has", async ({ page, request }) => {
  await reset(request, { mode: 2 }, ["set"]);
  await page.goto("/");
  await expect(chipsOn(page)).toHaveText(["NCAAF"]);
  await chip(page, "MLB").click();
  await expect(page.locator("#toast")).toHaveText("Device did not respond (HTTP 500). Try again.");
  await expect(chipsOn(page)).toHaveText(["NCAAF"]);
  await expect(page.locator("#modes button.on")).toHaveText("Live games");
  expect((await deviceState(request)).mode).toBe(2);
});

test("install updates automatically: off by default, posts 0 and 1, hidden when the firmware has no such setting", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  const sw = page.locator('.sw[data-set="autoupd"]');
  await expect(page.locator("#autoupdRow")).toBeVisible();
  await expect(sw).not.toHaveClass(/\bon\b/);
  await sw.click();
  await expectSet(request, { autoupd: "1" });
  await expect(sw).toHaveClass(/\bon\b/);
  await sw.click();
  await expectSet(request, { autoupd: "0" });

  await reset(request, { autoupd: null });
  await page.goto("/");
  await expect(page.locator("#hostname")).not.toBeEmpty();
  await expect(page.locator("#autoupdRow")).toBeHidden();
});

test("follow beta: off by default, posts 0 and 1, hidden when the firmware has no beta channel", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  const sw = page.locator('.sw[data-set="beta"]');
  await expect(page.locator("#betaRow")).toBeVisible();
  await expect(sw).not.toHaveClass(/\bon\b/);
  await sw.click();
  await expectSet(request, { beta: "1" });
  await expect(sw).toHaveClass(/\bon\b/);
  await sw.click();
  await expectSet(request, { beta: "0" });

  await reset(request, { beta: null });
  await page.goto("/");
  await expect(page.locator("#hostname")).not.toBeEmpty();
  await expect(page.locator("#betaRow")).toBeHidden();
});

test("the update switches show a tap at once and keep it through a slow re-read", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator('.sw[data-set="autoupd"]')).not.toHaveClass(/\bon\b/);
  await slowReads(page, 1000);
  await page.locator('.sw[data-set="autoupd"]').click();
  await page.locator('.sw[data-set="beta"]').click();
  await staysAs(page.locator('.sw.on[data-set="autoupd"], .sw.on[data-set="beta"]'), ["", ""], 2500);
  expect(await sets(request)).toEqual([{ autoupd: "1" }, { beta: "1" }]);
  const st = await deviceState(request);
  expect([st.autoupd, st.beta]).toEqual([true, true]);
});

test("betas come before their release: the release replaces a beta, and a beta behind the release is no update", async ({ page, request }) => {
  await reset(request, { beta: true });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "", release_url: "" };
  let entity = { ...fw, value: "1.5.6-beta.812", current_version: "1.5.5" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
  await page.goto("/");
  await expect(page.locator("#fwText")).toHaveText("Update available: v1.5.6-beta.812");
  await expect(page.locator("#fwInstall")).toBeVisible();

  // The next beta is newer than the last.
  entity = { ...fw, value: "1.5.6-beta.813", current_version: "1.5.6-beta.812" };
  await page.reload();
  await expect(page.locator("#fwText")).toHaveText("Update available: v1.5.6-beta.813");

  // Follow beta on a panel that already runs the release: that release's beta is behind it.
  entity = { ...fw, value: "1.5.6-beta.813", current_version: "1.5.6" };
  await page.reload();
  await expect(page.locator("#fwText")).toHaveText("You're ahead of the latest beta, v1.5.6");
  await expect(page.locator("#fwInstall")).toBeHidden();
  // Check for updates says nothing about the older beta it found.
  await page.locator("#actions button", { hasText: "Check for updates" }).click();
  await expect(page.locator("#fwText")).toHaveText("You're ahead of the latest beta, v1.5.6", { timeout: 8000 });
  await expect(page.locator("#toast")).not.toContainText("Update available");

  // Beta turned off on a beta build: the release it led up to replaces it.
  await reset(request, { beta: false });
  entity = { ...fw, value: "1.5.6", current_version: "1.5.6-beta.813" };
  await page.reload();
  await expect(page.locator("#fwText")).toHaveText("Update available: v1.5.6");
  await expect(page.locator("#fwInstall")).toBeVisible();
  await page.locator("#actions button", { hasText: "Check for updates" }).click();
  await expect(page.locator("#toast")).toHaveText("Update available: v1.5.6", { timeout: 8000 });

  // An older release is still behind a beta of the next one.
  entity = { ...fw, value: "1.5.5", current_version: "1.5.6-beta.813" };
  await page.reload();
  await expect(page.locator("#fwText")).toHaveText("You're ahead of the latest release, v1.5.6-beta.813");
  await expect(page.locator("#fwSub")).toContainText("The newest release is v1.5.5. Nothing to install.");
  await expect(page.locator("#fwInstall")).toBeHidden();

  // A bar build reads the beta feed too.
  await reset(request, { autoupd: null, bar: { report: "support@example.com" } });
  entity = { ...fw, value: "1.5.6-beta.812", current_version: "1.5.6-beta.813" };
  await page.reload();
  await expect(page.locator("#fwText")).toHaveText("You're ahead of the latest beta, v1.5.6-beta.813");
  await expect(page.locator("#fwSub")).toContainText("The newest beta is v1.5.6-beta.812. Nothing to install.");
});

test("an update on offer shows a bar at the top of the page with Install", async ({ page, request }) => {
  await reset(request, { autoupd: false });
  await page.setViewportSize({ width: 375, height: 812 });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "", release_url: "" };
  let entity = { ...fw, value: "1.5.6", current_version: "1.5.5" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
  await page.goto("/");
  const bar = page.locator("#updBar");
  await expect(bar).toContainText("Update available: v1.5.6");
  await expect(bar).toBeInViewport();
  await expect(page.locator("#updInstall")).toBeInViewport();

  // Install asks, as the Firmware box's own button does
  page.once("dialog", (d) => d.accept());
  await page.locator("#updInstall").click();
  await expect(page.locator("#fwText")).toHaveText("Installing v1.5.6");
  await expect(bar).toContainText("Installing v1.5.6. Keep the panel powered.");
  await expect(page.locator("#updInstall")).toBeHidden();

  // Up to date: no bar
  entity = { ...fw, state: "NO UPDATE", value: "1.5.6", current_version: "1.5.6" };
  await page.reload();
  await expect(page.locator("#fwText")).toHaveText("You're up to date, v1.5.6");
  await expect(bar).toBeHidden();

  // Later hides it for that version, across a reload
  entity = { ...fw, value: "1.5.6", current_version: "1.5.5" };
  await page.reload();
  await expect(bar).toBeVisible();
  await page.locator("#updLater").click();
  await expect(bar).toBeHidden();
  await page.reload();
  await expect(page.locator("#fwText")).toHaveText("Update available: v1.5.6");
  await expect(bar).toBeHidden();

  // A newer version brings it back, with the overnight word when on
  await reset(request, { autoupd: true });
  entity = { ...fw, value: "1.5.7", current_version: "1.5.5" };
  await page.reload();
  await expect(bar).toContainText("Update available: v1.5.7. It installs on its own between 3 and 5 AM.");

  // An older version on offer is no update
  entity = { ...fw, value: "1.5.4", current_version: "1.5.5" };
  await page.reload();
  await expect(page.locator("#fwText")).toHaveText("You're ahead of the latest release, v1.5.5");
  await expect(bar).toBeHidden();
});

test("Follow beta says the firmware box is checking until the beta feed answers", async ({ page, request }) => {
  await reset(request, { beta: false });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "", release_url: "" };
  let entity = { ...fw, value: "1.5.5", current_version: "1.5.6-beta.813" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
  await page.goto("/");
  await expect(page.locator("#fwText")).toHaveText("You're ahead of the latest release, v1.5.6-beta.813");
  await page.locator('.sw[data-set="beta"]').click();
  await expectSet(request, { beta: "1" });
  await staysAs(page.locator("#fwText"), ["Checking for the latest beta"], 2000);
  // The beta feed answers.
  entity = { ...fw, value: "1.5.6-beta.812", current_version: "1.5.6-beta.813" };
  await page.locator("#actions button", { hasText: "Check for updates" }).click();
  await expect(page.locator("#fwText")).toHaveText("You're ahead of the latest beta, v1.5.6-beta.813", { timeout: 8000 });
  await expect(page.locator("#fwSub")).toContainText("The newest beta is v1.5.6-beta.812.");
});

test("a Follow beta flip made on another page reaches the firmware box with the beta feed's answer", async ({ page, request }) => {
  await reset(request, { beta: false });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "", release_url: "" };
  let entity = { ...fw, value: "1.5.5", current_version: "1.5.6-beta.813" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
  await page.goto("/");
  await expect(page.locator("#fwText")).toHaveText("You're ahead of the latest release, v1.5.6-beta.813");
  // Another page turns Follow beta on, and the beta feed answers before this page re-reads the settings.
  await request.post("/gameday/set?beta=1");
  await slowReads(page, 6000);
  entity = { ...fw, value: "1.5.6-beta.812", current_version: "1.5.6-beta.813" };
  await page.locator("#actions button", { hasText: "Check for updates" }).click();
  await expect(page.locator("#fwText")).toHaveText("You're ahead of the latest beta, v1.5.6-beta.813", { timeout: 8000 });
  await expect(page.locator("#fwSub")).toContainText("The newest beta is v1.5.6-beta.812.");
});

test("a check right after a Follow beta flip that still finds the release feed's answer keeps checking", async ({ page, request }) => {
  await reset(request, { beta: false });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "", release_url: "" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: { ...fw, value: "1.5.5", current_version: "1.5.6-beta.813" } }));
  await page.goto("/");
  await expect(page.locator("#fwText")).toHaveText("You're ahead of the latest release, v1.5.6-beta.813");
  await page.locator('.sw[data-set="beta"]').click();
  await expectSet(request, { beta: "1" });
  // The beta feed hasn't answered yet, so the panel still offers the release feed's version.
  const checked = page.waitForResponse((r) => r.url().includes("/update/Firmware"), { timeout: 8000 });
  await page.locator("#actions button", { hasText: "Check for updates" }).click();
  await checked;
  await staysAs(page.locator("#fwText"), ["Checking for the latest beta"], 2000);
  await expect(page.locator("#fwInstall")).toBeHidden();
});

test("after a Follow beta flip the other feed's update can't be installed until this feed answers", async ({ page, request }) => {
  await reset(request, { beta: false });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "", release_url: "" };
  let entity = { ...fw, value: "1.5.6", current_version: "1.5.5" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
  await page.goto("/");
  await expect(page.locator("#fwText")).toHaveText("Update available: v1.5.6");
  await expect(page.locator("#fwInstall")).toBeVisible();
  await page.locator('.sw[data-set="beta"]').click();
  await expectSet(request, { beta: "1" });
  await expect(page.locator("#fwText")).toHaveText("Checking for the latest beta");
  await expect(page.locator("#fwInstall")).toBeHidden();
  await expect(page.locator("#fwSub")).not.toContainText("Release notes");
  // Still the release after a check: no beta answer.
  await page.locator("#actions button", { hasText: "Check for updates" }).click();
  await expect(page.locator("#toast")).toHaveText("Could not reach the update server. Try again in a minute.", { timeout: 8000 });
  await expect(page.locator("#fwText")).toHaveText("Checking for the latest beta");
  // The beta feed answers.
  entity = { ...fw, value: "1.5.7-beta.3", current_version: "1.5.5" };
  await page.locator("#actions button", { hasText: "Check for updates" }).click();
  await expect(page.locator("#fwText")).toHaveText("Update available: v1.5.7-beta.3", { timeout: 8000 });
  await expect(page.locator("#fwInstall")).toBeVisible();
  // Back off: the beta stays until the release answers.
  await page.locator('.sw[data-set="beta"]').click();
  await expectSet(request, { beta: "0" });
  await expect(page.locator("#fwText")).toHaveText("Checking for the latest release");
  await expect(page.locator("#fwInstall")).toBeHidden();
});

test("an install that doesn't start or fails says so at once and brings Install back", async ({ page, request }) => {
  await reset(request, { autoupd: false });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "", release_url: "" };
  const entity = { ...fw, value: "1.5.6", current_version: "1.5.5" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
  await page.goto("/");
  await expect(page.locator("#fwInstall")).toBeVisible();
  page.once("dialog", (d) => d.accept());
  await page.locator("#fwInstall").click();
  await expect(page.locator("#fwText")).toHaveText("Installing v1.5.6");
  await expect(page.locator("#gone")).toContainText("Installing v1.5.6");
  // Never went down, still offers it: no install.
  await expect(page.locator("#fwText")).toHaveText("The update to v1.5.6 didn't install", { timeout: 8000 });
  await expect(page.locator("#fwSub")).toContainText("The panel is still on v1.5.5. Install tries again.");
  await expect(page.locator("#fwInstall")).toBeVisible();
  await expect(page.locator("#gone")).toBeHidden();
  await expect(page.locator("#devicePeek")).toHaveText("Update didn't install");
  // The panel rereads; a newer offer reads as new.
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: { ...entity, value: "1.5.7" } }));
  await page.locator("#actions button", { hasText: "Check for updates" }).click();
  await expect(page.locator("#fwText")).toHaveText("Update available: v1.5.7", { timeout: 8000 });
});

test("an install still running keeps waiting for the panel", async ({ page, request }) => {
  await reset(request, { autoupd: false });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "", release_url: "" };
  let entity = { ...fw, value: "1.5.6", current_version: "1.5.5" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
  await page.goto("/");
  await expect(page.locator("#fwInstall")).toBeVisible();
  entity = { ...entity, state: "INSTALLING" };
  page.once("dialog", (d) => d.accept());
  await page.locator("#fwInstall").click();
  await staysAs(page.locator("#fwText"), ["Installing v1.5.6"], 6000);
  await expect(page.locator("#gone")).toContainText("Installing v1.5.6");
});

test("a setting changed during Check for updates leaves the firmware box checking", async ({ page, request }) => {
  await reset(request, { autoupd: false });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "", release_url: "" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: { ...fw, value: "1.5.6", current_version: "1.5.5" } }));
  await page.goto("/");
  await expect(page.locator("#fwText")).toHaveText("Update available: v1.5.6");
  await page.locator("#actions button", { hasText: "Check for updates" }).click();
  await expect(page.locator("#fwText")).toHaveText("Checking for updates");
  await page.locator('.sw[data-set="autoupd"]').click();
  await staysAs(page.locator("#fwText"), ["Checking for updates"], 2500);
  await expect(page.locator("#fwInstall")).toBeHidden();
  await expect(page.locator("#fwText")).toHaveText("Update available: v1.5.6", { timeout: 8000 });
  await expect(page.locator("#fwSub")).toContainText("It installs on its own between 3 and 5 AM.");
});

test("a setting changed while Check for updates waits for the panel's answer leaves the firmware box checking", async ({ page, request }) => {
  await reset(request, { autoupd: false });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "", release_url: "" };
  const entity = { ...fw, value: "1.5.6", current_version: "1.5.5" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
  await page.goto("/");
  await expect(page.locator("#fwText")).toHaveText("Update available: v1.5.6");
  // The panel takes 2.5 seconds to answer the check.
  await page.route("**/update/Firmware*", async (route) => {
    await sleep(2500);
    await route.fulfill({ json: entity });
  });
  await page.locator("#actions button", { hasText: "Check for updates" }).click();
  await sleep(4300);
  await page.locator('.sw[data-set="autoupd"]').click();
  await staysAs(page.locator("#fwText"), ["Checking for updates"], 1500);
  await expect(page.locator("#fwText")).toHaveText("Update available: v1.5.6", { timeout: 8000 });
  await expect(page.locator("#fwSub")).toContainText("It installs on its own between 3 and 5 AM.");
});

test("Check for updates gives up on a panel that never answers", async ({ page, request }) => {
  await reset(request, { autoupd: false });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "", release_url: "" };
  const entity = { ...fw, value: "1.5.6", current_version: "1.5.5" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
  await page.goto("/");
  await expect(page.locator("#fwText")).toHaveText("Update available: v1.5.6");
  await page.route("**/update/Firmware*", () => {});  // never answered
  const btn = page.locator("#actions button", { hasText: /Check/ });
  await btn.click();
  await expect(page.locator("#toast")).toHaveText("Device did not respond", { timeout: 15000 });
  await expect(btn).toHaveText("Check for updates");
  await expect(page.locator("#fwText")).toHaveText("Update available: v1.5.6");
});

test("the firmware box's overnight note shows when the panel's settings land after the update", async ({ page, request }) => {
  await reset(request, { autoupd: true });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "", release_url: "" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: { ...fw, value: "1.5.6", current_version: "1.5.5" } }));
  await slowReads(page, 2500);
  await page.goto("/");
  await expect(page.locator("#fwSub")).toContainText("It installs on its own between 3 and 5 AM.", { timeout: 8000 });
});

test("an update that rolled back says so and still offers Install", async ({ page, request }) => {
  await reset(request, { autoupd: true, update_failed: "2026.10.1" });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "", release_url: "" };
  let entity = { ...fw, value: "2026.10.1", current_version: "2026.10.0" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
  await page.goto("/");
  await expect(page.locator("#fwText")).toHaveText("The update to v2026.10.1 didn't take and the panel went back to v2026.10.0");
  await expect(page.locator("#fwSub")).toContainText("Install tries it again. It won't install this one on its own.");
  await expect(page.locator("#fwInstall")).toBeVisible();
  let asked = "";
  page.once("dialog", (d) => { asked = d.message(); d.dismiss(); });
  await page.locator("#fwInstall").click();
  expect(asked).toBe("Try v2026.10.1 again? It didn't take last time. The panel will reboot.");

  // Auto update off: nothing to say about the nightly install.
  await reset(request, { update_failed: "2026.10.1" });
  await page.reload();
  await expect(page.locator("#fwText")).toHaveText("The update to v2026.10.1 didn't take and the panel went back to v2026.10.0");
  await expect(page.locator("#fwSub")).not.toContainText("on its own");

  // The manifest moved past it: a plain update again.
  entity = { ...fw, value: "2026.10.2", current_version: "2026.10.0" };
  await reset(request, { autoupd: true, update_failed: "2026.10.1" });
  await page.reload();
  await expect(page.locator("#fwText")).toHaveText("Update available: v2026.10.2");
  await expect(page.locator("#fwSub")).toContainText("It installs on its own between 3 and 5 AM.");
});

test("an install that never restarts the panel stops the restart line once the page gives up waiting", async ({ page, request }) => {
  await reset(request);
  let entity = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "",
                 release_url: "", value: "2026.10.1", current_version: "2026.10.0" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
  await page.clock.install();
  await page.goto("/");
  await expect(page.locator("#fwText")).toHaveText("Update available: v2026.10.1");
  // The panel says it is installing and never restarts.
  entity = { ...entity, state: "INSTALLING" };
  page.once("dialog", (d) => d.accept());
  await page.locator("#fwInstall").click();
  await expect(page.locator("#fwText")).toHaveText("Installing v2026.10.1");
  await expect(page.locator("#gone")).toHaveText("Installing v2026.10.1. This page reloads when the panel is back.");
  await page.clock.fastForward("05:01");
  await expect(page.locator("#gone")).toBeHidden();
  await expect(page.locator("#fwText")).toHaveText("Installing v2026.10.1");
  // It ends, still offering the same version: Install is back.
  entity = { ...entity, state: "UPDATE AVAILABLE" };
  await page.locator("#actions button", { hasText: "Check for updates" }).click();
  await page.clock.fastForward("00:05");
  await expect(page.locator("#fwText")).toHaveText("Update available: v2026.10.1");
  await expect(page.locator("#fwInstall")).toBeVisible();
});

test("an install the panel never got doesn't claim it's installing", async ({ page, request }) => {
  await reset(request);
  const entity = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "",
                   release_url: "", value: "2026.10.1", current_version: "2026.10.0" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
  await page.route("**/update/Firmware/install*", (route) => route.fulfill({ status: 500, body: "" }));
  await page.goto("/");
  await expect(page.locator("#fwText")).toHaveText("Update available: v2026.10.1");
  page.once("dialog", (d) => d.accept());
  await page.locator("#fwInstall").click();
  await expect(page.locator("#toast")).toHaveText("Device did not respond (HTTP 500). Try again.");
  await expect(page.locator("#gone")).toBeHidden();
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await expect(page.locator("#fwText")).toHaveText("Update available: v2026.10.1");
  await expect(page.locator("#fwInstall")).toBeVisible();
});

test("the foot's Help link opens the docs on the site", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  const help = page.locator(".foot a", { hasText: "Help" });
  await expect(help).toHaveAttribute("href", "https://apolloautomation.github.io/gameday-scoreboard-main/docs/");
  await expect(help).toHaveAttribute("target", "_blank");
});

test("release notes link to the release's section of the site changelog, a beta to its commit", async ({ page, request }) => {
  await reset(request);
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "" };
  const commit = "https://github.com/ApolloAutomation/gameday-scoreboard-main/commit/abc1234";
  let entity = { ...fw, value: "2026.10.1", current_version: "2026.10.0", release_url: "https://github.com/ApolloAutomation/gameday-scoreboard-main/releases/tag/v2026.10.1" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
  const link = page.locator("#fwSub a", { hasText: "Release notes" });
  await page.goto("/");
  await expect(link).toHaveAttribute("href", "https://apolloautomation.github.io/gameday-scoreboard-main/changelog/#v2026.10.1");

  // Up to date: the running release's section.
  entity = { ...fw, state: "NO UPDATE", value: "2026.10.0", current_version: "2026.10.0", release_url: "" };
  await page.reload();
  await expect(link).toHaveAttribute("href", "https://apolloautomation.github.io/gameday-scoreboard-main/changelog/#v2026.10.0");

  // Follow beta on: a beta's notes.
  await reset(request, { beta: true });
  entity = { ...fw, value: "2026.10.1-beta.9", current_version: "2026.10.0", release_url: commit };
  await page.reload();
  await expect(link).toHaveAttribute("href", commit);
});

test("release notes link only to an https address", async ({ page, request }) => {
  await reset(request, { beta: true });
  const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "" };
  let entity = { ...fw, value: "2026.10.1-beta.9", current_version: "2026.10.0", release_url: "javascript:alert(1)" };
  await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
  const link = page.locator("#fwSub a", { hasText: "Release notes" });
  await page.goto("/");
  await expect(page.locator("#fwText")).toHaveText("Update available: v2026.10.1-beta.9");
  await expect(page.locator("#fwInstall")).toBeVisible();
  await expect(link).toHaveCount(0);

  // A release still links to its changelog section.
  await reset(request, { beta: false });
  entity = { ...entity, value: "2026.10.1" };
  await page.reload();
  await expect(link).toHaveAttribute("href", "https://apolloautomation.github.io/gameday-scoreboard-main/changelog/#v2026.10.1");
});

test("a team picked in My team stays on the page through a slow re-read", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#curName")).toHaveText("Dallas Cowboys");
  await slowReads(page, 1000);
  await page.locator("#pick").click();
  await page.locator(".tabs button", { hasText: "NHL" }).click();
  await page.locator("#tiles .tile", { hasText: "Anaheim Ducks" }).click();
  await expect(page.locator("#curName")).toHaveText("Anaheim Ducks");
  await staysAs(page.locator("#curName"), ["Anaheim Ducks"], 2500);
  expect((await deviceState(request)).team.id).toBe(25);
});

test("favorites and switches keep each tap through a slow re-read", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  const labels = page.locator("#favCtls .ctl.fav label");
  await expect(labels).toHaveCount(3);
  await slowReads(page, 1000);
  await page.locator("#favCtls .ctl.fav").nth(0).getByRole("button", { name: "Remove" }).click();
  await sleep(600);
  await page.locator("#favCtls .ctl.fav").nth(0).getByRole("button", { name: "Move down" }).click();
  await page.locator('.sw[data-set="opp"]').click();
  await sleep(600);
  await page.locator('.sw[data-set="down"]').click();
  const want = ["1. Ole Miss RebelsCollege football · remote button 1", "2. Houston TexansNFL · remote button 2"];
  await expect(labels).toHaveText(want);
  await expect(page.locator('.sw[data-set="down"]')).not.toHaveClass(/\bon\b/);
  await Promise.all([
    staysAs(labels, want, 2500),
    staysAs(page.locator('.sw.on[data-set="opp"], .sw.on[data-set="down"]'), [], 2500),
  ]);
  expect(await sets(request)).toEqual([
    { favs: "nfl:34,ncaa:145" }, { favs: "ncaa:145,nfl:34" }, { opp: "0" }, { down: "0" },
  ]);
  const st = await deviceState(request);
  expect([st.opp, st.down]).toEqual([false, false]);
});

test("situation switches: one per sport the panel follows, each posting its own key", async ({ page, request }) => {
  const sw = (name) => page.getByRole("switch", { name, exact: true });
  // Nothing picked yet: every sport's switch.
  await reset(request, { team: {}, favs: [{}, {}, {}, {}] });
  await page.goto("/");
  await expect(sw("Down and distance")).toBeVisible();
  await expect(sw("Count and at-bat")).toBeVisible();
  await expect(sw("Match stats")).toBeVisible();

  // A Yankees panel with an Arsenal favorite: baseball and soccer, no football.
  await reset(request, {
    team: { l: "mlb", id: 10, abbr: "NYY", name: "New York Yankees" },
    favs: [{ l: "epl", id: 359, abbr: "ARS", name: "Arsenal" }, {}, {}, {}],
  });
  await page.reload();
  await expect(sw("Down and distance")).toBeHidden();
  await expect(sw("Count and at-bat")).toBeVisible();
  await expect(sw("Match stats")).toBeVisible();
  await sw("Count and at-bat").click();
  await expectSet(request, { count: "0" });
  await expect(sw("Count and at-bat")).not.toBeChecked();
  await expect(sw("Match stats")).toBeChecked();
  await sw("Match stats").click();
  await expectSet(request, { match: "0" });
  const st = await deviceState(request);
  expect([st.down, st.count, st.match]).toEqual([true, false, false]);

  // Hockey only: no situation line, so no switch.
  await reset(request, { team: { l: "nhl", id: 25, abbr: "ANA", name: "Anaheim Ducks" }, favs: [{}, {}, {}, {}] });
  await page.reload();
  await expect(page.locator("#tickerCtls .ctl[data-sport]:visible")).toHaveCount(0);
  await expect(sw("Last play")).toBeVisible();

  // Live games leagues picked by hand count too.
  await reset(request, { team: { l: "nhl", id: 25, abbr: "ANA", name: "Anaheim Ducks" }, favs: [{}, {}, {}, {}],
    live_auto: false, live: ["nhl", "mls"] });
  await page.reload();
  await expect(sw("Match stats")).toBeVisible();
  await expect(sw("Down and distance")).toBeHidden();
});

test("live parts: game leaders, live odds and other scores start on, each posts its own key, hidden on older firmware", async ({ page, request }) => {
  const sw = (name) => page.getByRole("switch", { name, exact: true });
  await reset(request);
  await page.goto("/");
  for (const name of ["Game leaders", "Live odds", "Other scores"]) {
    await expect(sw(name)).toBeVisible();
    await expect(sw(name)).toBeChecked();
  }
  await sw("Game leaders").click();
  await expectSet(request, { lead: "0" });
  await sw("Other scores").click();
  await expectSet(request, { others: "0" });
  await expect(sw("Live odds")).toBeChecked();
  await sw("Live odds").click();
  await expectSet(request, { liveodds: "0" });
  let st = await deviceState(request);
  expect([st.lead, st.liveodds, st.others, st.odds, st.play]).toEqual([false, false, false, true, true]);
  await sw("Live odds").click();
  await expectSet(request, { liveodds: "1" });
  st = await deviceState(request);
  expect([st.lead, st.liveodds, st.others]).toEqual([false, true, false]);
  // Older firmware: no rows
  await reset(request, { lead: null, liveodds: null, others: null });
  await page.reload();
  await expect(sw("Last play")).toBeVisible();
  for (const name of ["Game leaders", "Live odds", "Other scores"])
    await expect(sw(name)).toBeHidden();
  // Golf alone has none; soccer alone has no leaders
  await reset(request, { team: { l: "pga", id: 1106, abbr: "PGA", name: "PGA Tour" }, favs: [{}, {}, {}, {}] });
  await page.reload();
  await expect(sw("Last play")).toBeVisible();
  for (const name of ["Game leaders", "Live odds", "Other scores"])
    await expect(sw(name)).toBeHidden();
  await reset(request, { team: { l: "mls", id: 18418, abbr: "ATX", name: "Austin FC" }, favs: [{}, {}, {}, {}] });
  await page.reload();
  await expect(sw("Game leaders")).toBeHidden();
  await expect(sw("Live odds")).toBeVisible();
  await expect(sw("Other scores")).toBeVisible();
});

test("the picker has a tab per league and follows a team from another sport", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await page.locator("#pick").click();
  // One Golf tab for both tours and one Racing tab for both series, after the leagues
  await expect(page.locator(".tabs button")).toHaveText(["On now", "NFL", "NCAAF", "MLB", "MiLB", "MLS", "EPL", "NBA", "WNBA", "NCAAM", "NHL", "AHL", "ECHL", "Golf", "Racing"]);
  await page.locator(".tabs button", { hasText: "NHL" }).click();
  await expect(page.locator(".tabs button.on")).toHaveText("NHL");
  await expect(page.locator("#tiles .tile")).toHaveCount(32);
  await page.locator("#tiles .tile", { hasText: "Anaheim Ducks" }).click();
  await expectSet(request, { team: "nhl:25" });
  await expect(page.locator("#curName")).toHaveText("Anaheim Ducks");
  await expect(page.locator("#curLg")).toHaveText("NHL");
});

test("minor league teams sit under their level in a MiLB tab, with MLB's logos", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await page.locator("#pick").click();
  await page.locator(".tabs button", { hasText: "MiLB" }).click();
  await expect(page.locator(".tabs button.on")).toHaveText("MiLB");
  await expect(page.locator("#tiles .tile")).toHaveCount(120);
  await expect(page.locator("#tiles .gh")).toHaveText(["Triple-A", "Double-A", "High-A", "Single-A"]);
  const bulls = page.locator("#tiles .tile", { hasText: "Durham Bulls" });
  await expect(bulls.locator(".a")).toHaveText("Triple-A · DUR");
  await expect(bulls.locator("img")).toHaveAttribute("src", "https://midfield.mlbstatic.com/v1/team/234/spots/64");
  // Search finds a level, across the tabs, without the headings
  await page.locator("#q").fill("single-a");
  await expect(page.locator("#tiles .tile")).toHaveCount(30);
  await expect(page.locator("#tiles .gh")).toHaveCount(0);
  await page.locator("#q").fill("bulls");
  await page.locator("#tiles .tile", { hasText: "Durham Bulls" }).click();
  await expectSet(request, { team: "milb:234" });
  await expect(page.locator("#curName")).toHaveText("Durham Bulls");
  await expect(page.locator("#curLg")).toHaveText("Minor league baseball, Triple-A");
  await expect(page.locator("#curLogo")).toHaveAttribute("src", "https://midfield.mlbstatic.com/v1/team/234/spots/64");
});

test("On now lists today's minor league games from MLB's stats service", async ({ page, request }) => {
  let asked = null;
  const side = (id, abbr, teamName, score) => ({ team: { id, abbreviation: abbr, teamName }, score });
  await page.route("https://statsapi.mlb.com/**", (route) => {
    asked = new URL(route.request().url());
    return route.fulfill({
      json: {
        dates: [{
          games: [
            { gamePk: 1, gameDate: "2026-07-04T17:05:00Z", status: { codedGameState: "F" },
              teams: { away: side(102, "RR", "Express", 9), home: side(2310, "RNO", "Aces", 8) },
              linescore: { currentInning: 11, scheduledInnings: 9 } },
            { gamePk: 2, gameDate: "2026-07-04T23:05:00Z", status: { codedGameState: "I" },
              teams: { away: side(235, "MEM", "Redbirds", 3), home: side(234, "DUR", "Bulls", 2) },
              linescore: { currentInning: 7, inningState: "Bottom", scheduledInnings: 9 } },
            { gamePk: 3, gameDate: "2026-07-04T23:35:00Z", status: { codedGameState: "D" },
              teams: { away: side(531, "SWB", "RailRiders"), home: side(552, "SYR", "Mets") } },
            { gamePk: 4, gameDate: "2026-07-05T00:05:00Z", status: { codedGameState: "S", startTimeTBD: false },
              teams: { away: side(564, "JAX", "Jumbo Shrimp"), home: side(235, "MEM", "Redbirds") } },
            // Doubleheader game 2: TBD, five minutes after game 1
            { gamePk: 5, gameDate: "2026-07-05T00:10:00Z", status: { codedGameState: "S", startTimeTBD: true },
              teams: { away: side(564, "JAX", "Jumbo Shrimp"), home: side(235, "MEM", "Redbirds") } },
          ],
        }],
      },
    });
  });
  await reset(request);
  await page.goto("/");
  await page.locator("#pick").click();
  // A game on opens the picker on On now
  await expect(page.locator(".tabs button.on")).toHaveText("On now");
  await expect(page.locator("#tiles .gh")).toHaveText(["Live now", "Later today", "Final", "Postponed or canceled"]);
  await expect(page.locator("#tiles .game .det")).toHaveText(["Bot 7th", /^7:05\sPM$/, "TBD", "Final/11", "Postponed"]);
  await expect(page.locator("#tiles .game.live .side img").first())
    .toHaveAttribute("src", "https://midfield.mlbstatic.com/v1/team/235/spots/64");
  expect(asked.searchParams.get("sportId")).toBe("11,12,13,14");
  expect(asked.searchParams.get("fields").split(",")).toContain("startTimeTBD");
  expect(asked.searchParams.get("date")).toMatch(/^\d{4}-\d{2}-\d{2}$/);
  await page.locator("#tiles .side", { hasText: "Bulls" }).click();
  await expectSet(request, { team: "milb:234" });
  await expect(page.locator("#curName")).toHaveText("Durham Bulls");
});

test("AHL and ECHL teams have their own tabs, with HockeyTech's logos", async ({ page, request }) => {
  let feedReads = 0;
  await page.route("https://lscluster.hockeytech.com/**", (route) => {
    feedReads++;
    return route.fulfill({ status: 403, body: "" });
  });
  await reset(request);
  await page.goto("/");
  await page.locator("#pick").click();
  await page.locator(".tabs button", { hasText: /^AHL$/ }).click();
  await expect(page.locator(".tabs button.on")).toHaveText("AHL");
  await expect(page.locator("#tiles .tile")).toHaveCount(32);
  await expect(page.locator("#tiles .gh")).toHaveCount(0);
  const crunch = page.locator("#tiles .tile", { hasText: "Syracuse Crunch" });
  await expect(crunch.locator(".a")).toHaveText("AHL · SYR");
  await expect(crunch.locator("img")).toHaveAttribute("src", "https://assets.leaguestat.com/ahl/logos/50x50/324.png");
  // A logo file named for its season
  await expect(page.locator("#tiles .tile", { hasText: "Cleveland Monsters" }).locator("img"))
    .toHaveAttribute("src", "https://assets.leaguestat.com/ahl/logos/50x50/373_94.png");
  // No small copy: the page uses the full-size logo
  await expect(page.locator("#tiles .tile", { hasText: "Hamilton Hammers" }).locator("img"))
    .toHaveAttribute("src", "https://assets.leaguestat.com/ahl/logos/457.png");
  await page.locator(".tabs button", { hasText: "ECHL" }).click();
  await expect(page.locator("#tiles .tile")).toHaveCount(30);
  await expect(page.locator("#tiles .tile", { hasText: "Greenville Swamp Rabbits" }).locator("img"))
    .toHaveAttribute("src", "https://assets.leaguestat.com/echl/logos/52.png");
  await page.locator("#tiles .tile", { hasText: "Rapid City Rush" }).click();
  await expectSet(request, { team: "echl:70" });
  await expect(page.locator("#curName")).toHaveText("Rapid City Rush");
  await expect(page.locator("#curLg")).toHaveText("ECHL");
  await expect(page.locator("#curLogo")).toHaveAttribute("src", "https://assets.leaguestat.com/echl/logos/50x50/70.png");
  // Search finds them by name across the tabs
  await page.locator("#pick").click();
  await page.locator("#q").fill("crunch");
  await expect(page.locator("#tiles .tile .n")).toHaveText(["Syracuse Crunch"]);
  // HockeyTech blocks browsers, so On now skips those leagues
  await page.locator("#q").fill("");
  await page.locator(".tabs button", { hasText: "On now" }).click();
  await expect(page.locator("#tiles .none")).toHaveText("No games today");
  expect(feedReads).toBe(0);
});

test("the picker's league tabs and Close fit on screen, on a small phone and on a computer", async ({ page, request }) => {
  await reset(request);
  for (const width of [320, 1280]) {
    await page.setViewportSize({ width, height: 700 });
    await page.goto("/");
    await page.locator("#pick").click();
    await expect(page.locator("#modal")).toHaveClass(/open/);
    const sheet = await page.locator(".sheet").evaluate((s) => [s.scrollWidth, s.clientWidth]);
    expect(sheet[0], `the sheet scrolls sideways at ${width}px`).toBeLessThanOrEqual(sheet[1]);
    await expect(page.locator("#close")).toBeInViewport({ ratio: 1 });
    for (const tab of await page.locator(".tabs button").all()) await expect(tab).toBeInViewport({ ratio: 1 });
    await page.locator("#close").click();
    await expect(page.locator("#modal")).not.toHaveClass(/open/);
  }
});

test("the picker is a dialog that keeps the keyboard inside and hands focus back when it closes", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#curName")).toHaveText("Dallas Cowboys");
  const inDialog = () => page.evaluate(() => !!document.activeElement.closest('[role="dialog"]'));
  await page.locator("#pick").focus();
  await page.keyboard.press("Enter");
  const dialog = page.getByRole("dialog", { name: "Choose a team" });
  await expect(dialog).toBeVisible();
  await expect(dialog).toHaveAttribute("aria-modal", "true");
  await expect(page.getByRole("searchbox", { name: "Search teams" })).toBeFocused();
  // Shift+Tab from the first control wraps to the last, Tab from the last back to the first.
  await page.keyboard.press("Shift+Tab");
  expect(await inDialog()).toBe(true);
  await page.keyboard.press("Tab");
  await expect(page.getByRole("searchbox", { name: "Search teams" })).toBeFocused();
  await page.keyboard.press("Escape");
  await expect(dialog).toBeHidden();
  await expect(page.locator("#pick")).toBeFocused();

  await page.locator("#favAdd").click();
  await expect(page.getByRole("dialog", { name: "Add a favorite" })).toBeVisible();
  await page.getByRole("button", { name: "Close" }).click();
  await expect(page.locator("#favAdd")).toBeFocused();
});

test("a timeout count ESPN didn't send hides that team's pips instead of showing them used", async ({ page, request }) => {
  await reset(request);
  const g = (await (await request.get("/gameday/state")).json()).game;
  await reset(request, { game: { ...g, ...LIVE, tt: -1, ot: 0 } });
  await page.goto("/");
  await expect(page.locator("#tA .pips")).toBeHidden();
  await expect(page.locator("#tB .pips")).toBeVisible();
  await expect(page.locator("#tB .pips i.on")).toHaveCount(0);  // a real 0 still shows all used
});

test("other sports show their situation line and no timeout pips", async ({ page, request }) => {
  const mlb = {
    s: "IN", l: "mlb", sport: 1, ta: "NYY", ti: 10, ts: 3, oa: "TOR", oi: 14, os: 2, p: 0, tt: 0, ot: 0,
    c: "Bot 7th", sit: "2-1", outs: 2, bases: 5, d: "", k: "", tc: "0C2340", oc: "134A8E", id: "401800001",
  };
  await reset(request, { team: { l: "mlb", id: 10, abbr: "NYY", name: "New York Yankees" }, game: mlb, next: [] });
  await page.goto("/");
  await expect(page.locator("#gstate")).toHaveText("LIVE");
  await expect(page.locator("#clock")).toHaveText("Bot 7th");
  await expect(page.locator("#down")).toHaveText("2-1, 2 outs");
  await expect(page.locator("#tA .pips")).toBeHidden();
  await expect(page.locator("#tB .pips")).toBeHidden();

  const nhl = { ...mlb, l: "nhl", sport: 3, ta: "ANA", ti: 25, oa: "LA", oi: 8, c: "12:04 - 2nd", sit: "Series tied 2-2", outs: -1 };
  await reset(request, { game: nhl, next: [] });
  await page.reload();
  await expect(page.locator("#down")).toHaveText("Series tied 2-2");
});

test("timezone follows the browser, or a zone picked by hand", async ({ page, request }) => {
  await reset(request, { tz: 0, tz_name: "US Eastern", tz_auto: true });
  await page.goto("/");
  await expectSet(request, { tz: "1" }); // the browser is pinned to America/Chicago
  await expect(page.locator("#toast")).toHaveText("Timezone set to US Central from this browser");
  await expect(page.locator("#tzline")).toContainText("US Central · set from this browser");

  await page.locator("#tzline .lnk", { hasText: "choose manually" }).click();
  await expect(page.locator("#tzpick")).toBeVisible();
  await page.locator("#tzsel").selectOption({ label: "US Pacific" });
  await expectSet(request, { tzauto: "0", tz: "4" });
  await expect(page.locator("#tzline")).toContainText("US Pacific · chosen by hand");
});

// Ojinaga keeps US Central time and Ciudad Juarez US Mountain time, both on
// US daylight saving dates, so a browser in either sets the matching US zone.
test.describe("a browser in Ojinaga", () => {
  test.use({ timezoneId: "America/Ojinaga" });
  test("sets the panel to US Central", async ({ page, request }) => {
    await reset(request, { tz: 0, tz_name: "US Eastern", tz_auto: true });
    await page.goto("/");
    await expectSet(request, { tz: "1" });
    await expect(page.locator("#toast")).toHaveText("Timezone set to US Central from this browser");
    await expect(page.locator("#tzline")).toContainText("US Central · set from this browser");
  });
});

test.describe("a browser in Ciudad Juarez", () => {
  test.use({ timezoneId: "America/Ciudad_Juarez" });
  test("sets the panel to US Mountain", async ({ page, request }) => {
    await reset(request, { tz: 0, tz_name: "US Eastern", tz_auto: true });
    await page.goto("/");
    await expectSet(request, { tz: "2" });
    await expect(page.locator("#toast")).toHaveText("Timezone set to US Mountain from this browser");
    await expect(page.locator("#tzline")).toContainText("US Mountain · set from this browser");
  });
});

// Canada's own zones, appended after UTC
for (const [iana, name, tz] of [
  ["America/Vancouver", "Canada Pacific", "14"],
  ["America/Edmonton", "Canada Mountain", "15"],
  ["America/Winnipeg", "Canada Central", "16"],
  ["America/Toronto", "Canada Eastern", "17"],
  ["America/Montreal", "Canada Eastern", "17"],
  ["America/Regina", "Canada Mountain", "15"],
  ["America/Whitehorse", "Canada Pacific", "14"],
  ["America/Atikokan", "Canada Central", "16"],
  ["America/Moncton", "Canada Atlantic", "7"],
]) {
  test.describe(`a browser in ${iana}`, () => {
    test.use({ timezoneId: iana });
    test(`sets the panel to ${name}`, async ({ page, request }) => {
      await reset(request, { tz: 0, tz_name: "US Eastern", tz_auto: true });
      await page.goto("/");
      await expectSet(request, { tz });
      await expect(page.locator("#toast")).toHaveText(`Timezone set to ${name} from this browser`);
    });
  });
}

test("every timezone alias names a zone the panel has", () => {
  const fs = require("fs");
  const path = require("path");
  const root = path.join(__dirname, "..", "..");
  const app = fs.readFileSync(path.join(root, "firmware/web/app.js"), "utf8");
  const block = app.match(/const TZ_ALIASES = \{([\s\S]*?)\};/)[1];
  const aliases = [...block.matchAll(/"([^"]+)":\s*"([^"]+)"/g)].map((m) => [m[1], m[2]]);
  const rows = fs.readFileSync(path.join(root, "components/gameday/timezones.h"), "utf8")
    .split("\n").filter((l) => !l.trim().startsWith("//")).join("\n");
  const zones = [...rows.matchAll(/\{"[^"]+",\s*"[^"]+",\s*"([^"]+)"\}/g)].map((m) => m[1]);
  expect(zones).toContain("America/Toronto");
  expect(aliases.length).toBeGreaterThan(20);
  for (const [from, to] of aliases) {
    expect(zones, `${from} goes to ${to}`).toContain(to);
    expect(zones, `${from} has a row of its own`).not.toContain(from);
  }
});

test("the timezone line's choose manually and follow this browser work from the keyboard", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#tzline")).toContainText("US Central · set from this browser");
  const choose = page.locator("#tzline .lnk");
  await expect(choose).toHaveRole("button");
  await choose.focus();
  await expect(choose).toBeFocused();
  await page.keyboard.press("Enter");
  await expect(page.locator("#tzpick")).toBeVisible();

  await reset(request, { tz: 4, tz_name: "US Pacific", tz_auto: false });
  await page.reload();
  const follow = page.getByRole("button", { name: "follow this browser (US Central)" });
  await follow.focus();
  await page.keyboard.press("Enter");
  await expectSet(request, { tzauto: "1" });
});

test("the timezone line's button keeps the keyboard focus through the page's regular re-read", async ({ page, request }) => {
  await reset(request);
  await page.clock.install();
  await page.goto("/");
  await expect(page.locator("#tzline")).toContainText("US Central · set from this browser");
  let reads = 0;
  page.on("request", (r) => { if (r.url().includes("/gameday/state")) reads++; });
  const choose = page.getByRole("button", { name: "choose manually" });
  await choose.focus();
  await page.clock.fastForward(16000);
  await expect.poll(() => reads).toBeGreaterThan(0);
  await sleep(300);
  await expect(choose).toBeFocused();
  await page.keyboard.press("Enter");
  await expect(page.locator("#tzpick")).toBeVisible();
});

test("the panel picker asks first, then posts the new layout", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#panels .panelpick.on")).toHaveAttribute("data-cols", "2");
  await expect(page.locator("#panels .panelpick.on")).toContainText("One 128x64 panel");
  await expect(page.locator("#panels .panelpick")).toHaveCount(5);
  await expect(page.locator("#wiringRow")).toBeHidden();
  let asked = "";
  page.once("dialog", (d) => { asked = d.message(); d.accept(); });
  await page.locator('#panels .panelpick[data-cols="1"]').click();
  await expectSet(request, { panels: "1" });
  expect(asked).toBe("Restart the panel as 64x64?");
  await expect(page.locator("#toast")).toHaveText("Restarting as 64x64");
  await expect(page.locator('#panels .panelpick[data-cols="2"]')).toBeDisabled();
});

test("cancelling the restart keeps the layout and posts nothing", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  let asked = "";
  page.once("dialog", (d) => { asked = d.message(); d.dismiss(); });
  await page.getByRole("button", { name: "Four 64x64 panels side by side" }).click();
  expect(asked).toBe("Restart the panel as 256x64?");
  await sleep(300);
  expect(await sets(request)).toEqual([]);
  await expect(page.locator("#panels .panelpick.on")).toHaveAttribute("data-cols", "2");
  await expect(page.getByRole("button", { name: "Four 64x64 panels side by side" })).toBeEnabled();
});

test("three wide and four wide post their counts", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  page.once("dialog", (d) => d.accept());
  await page.getByRole("button", { name: "Three 64x64 panels side by side" }).click();
  await expectSet(request, { panels: "3" });
  await expect(page.locator("#toast")).toHaveText("Restarting as 192x64");
  await reset(request, { panels: 3 });
  await page.reload();
  await expect(page.locator("#panels .panelpick.on")).toHaveAttribute("data-cols", "3");
  page.once("dialog", (d) => d.accept());
  await page.getByRole("button", { name: "Four 64x64 panels side by side" }).click();
  await expectSet(request, { panels: "4" });
  await expect(page.locator("#toast")).toHaveText("Restarting as 256x64");
});

test("the 2x2 keeps its saved wiring, and on a 2x2 the wiring can be changed", async ({ page, request }) => {
  await reset(request, { wiring: 2 });
  await page.goto("/");
  await expect(page.locator("#wiringRow")).toBeHidden();
  page.once("dialog", (d) => d.accept());
  await page.getByRole("button", { name: "Four 64x64 panels in two rows of two" }).click();
  await expectSet(request, { panels: "2x2", wiring: "2" });
  await expect(page.locator("#toast")).toHaveText("Restarting as 128x128");

  await reset(request, { panels: 2, rows: 2, wiring: 0 });
  await page.reload();
  await expect(page.locator("#panels .panelpick.on")).toHaveAttribute("data-cols", "2x2");
  await expect(page.locator("#wiringRow")).toBeVisible();
  await expect(page.locator("#wiringSel")).toHaveValue("0");
  // Cancelled: the choice goes back and nothing is sent.
  page.once("dialog", (d) => d.dismiss());
  await page.locator("#wiringSel").selectOption("1");
  await expect(page.locator("#wiringSel")).toHaveValue("0");
  expect(await sets(request)).toEqual([]);
  let asked = "";
  page.once("dialog", (d) => { asked = d.message(); d.accept(); });
  await page.locator("#wiringSel").selectOption("1");
  await expectSet(request, { wiring: "1" });
  expect(asked).toBe("Restart the panel with the new wiring?");
  await expect(page.locator("#toast")).toHaveText("Restarting with the new wiring");
  // Two wide from the 2x2 changes layout
  await reset(request, { panels: 2, rows: 2, wiring: 0 });
  await page.reload();
  page.once("dialog", (d) => d.accept());
  await page.locator('#panels .panelpick[data-cols="2"]').click();
  await expectSet(request, { panels: "2" });
});

test("firmware that sends no rows or wiring shows its count and no wiring choice", async ({ page, request }) => {
  await reset(request, { panels: 1, rows: null, wiring: null });
  await page.goto("/");
  await expect(page.locator("#panels .panelpick.on")).toHaveAttribute("data-cols", "1");
  await expect(page.locator("#wiringRow")).toBeHidden();
});

test("a layout change the panel never got doesn't claim it's restarting", async ({ page, request }) => {
  await reset(request, {}, ["set"]);
  await page.goto("/");
  await expect(page.locator("#panels .panelpick.on")).toHaveAttribute("data-cols", "2");
  page.once("dialog", (d) => d.accept());
  await page.locator('#panels .panelpick[data-cols="1"]').click();
  await expect(page.locator("#toast")).toHaveText("Device did not respond (HTTP 500). Try again.");
  await expect(page.locator("#gone")).toBeHidden();
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await expect(page.locator('#panels .panelpick[data-cols="1"]')).toBeEnabled();
  await expect(page.locator("#panels .panelpick.on")).toHaveAttribute("data-cols", "2");
});

test("the device box shows what the panel downloaded from ESPN", async ({ page, request }) => {
  await reset(request, { espn_kb: 850, espn_reads: 1 });
  await page.goto("/");
  await expect(page.locator("#espnData")).toHaveText("850 KB in 1 read");

  await reset(request, { espn_kb: 14321, espn_reads: 1260 });
  await page.reload();
  await expect(page.locator("#espnData")).toHaveText("14.3 MB in 1260 reads");

  // Firmware from before the counter sends neither field.
  await reset(request, { espn_kb: null, espn_reads: null });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await expect(page.locator("#espnData")).toHaveText("");
});

test("diagnostics say why the panel restarted and how it is doing", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#health")).toBeVisible();
  await expect(page.locator("#hStart")).toHaveText("Restart, 2 h 1 min ago");
  await expect(page.locator("#hBoots")).toHaveText("Start 2 since the power came on");
  await expect(page.locator("#hFault")).toHaveText("Crash, 1 d 1 h ago");
  await expect(page.locator("#hHeap")).toHaveText("143 KiB, largest piece 40 KiB");
  await expect(page.locator("#hEspn")).toHaveText("OK, 9 s ago");
  await expect(page.locator("#hFw")).toHaveText("1.5.4 stable, built Oct 17, 8:01 PM");
  // The Wi-Fi object, when there is one, fills in the signal.
  await expect(page.locator("#rssi")).toHaveText("-61 dBm");
  await expect(page.locator("#psram")).toHaveText("4101 KiB");

  // Pulled power: this start is the power coming on, nothing went wrong
  // since, and ESPN didn't answer the last read. No Wi-Fi object, so the
  // signal comes from the health block.
  const h = (await deviceState(request)).health;
  await reset(request, {
    health: { ...h, start: "power", boots: 1, up: 45, fault: undefined, fault_ago: undefined, rssi: undefined,
              espn: 0, espn_ago: 130, channel: "beta" },
    wifi: null,
  });
  await page.reload();
  await expect(page.locator("#hStart")).toHaveText("Power on, 45 s ago");
  await expect(page.locator("#hBoots")).toHaveText("");
  await expect(page.locator("#hFault")).toHaveText("None");
  await expect(page.locator("#hEspn")).toHaveText("No answer, 2 min ago");
  await expect(page.locator("#hFw")).toHaveText("1.5.4 beta, built Oct 17, 8:01 PM");
  await expect(page.locator("#rssi")).toHaveText("Not connected");

  // MLB's row shows only once there is a read
  await expect(page.locator("#hMlbRow")).toBeHidden();
  await reset(request, { health: { ...h, mlb: 429, mlb_ago: 40 } });
  await page.reload();
  await expect(page.locator("#hMlbRow")).toBeVisible();
  await expect(page.locator("#hMlb")).toHaveText("HTTP 429, 40 s ago");
  await expect(page.locator("#hEspn")).toHaveText("OK, 9 s ago");
  // Same for HockeyTech's row
  await expect(page.locator("#hHtRow")).toBeHidden();
  await reset(request, { health: { ...h, ht: 200, ht_ago: 12 } });
  await page.reload();
  await expect(page.locator("#hHtRow")).toBeVisible();
  await expect(page.locator("#hHt")).toHaveText("OK, 12 s ago");
  // A row per listed display, once it has read
  await expect(page.locator("#health .happ")).toHaveCount(0);
  await reset(request, { displays: WX_DISPLAYS, health: { ...h, f1: 200, f1_ago: 5, flights: 0, flights_ago: 30, weather: 200, weather_ago: 150 } });
  await page.reload();
  await expect(page.locator("#health .happ label")).toHaveText(["Last Flight Tracker read", "Last Weather read"]);
  await expect(page.locator("#health .happ .val")).toHaveText(["No answer, 30 s ago", "OK, 3 min ago"]);
  await expect(page.locator("#health .happ").first()).toHaveCSS("border-top-style", "solid");

  // A brownout whose time isn't known, before the first ESPN read.
  await reset(request, {
    health: { ...h, start: "brownout", fault: "brownout", fault_ago: undefined, espn: undefined, espn_ago: undefined },
  });
  await page.reload();
  await expect(page.locator("#hStart")).toHaveText("Power dip (brownout), 2 h 1 min ago");
  await expect(page.locator("#hFault")).toHaveText("Power dip (brownout)");
  await expect(page.locator("#hEspn")).toHaveText("None yet");

  // Firmware from before the health block.
  await reset(request, { health: null });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await expect(page.locator("#health")).toBeHidden();

  // An empty block (the firmware's fallback when it doesn't fit) counts as none.
  await reset(request, { health: {} });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await expect(page.locator("#health")).toBeHidden();
});

test("a hot or under-powered panel says why it is dimmed, and the power cap clears", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#hTemp")).toHaveText("47 C");
  await expect(page.locator("#hPower")).toHaveText("0");
  await expect(page.locator("#guard")).toBeHidden();

  const h = (await deviceState(request)).health;
  await reset(request, { health: { ...h, temp: 78.4, heat: 2 } });
  await page.reload();
  await expect(page.locator("#guard")).toBeVisible();
  await expect(page.locator("#guardName")).toHaveText("Too warm, dimming");
  await expect(page.locator("#guardText")).toContainText("at 45% of its brightness");
  await expect(page.locator("#guardClear")).toBeHidden();
  await expect(page.locator("#hTemp")).toHaveText("78 C, dimmed to 45%");

  // The power cap wins over the heat, and Clear posts power_ok.
  await reset(request, { health: { ...h, heat: 1, brownouts: 3, power: "capped" } });
  await page.reload();
  await expect(page.locator("#guardName")).toHaveText("Check the power supply");
  await expect(page.locator("#hPower")).toHaveText("3, brightness capped");
  await page.locator("#guardClear").click();
  await expect.poll(async () =>
    (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/action").map((p) => p.q.do),
  ).toContain("power_ok");
  await expect(page.locator("#guardName")).toHaveText("Too warm, dimming");
  await expect(page.locator("#guardClear")).toBeHidden();

  // Before the first temperature reading there is no temperature row.
  await reset(request, { health: { ...h, temp: undefined } });
  await page.reload();
  await expect(page.locator("#hPower")).toHaveText("0");
  await expect(page.locator("#hTempRow")).toBeHidden();

  // Firmware from before the guard sends none of its keys.
  await reset(request, { health: { ...h, temp: undefined, heat: undefined, brownouts: undefined, power: undefined } });
  await page.reload();
  await expect(page.locator("#hFault")).toHaveText("Crash, 1 d 1 h ago");
  await expect(page.locator("#hPowerRow")).toBeHidden();
  await expect(page.locator("#guard")).toBeHidden();
});

test("saved Wi-Fi networks are listed in order and one can be forgotten", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  const rows = page.locator("#nets .ctl");
  await expect(page.locator("#netsCard")).toBeVisible();
  await expect(rows).toHaveCount(2);
  await expect(rows.nth(0).locator("label")).toContainText("Home");
  await expect(rows.nth(0).locator("label small")).toHaveText("Connected");
  await expect(rows.nth(1).locator("label")).toContainText("iPhone");
  await expect(page.locator("#netsEmpty")).toBeHidden();
  // Any network the panel is set up on is saved, so the hint leads with the
  // panel's own hotspot.
  await expect(page.locator("#netsCard > p.hint").first()).toHaveText(
    "The panel joins the first of these it can see, the last one that worked first."
    + " A network you set it up on, through its Apollo Pulse hotspot or the installer, is added here.");

  // Forget asks first; declining posts nothing.
  page.once("dialog", (d) => d.dismiss());
  await rows.nth(1).locator("button").click();
  await sleep(300);
  const forgets = async () =>
    (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/wifi").map((p) => p.q);
  expect(await forgets()).toEqual([]);

  page.once("dialog", (d) => d.accept());
  await rows.nth(1).locator("button").click();
  await expect.poll(forgets).toEqual([{ forget: "iPhone" }]);
  await expect(page.locator("#toast")).toHaveText("Forgot iPhone");
  await expect(rows).toHaveCount(1);
  await expect(rows.nth(0).locator("label")).toContainText("Home");

  // Forgetting the last one leaves the empty line. The panel stays on it and
  // joins it again, since ESPHome's own slot keeps the last network.
  page.once("dialog", (d) => d.accept());
  await rows.nth(0).locator("button").click();
  await expect(rows).toHaveCount(0);
  await expect(page.locator("#netsEmpty")).toBeVisible();
  await expect(page.locator("#toast")).toHaveText("Forgot Home; the panel keeps using it and saves it again when it reconnects");

  // The connected one, with another saved: it stays only until that
  // connection drops or the panel restarts.
  await reset(request);
  await page.reload();
  await expect(rows).toHaveCount(2);
  page.once("dialog", (d) => d.accept());
  await rows.nth(0).locator("button").click();
  await expect(page.locator("#toast")).toHaveText("Forgot Home; it stays connected until this connection drops or the panel restarts");

  // Firmware without the list: the section stays hidden.
  await reset(request, {}, [], null);
  await page.goto("/");
  await expect(page.locator("#hostname")).not.toBeEmpty();
  await expect(page.locator("#netsCard")).toBeHidden();
});

test("the stale tag follows the device's consecutive misses", async ({ page, request }) => {
  await reset(request, { misses: 2 });
  await page.goto("/");
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await expect(page.locator("#stale")).toBeHidden();

  // Three misses is where the firmware adds "no update" to the ticker.
  await reset(request, { misses: 3, stale_s: 600 });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await expect(page.locator("#stale")).toBeVisible();

  // The ticker warns with no game too, so the empty board shows it.
  await reset(request, { misses: 5, game: { s: "NOT_FOUND", l: "nfl" }, next: [] });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("NO GAME");
  await expect(page.locator("#stale")).toBeVisible();

  await reset(request, { misses: 0, game: { s: "NOT_FOUND", l: "nfl" }, next: [] });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("NO GAME");
  await expect(page.locator("#stale")).toBeHidden();
});

test("a Wi-Fi that wants a sign-in says how to fix it, in place of the panel's reason and the stale tag", async ({ page, request }) => {
  await reset(request, { captive: true, misses: 1, game: { s: "NOT_FOUND", l: "nfl", why: "Wi-Fi needs a sign-in" }, next: [] });
  await page.goto("/");
  await expect(page.locator("#gstate")).toHaveText("NO GAME");
  await expect(page.locator("#msg")).toHaveText("This Wi-Fi needs a sign-in. Use a home network or a hotspot.");
  await expect(page.locator("#stale")).toBeVisible();
  await expect(page.locator("#stale")).toHaveText("Wi-Fi needs a sign-in");

  // Over a game still on the board from before, only the tag says it
  await reset(request, { captive: true, misses: 1 });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await expect(page.locator("#stale")).toHaveText("Wi-Fi needs a sign-in");

  // Cleared: back to the usual stale tag
  await reset(request, { captive: false, misses: 3, stale_s: 600 });
  await page.reload();
  await expect(page.locator("#stale")).toHaveText("data stale");
  await expect(page.locator("#stale")).toBeVisible();
});

test("says when the panel stops answering, and clears it when the panel is back", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await expect(page.locator("#gone")).toBeHidden();

  // The panel drops off the network: the stream ends and the state read gets no answer.
  await reset(request, {}, ["down"]);
  await expect(page.locator("#gone")).toHaveText(/^Panel not answering since \d{1,2}:\d{2}\s[AP]M$/);
  await expect(page.locator("#board")).toHaveClass(/dim/);
  await expect(page.locator("#conn")).not.toHaveClass(/\bon\b/);
  // The last score stays up, dimmed.
  await expect(page.locator("#tA .abbr")).toHaveText("DAL");

  // Back: the next poll answers and the stream reopens without waiting out its retry.
  await reset(request);
  await expect(page.locator("#gone")).toBeHidden({ timeout: 20000 });
  await expect(page.locator("#board")).not.toHaveClass(/dim/);
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
});

test("a dropped stream alone doesn't call the panel gone", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  // A phone waking up, or the stream refused: the page asks the panel, and it answers.
  await reset(request, {}, ["events"]);
  await expect(page.locator("#conn")).not.toHaveClass(/\bon\b/);
  await staysAs(page.locator("#gone:visible"), [], 2000);
  await reset(request);
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/, { timeout: 20000 });
  await expect(page.locator("#gone")).toBeHidden();
});

// Logs each stream: opened at, others open, failed at
const watchStreams = (page) => page.addInitScript(() => {
  const Real = window.EventSource;
  window.__streams = [];
  window.EventSource = class extends Real {
    constructor(...args) {
      const open = window.__streams.filter((s) => s.es.readyState !== 2).length;
      super(...args);
      const rec = { at: Date.now(), open, failed: 0, es: this };
      window.__streams.push(rec);
      this.addEventListener("error", () => { if (!rec.failed) rec.failed = Date.now(); });
    }
  };
});
const streams = (page) => page.evaluate(() => window.__streams.map(({ es, ...r }) => ({ ...r, state: es.readyState })));
// Waits until the nth stream fails, then its read
const failed = async (page, n) => {
  await expect.poll(async () => {
    const s = await streams(page);
    return s.length === n && s[n - 1].failed > 0;
  }, { timeout: 15000 }).toBe(true);
  await sleep(300);
};
// The panel pings the page's stream
const ping = (page) => page.evaluate(() => window.__streams.at(-1).es.dispatchEvent(new MessageEvent("ping")));
// A phone locking (true) or waking (false)
const setHidden = (page, hidden) => page.evaluate((h) => {
  Object.defineProperty(document, "hidden", { configurable: true, get: () => h });
  Object.defineProperty(document, "visibilityState", { configurable: true, get: () => (h ? "hidden" : "visible") });
  document.dispatchEvent(new Event("visibilitychange"));
}, hidden);

test("the page loads no script but the panel's own and opens one event stream", async ({ page, request, baseURL }) => {
  await watchStreams(page);
  await reset(request);
  const scripts = [];
  page.on("request", (r) => { if (r.resourceType() === "script") scripts.push(r.url()); });
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  // ESPHome's shell, without its own page app
  const shell = await (await request.get("/")).text();
  expect(shell.match(/<script[^>]*>/g)).toEqual(["<script type=module src=/0.js>"]);
  expect(scripts).toEqual([baseURL + "/0.js"]);
  await sleep(1000);
  expect(await streams(page)).toEqual([expect.objectContaining({ open: 0, failed: 0, state: 1 })]);
  // ESPHome's page app set these
  await expect(page).toHaveTitle("Apollo Pulse 2f6a70");
  const root = await page.evaluate(() => [document.documentElement.lang, getComputedStyle(document.documentElement).colorScheme]);
  expect(root).toEqual(["en", "light dark"]);
});

test.describe("on a phone", () => {
  // Chromium reads the viewport meta only when mobile
  const { defaultBrowserType, ...phone } = base.devices["iPhone 13"];
  test.use(phone);
  test("the page is as wide as the phone's screen, not a zoomed-out desktop page", async ({ page, request }) => {
    await reset(request);
    await page.goto("/");
    await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
    expect(await page.evaluate(() => [window.innerWidth, window.visualViewport.scale])).toEqual([390, 1]);
  });
});

test("a stream the panel keeps dropping is closed and reopened after 2 s, then 4 s, doubling up to a minute, one at a time, and one that held a minute starts over at 2 s", async ({ page, request }) => {
  await watchStreams(page);
  await reset(request);
  await page.clock.install();
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);

  // Every session ends right after its first events.
  await reset(request, {}, ["events_end"]);
  await failed(page, 3);
  let s = await streams(page);
  expect(s[1].at - s[0].failed).toBeGreaterThanOrEqual(1900);
  expect(s[1].at - s[0].failed).toBeLessThan(3500);
  expect(s[2].at - s[1].failed).toBeGreaterThanOrEqual(3900);
  expect(s[2].at - s[1].failed).toBeLessThan(5500);
  // Longer waits on a faked clock: none 3 s early
  let n = 3;
  for (const wait of [8000, 16000, 32000, 60000, 60000]) {
    await page.clock.fastForward(wait - 3000);
    await sleep(200);
    expect((await streams(page)).length).toBe(n);
    await page.clock.fastForward(3000);
    await failed(page, ++n);
  }
  await expect(page.locator("#conn")).not.toHaveClass(/\bon\b/);

  // The next one holds and is heard for a minute
  await reset(request);
  await page.clock.fastForward(60000);
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  for (let heard = 0; heard < 3; heard++) {
    await sleep(300);
    await page.clock.fastForward(21000);
    await ping(page);
  }
  await sleep(300);
  expect((await streams(page)).length).toBe(++n);
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  // Dropped now, it's reopened after 2 s again
  await reset(request, {}, ["events"]);
  await failed(page, n + 1);
  s = await streams(page);
  expect(s[n].at - s[n - 1].failed).toBeGreaterThanOrEqual(1900);
  expect(s[n].at - s[n - 1].failed).toBeLessThan(3500);
  // Never two at once, each closed by the page
  expect(s.map((x) => x.open)).toEqual(s.map(() => 0));
  expect(s.map((x) => x.state)).toEqual(s.map(() => 2));
});

test("a quiet stream is dropped when the panel answers a state read, and reopened", async ({ page, request }) => {
  await watchStreams(page);
  await reset(request);
  await page.clock.install();
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await sleep(300);
  // 36 s unheard, then the regular re-read is answered
  await page.clock.fastForward(36000);
  await expect.poll(async () => (await streams(page))[0].state).toBe(2);
  await expect(page.locator("#gone")).toBeHidden();
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/, { timeout: 5000 });
  expect(await streams(page)).toEqual([
    expect.objectContaining({ open: 0, failed: 0, state: 2 }), expect.objectContaining({ open: 0, state: 1 })]);
});

test("a panel that answers again after not answering gets its stream back at once, not after the wait", async ({ page, request }) => {
  await watchStreams(page);
  await reset(request);
  await page.clock.install();
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await reset(request, {}, ["down"]);
  await expect(page.locator("#gone")).toHaveText(/^Panel not answering since/);
  // Four more tries fail: the next is 32 s off
  let n = 1;
  for (const wait of [2000, 4000, 8000, 16000]) {
    await failed(page, n++);
    await page.clock.fastForward(wait);
  }
  await failed(page, n);
  // The panel is back: the regular re-read finds it
  await reset(request);
  await page.clock.fastForward(15000);
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/, { timeout: 3000 });
  await expect(page.locator("#gone")).toBeHidden();
  const s = await streams(page);
  expect(s.length).toBe(n + 1);
  expect(s[n].at - s[n - 1].failed).toBeLessThan(20000);
  expect(s.map((x) => x.open)).toEqual(s.map(() => 0));
});

test("a stream that drops while the page is hidden waits until the page is shown, then reopens at once", async ({ page, request }) => {
  await watchStreams(page);
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  // Shown again with its stream fine: nothing reopens.
  await setHidden(page, true);
  await setHidden(page, false);
  await sleep(500);
  expect((await streams(page)).length).toBe(1);

  // Hidden, the stream drops; the panel recovers meanwhile
  await setHidden(page, true);
  await reset(request, {}, ["events"]);
  await expect(page.locator("#conn")).not.toHaveClass(/\bon\b/);
  await reset(request);
  await sleep(3000);
  expect((await streams(page)).length).toBe(1);
  await setHidden(page, false);
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/, { timeout: 1500 });
  expect((await streams(page)).length).toBe(2);
});

test("a stream gone quiet while the phone slept is reopened when the page is shown, and so is one the browser's back/forward cache dropped", async ({ page, request }) => {
  await watchStreams(page);
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  // A minute passes unheard: the session died during sleep
  const woke = await page.evaluate(() => {
    const now = Date.now;
    Date.now = () => now() + 60000;
    document.dispatchEvent(new Event("visibilitychange"));
    return Date.now();
  });
  await expect.poll(async () => (await streams(page)).length).toBe(2);
  expect((await streams(page))[1].at - woke).toBeLessThan(500);
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);

  // Restored from the cache: reopened once 2 s have passed
  const dot = await page.evaluate(() => {
    window.dispatchEvent(new PageTransitionEvent("pageshow", { persisted: true }));
    return document.querySelector("#conn").className;
  });
  expect(dot).not.toMatch(/\bon\b/);
  await expect.poll(async () => (await streams(page)).length).toBe(3);
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  const s = await streams(page);
  expect(s[2].at - s[1].at).toBeGreaterThanOrEqual(1900);
  expect(s.map((x) => [x.open, x.failed, x.state])).toEqual([[0, 0, 2], [0, 0, 2], [0, 0, 1]]);
});

test("Reboot says it's restarting and reloads when the panel is back", async ({ page, request }) => {
  await watchStreams(page);
  await reset(request);
  page.on("dialog", (d) => d.accept());
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await page.locator("#dangerActions button", { hasText: "Reboot" }).click();
  const restarting = "Restarting. This page reconnects when the panel is back.";
  await expect(page.locator("#gone")).toHaveText(restarting);
  await expect(page.locator("#board")).toHaveClass(/dim/);
  await expect(page.locator("#conn")).not.toHaveClass(/\bon\b/);

  // Down for a few seconds, then back: the page reloads on its own.
  await reset(request, {}, ["down"]);
  await sleep(4500);
  await expect(page.locator("#gone")).toHaveText(restarting);
  // No stream meanwhile, not even when the network comes back
  await page.evaluate(() => window.dispatchEvent(new Event("online")));
  expect(await streams(page)).toEqual([expect.objectContaining({ state: 2 })]);
  const reloaded = page.waitForEvent("load", { timeout: 10000 });
  await reset(request);
  await reloaded;
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await expect(page.locator("#gone")).toBeHidden();
});

test("both resets say the panel restarts into setup and the page won't reconnect", async ({ page, request, baseURL }) => {
  await reset(request);
  page.on("dialog", (d) => d.accept());
  await page.goto("/");
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await page.locator("#dangerActions button", { hasText: "Reset Wi-Fi" }).click();
  await expect(page.locator("#gone")).toHaveText(
    "The panel is restarting into Wi-Fi setup for 15 minutes, so this page won't reconnect. Its settings are kept,"
    + " and unplugging it and plugging it back in takes it back to the Wi-Fi it already knows."
    + " To set it up again, join its \"Apollo Pulse 2f6a70\" Wi-Fi.");
  await expect(page.locator("#board")).toHaveClass(/dim/);
  await expect(page.locator("#conn")).not.toHaveClass(/\bon\b/);

  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await page.locator("#dangerActions button", { hasText: "Factory reset" }).click();
  await expect(page.locator("#gone")).toHaveText(
    "The panel is restarting into setup with everything erased, so this page won't reconnect."
    + " To set it up again, join its \"Apollo Pulse 2f6a70\" Wi-Fi.");
  // The mock still answers, but the page has stopped asking it.
  const asked = [];
  page.on("request", (r) => { if (r.url().startsWith(baseURL)) asked.push(r.url()); });
  await page.evaluate(() => window.dispatchEvent(new Event("online")));
  await sleep(1500);
  expect(asked).toEqual([]);
  await expect(page.locator("#conn")).not.toHaveClass(/\bon\b/);
});

test("a reset the panel never got doesn't claim it's resetting", async ({ page, request }) => {
  await reset(request);
  page.on("dialog", (d) => d.accept());
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await page.route("**/button/**", (route) => route.fulfill({ status: 500, body: "" }));
  await page.locator("#dangerActions button", { hasText: "Factory reset" }).click();
  await expect(page.locator("#toast")).toHaveText("Device did not respond (HTTP 500). Try again.");
  await expect(page.locator("#gone")).toBeHidden();
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
});

test("the idle display posts its choice, shows the dim level for Off or dim, and the night hours post their times", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  const idle = page.getByRole("combobox", { name: /^Idle display/ });
  await expect(page.locator("#idleCtls")).toBeVisible();
  await expect(idle).toHaveValue("0");
  await expect(page.locator("#idleHint")).toContainText("your team's next game");
  await expect(page.locator("#idleDimRow")).toBeHidden();
  await expect(page.locator("#nightRows")).toBeHidden();

  await idle.selectOption("3");
  await expectSet(request, { idle: "3" });
  await expect(page.locator("#idleHint")).toContainText("countdown");
  await idle.selectOption("5");
  await expectSet(request, { idle: "5" });
  await expect(page.locator("#idleHint")).toContainText("logo");
  await expect(page.locator("#idleDimRow")).toBeHidden();
  await idle.selectOption("4");
  await expectSet(request, { idle: "4" });
  await expect(page.locator("#idleDimRow")).toBeVisible();
  const dim = page.getByRole("slider", { name: /^Dim to/ });
  await expect(dim).toHaveValue("0");
  await dim.fill("30");
  await expectSet(request, { idledim: "30" });
  await expect(page.locator("#idledimVal")).toHaveText("30");

  const night = page.getByRole("switch", { name: "Night hours" });
  await night.click();
  await expectSet(request, { night: "1" });
  await expect(night).toBeChecked();
  await expect(page.locator("#nightRows")).toBeVisible();
  await expect(page.locator("#nightstart")).toHaveValue("22:00");
  await expect(page.locator("#nightend")).toHaveValue("07:00");
  await page.locator("#nightstart").fill("23:15");
  await expectSet(request, { nightstart: "23:15" });
  await page.locator("#nightend").fill("06:30");
  await expectSet(request, { nightend: "06:30" });
  const nightBri = page.getByRole("slider", { name: /^Night brightness/ });
  await expect(nightBri).toHaveValue("20");
  await nightBri.fill("45");
  await expectSet(request, { nightbri: "45" });

  // The panel kept every one, and a reload shows them.
  const st = await deviceState(request);
  expect([st.idle, st.idledim, st.night, st.nightstart, st.nightend, st.nightbri]).toEqual([4, 30, true, "23:15", "06:30", 45]);
  await page.reload();
  await expect(idle).toHaveValue("4");
  await expect(page.locator("#nightstart")).toHaveValue("23:15");
  await expect(page.locator("#nightend")).toHaveValue("06:30");
  await expect(page.locator("#nightbriVal")).toHaveText("45");
  await night.click();
  await expectSet(request, { night: "0" });
  await expect(page.locator("#nightRows")).toBeHidden();
});

test("the idle display keeps each tap through a slow re-read", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  const idle = page.getByRole("combobox", { name: /^Idle display/ });
  await expect(idle).toHaveValue("0");
  await slowReads(page, 1000);
  await idle.selectOption("2");
  await sleep(600);
  await page.getByRole("switch", { name: "Night hours" }).click();
  await expect(idle).toHaveValue("2");
  await expect(page.locator("#nightRows")).toBeVisible();
  await Promise.all([
    staysAs(page.locator("#idleHint"),
      ["Recent final scores and the games still to come today, for your team's and your favorites' leagues."], 2500),
    staysAs(page.locator('.sw.on[data-set="night"]'), [""], 2500),
  ]);
  expect(await sets(request)).toEqual([{ idle: "2" }, { night: "1" }]);
});

test("the idle display says what the panel shows now, and hides on firmware without it", async ({ page, request }) => {
  await reset(request, { idle: 1, idle_view: "clock", night: true, night_now: true });
  await page.goto("/");
  await expect(page.locator("#idleNow")).toHaveText("Showing the clock, in the night hours, until a game you follow starts.");
  await reset(request, { idle: 4, idle_view: "clock", dark: true });
  await page.reload();
  await expect(page.locator("#idleNow")).toHaveText("The panel is dark until a game you follow starts.");
  await expect(page.locator("#idleDimRow")).toBeVisible();
  // Another display on the board: what lights it
  await reset(request, { idle: 4, idle_view: "clock", dark: true, display: 3,
                         displays: [{ id: 0, key: "gameday", name: "Scoreboard", split: 5 },
                                    { id: 3, key: "flights", name: "Flight Tracker", split: 8 }] });
  await page.reload();
  await expect(page.locator("#idleNow")).toHaveText("The panel is dark until a plane comes near.");
  await reset(request, { idle: 4, idle_view: "clock", dark: true, display: 4, displays: WX_DISPLAYS });
  await page.reload();
  await expect(page.locator("#idleNow"))
    .toHaveText("The panel is dark until the National Weather Service has a warning or a watch out for home.");
  await reset(request, { idle: 5, idle_view: "logo" });
  await page.reload();
  await expect(page.locator("#idleNow")).toHaveText("Showing your team's logo until a game you follow starts.");
  await reset(request, { idle: 2, idle_view: "" });
  await page.reload();
  await expect(page.locator("#idleCtls")).toBeVisible();
  await expect(page.locator("#idleNow")).toBeHidden();

  await reset(request, { idle: null, idledim: null, night: null, nightstart: null, nightend: null, nightbri: null });
  await page.reload();
  await expect(page.locator("#hostname")).not.toBeEmpty();
  await expect(page.locator("#idleCtls")).toBeHidden();
});

test("the second area shows on three and four wide and two rows of two, titled for where it is", async ({ page, request }) => {
  await reset(request);  // two panels: no second area
  await page.goto("/");
  await expect(page.locator("#idleCtls")).toBeVisible();
  await expect(page.locator("#splitCtls")).toBeHidden();
  const split = page.getByRole("combobox", { name: /^Shows/ });
  const choices = page.locator("#split option");

  await reset(request, { panels: 2, rows: 2 });
  await page.reload();
  await expect(page.locator("#splitTitle")).toHaveText("Bottom half");
  // A 2x2 has no Nothing; Off is the clock
  await expect(choices).toHaveText(["Rotating live games", "A second team's game", "Today's scores", "Clock and date"]);
  await expect(split).toHaveValue("4");
  await expect(page.locator("#splitHint")).toContainText("The time and the date");

  await reset(request, { panels: 4 });
  await page.reload();
  await expect(page.locator("#splitTitle")).toHaveText("Right two panels");
  await expect(choices).toHaveText(["Nothing: the board fills the row", "Rotating live games", "A second team's game",
                                    "Today's scores", "Clock and date"]);
  await expect(split).toHaveValue("0");
  await expect(page.locator("#splitTeamRow")).toBeHidden();

  await reset(request, { panels: 3, split: 3 });
  await page.reload();
  await expect(page.locator("#splitTitle")).toHaveText("Right panel");
  await expect(split).toHaveValue("3");
  await expect(page.locator("#splitNow")).toHaveText("Showing today's scores.");

  // Firmware without split mode sends no split: no block.
  await reset(request, { panels: 4, split: null, split_at: null, split_now: null, splitteam: null });
  await page.reload();
  await expect(page.locator("#hostname")).not.toBeEmpty();
  await expect(page.locator("#splitCtls")).toBeHidden();
});

test("the second area posts its choice, and its team from the chooser, a minor league one too, never the panel's own or a tour", async ({ page, request }) => {
  await reset(request, { panels: 2, rows: 2 });
  await page.goto("/");
  const split = page.getByRole("combobox", { name: /^Shows/ });
  await split.selectOption("2");
  await expectSet(request, { split: "2" });
  await expect(page.locator("#splitTeamRow")).toBeVisible();
  await expect(page.locator("#splitNow")).toHaveText("Pick a team for it.");
  await page.locator("#splitTeam").click();
  await expect(page.locator("#modal")).toHaveClass(/open/);
  await expect(page.locator(".sheet")).toHaveAttribute("aria-label", "Pick the second team");
  await expect(page.locator(".tabs button", { hasText: "Golf" })).toBeHidden();
  await expect(page.locator(".tabs button", { hasText: "Racing" })).toBeHidden();
  await page.locator("#q").fill("pga tour");
  await expect(page.locator("#tiles .none")).toHaveText("No team matches");
  // "tour" finds the Asheville Tourists, never a tour
  for (const tab of ["MiLB", "AHL", "ECHL"])
    await expect(page.locator(".tabs button", { hasText: new RegExp(`^${tab}$`) })).toBeVisible();
  await page.locator("#q").fill("tour");
  await expect(page.locator("#tiles .tile")).toHaveCount(1);
  await expect(page.locator("#tiles .tile")).toContainText("Asheville Tourists");
  // The panel's own team is refused; chooser stays open
  await page.locator("#q").fill("cowboys");
  await page.locator("#tiles .tile", { hasText: "Dallas Cowboys" }).click();
  await expect(page.locator("#toast")).toContainText("panel's own team");
  await expect(page.locator("#modal")).toHaveClass(/open/);
  await page.locator("#q").fill("eagles");
  await page.locator("#tiles .tile", { hasText: "Philadelphia Eagles" }).click();
  await expectSet(request, { splitteam: "nfl:21" });
  await expect(page.locator("#modal")).not.toHaveClass(/open/);
  await expect(page.locator("#splitTeam")).toHaveText("Philadelphia Eagles");
  await expect(page.locator("#splitNow")).toHaveText("Showing PHI's game.");
  expect(await sets(request)).toEqual([{ split: "2" }, { splitteam: "nfl:21" }]);
  const st = await deviceState(request);
  expect([st.split, st.splitteam.id, st.split_now]).toEqual([2, 21, "team"]);
  // Back to the clock, which keeps the team for later.
  await split.selectOption("4");
  await expectSet(request, { split: "4" });
  await expect(page.locator("#splitTeamRow")).toBeHidden();
  expect((await deviceState(request)).splitteam.id).toBe(21);
});

// A firmware with displays besides the scoreboard lists them (apps.h).
const DISPLAYS = [
  { id: 0, key: "gameday", name: "Scoreboard", split: 5 },
  { id: 1, key: "f1", name: "F1", split: 6 },
  { id: 2, key: "markets", name: "Stocks & Crypto", split: 7 },
];

test("Showing and the second area offer only the displays the firmware lists", async ({ page, request }) => {
  await reset(request, { panels: 4 });
  await page.goto("/");
  const showing = page.getByRole("combobox", { name: "Showing" });
  await expect(showing.locator("option")).toHaveText(["Scoreboard", "Clock"]);
  const choices = page.locator("#split option");
  await expect(choices).toHaveText(["Nothing: the board fills the row", "Rotating live games", "A second team's game",
                                    "Today's scores", "Clock and date"]);

  await reset(request, { panels: 4, displays: DISPLAYS });
  await page.reload();
  await expect(showing.locator("option")).toHaveText(["Scoreboard", "Clock", "F1", "Stocks & Crypto"]);
  await expect(showing).toHaveValue("Scoreboard");
  // The scoreboard is offered once the main board shows another.
  await expect(choices).toHaveText(["Nothing: the board fills the row", "Rotating live games", "A second team's game",
                                    "Today's scores", "Clock and date", "F1", "Stocks & Crypto"]);
  await showing.selectOption({ label: "F1" });
  await expectSet(request, { display: "1" });
  await expect(showing).toHaveValue("display:1");
  await expect(choices).toHaveText(["Nothing: the board fills the row", "Rotating live games", "A second team's game",
                                    "Today's scores", "Clock and date", "Scoreboard", "F1", "Stocks & Crypto"]);
  const split = page.getByRole("combobox", { name: /^Shows/ });
  await split.selectOption({ label: "Scoreboard" });
  await expectSet(request, { split: "5" });
  await expect(page.locator("#splitNow")).toHaveText("Showing the scoreboard.");
  await split.selectOption({ label: "Stocks & Crypto" });
  await expectSet(request, { split: "7" });
  await expect(page.locator("#splitNow")).toHaveText("Showing Stocks & Crypto.");
  expect((await deviceState(request)).split_now).toBe("markets");
  // Back to the scoreboard on the main board.
  await showing.selectOption("Scoreboard");
  await expectSet(request, { display: "0" });
  await expect(showing).toHaveValue("Scoreboard");
  const st = await deviceState(request);
  expect([st.display, st.display_now, st.split]).toEqual([0, "gameday", 7]);
});

test("Full screen lets a display fill a 2x2 and keeps the second area's choice for the scoreboard", async ({ page, request }) => {
  const FLIGHTS = DISPLAYS.concat([{ id: 3, key: "flights", name: "Flight Tracker", split: 8 }]);
  // No other displays: nothing to fill the panel with
  await reset(request, { panels: 2, rows: 2 });
  await page.goto("/");
  await expect(page.locator("#splitCtls")).toBeVisible();
  await expect(page.locator("#fullRow")).toBeHidden();

  await reset(request, { panels: 2, rows: 2, displays: FLIGHTS, display: 0, split: 8 });
  await page.reload();
  const full = page.getByRole("switch", { name: "Full screen" });
  await expect(full).toHaveAttribute("aria-checked", "false");
  await expect(page.locator("#fullHint")).toHaveText("With Showing on F1, Stocks & Crypto or Flight Tracker, it fills all "
    + "four panels instead of sharing them with the bottom half. This choice comes back for the Scoreboard and the night hours' clock.");
  await full.click();
  await expectSet(request, { full: "1" });
  await expect(full).toHaveAttribute("aria-checked", "true");
  // The scoreboard on the board: the bottom half stays
  await expect(page.locator("#splitNow")).toHaveText("Showing Flight Tracker.");
  let st = await deviceState(request);
  expect([st.full, st.full_now, st.split]).toEqual([true, false, 8]);

  const showing = page.getByRole("combobox", { name: "Showing" });
  await showing.selectOption({ label: "Flight Tracker" });
  await expectSet(request, { display: "3" });
  await expect(page.locator("#splitNow")).toHaveText("Flight Tracker fills the panel now: Full screen is on.");
  st = await deviceState(request);
  expect([st.full_now, st.split, st.split_now]).toEqual([true, 8, ""]);
  // Off again: the bottom half comes back
  await full.click();
  await expectSet(request, { full: "0" });
  await expect(page.locator("#splitNow")).toHaveText("The main board shows Flight Tracker, so this shows the clock.");

  // Four wide: the whole row
  await reset(request, { panels: 4, displays: FLIGHTS, split: 4 });
  await page.reload();
  await expect(page.locator("#fullHint")).toContainText("it fills the whole row instead of sharing it with the right two panels.");
});

test("Full screen flips on each tap before the panel's next read, so a second tap undoes the first", async ({ page, request }) => {
  await reset(request, { panels: 2, rows: 2, displays: DISPLAYS, split: 6 });
  await page.goto("/");
  const full = page.getByRole("switch", { name: "Full screen" });
  await expect(full).toHaveAttribute("aria-checked", "false");
  await slowReads(page, 1500);
  await full.click();
  expect(await full.getAttribute("aria-checked")).toBe("true");
  await full.click();
  expect(await full.getAttribute("aria-checked")).toBe("false");
  await expect.poll(() => sets(request)).toEqual([{ full: "1" }, { full: "0" }]);
  await staysAs(page.locator('.sw.on[data-set="full"]'), [], 2000);
  expect((await deviceState(request)).full).toBe(false);
});

// The Stocks & Crypto card (components/gameday/app_markets.h).
const mktRows = (page) => page.locator("#mktList .mktrow > label");

test("the Stocks & Crypto card shows only with the display, and the starting list", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#mktCard")).toBeHidden();
  await reset(request, { displays: DISPLAYS, display: 2 });
  await page.reload();
  await expect(page.locator("#mktCard")).toBeVisible();
  await expect(page.locator("#mktSum")).toHaveText("4 of 8 \u00b7 the starting list");
  await expect(mktRows(page)).toHaveText(["SPYStock or fund \u00b7 Closed", "AAPLStock or fund \u00b7 Closed",
                                          "BTCCrypto", "ETHCrypto"]);
  const aapl = page.locator("#mktList .mktrow").nth(1);
  await expect(aapl.locator(".bet")).toHaveText("355.63 +2.04%");
  await expect(aapl.locator(".bet")).toHaveClass(/good/);
  await expect(page.locator("#mktList .mktrow").nth(0).locator(".bet")).toHaveClass(/bad/);
  await expect(page.getByRole("button", { name: "Move SPY up" })).toBeDisabled();
  await expect(page.getByRole("button", { name: "Move ETH down" })).toBeDisabled();
  await expect(page.locator("#mktSrc")).toBeHidden();
  await expect(page.locator("#mktOld")).toBeHidden();
  await reset(request, { displays: DISPLAYS, display: 2, markets_src: "backup" });
  await page.reload();
  await expect(page.locator("#mktSrc")).toBeVisible();
  await expect(page.locator("#mktRetry")).toBeHidden();
  // Indexes alone: no backup, and prices hours old
  await reset(request, { displays: DISPLAYS, display: 2, markets_src: "retry", markets_read: Math.floor(Date.now() / 1000) - 3 * 3600 });
  await page.reload();
  await expect(page.locator("#mktRetry")).toBeVisible();
  await expect(page.locator("#mktSrc")).toBeHidden();
  await expect(page.locator("#mktOld")).toHaveText(/^Prices as of .+\. The panel reads them only while Stocks & Crypto is up\.$/);
});

test("the Stocks & Crypto card adds, moves and removes symbols", async ({ page, request }) => {
  await reset(request, { displays: DISPLAYS, display: 2 });
  await page.goto("/");
  const sym = page.locator("#mktSym");
  await expect(page.locator("#mktHint")).toHaveText("Like AAPL, SPY, ^GSPC for the S&P 500, or BTC");
  await sym.fill("tsla");
  await expect(page.locator("#mktHint")).toHaveText("Saves as TSLA, a stock or fund");
  await sym.press("Enter");
  await expectSet(request, { mkt: "0,TSLA,stock" });
  await expect(mktRows(page)).toHaveCount(5);
  await expect(page.locator("#mktSum")).toHaveText("5 of 8");
  await expect(sym).toHaveValue("");
  await page.getByRole("button", { name: "Move TSLA up" }).click();
  await expectSet(request, { mktmove: "5,4" });
  await expect(mktRows(page).nth(3)).toHaveText(/^TSLA/);
  // A double tap removes one symbol, not two
  await page.getByRole("button", { name: "Remove SPY" }).dblclick();
  await expectSet(request, { mktdel: "1" });
  await expect(mktRows(page).first()).toHaveText(/^AAPL/);
  expect((await sets(request)).filter((q) => q.mktdel !== undefined)).toHaveLength(1);
  await expect(page.getByRole("button", { name: "Remove AAPL" })).toBeEnabled();
  // Read the way the panel reads them
  await sym.fill("brk/b");
  await expect(page.locator("#mktHint")).toHaveText("Saves as BRK.B, a stock or fund");
  await sym.fill("^gspc");
  await expect(page.locator("#mktHint")).toHaveText("Saves as GSPC, an index");
  await sym.fill("sol");
  await expect(page.locator("#mktHint")).toHaveText("Saves as SOL, a coin, in US dollars");
  await page.locator("#mktKind").selectOption("stock");
  await expect(page.locator("#mktHint")).toHaveText("Saves as SOL, a stock or fund");
  await page.locator("#mktAdd").click();
  await expectSet(request, { mkt: "0,SOL,stock" });
  // A symbol Yahoo Finance doesn't list says so
  await page.locator("#mktKind").selectOption("");
  await sym.fill("zzzzq");
  await page.locator("#mktAdd").click();
  await expectSet(request, { mkt: "0,ZZZZQ,stock" });
  await expect(page.locator("#mktList .mktrow", { hasText: "ZZZZQ" }).locator("small"))
    .toHaveText("Yahoo Finance doesn't know this symbol");
  const st = await deviceState(request);
  expect(st.markets.syms.map((x) => x.sym)).toEqual(["AAPL", "BTC", "TSLA", "ETH", "SOL", "ZZZZQ"]);
  expect(st.markets.defaults).toBe(false);
});

test("the Stocks & Crypto card says what's wrong with a symbol before posting it", async ({ page, request }) => {
  await reset(request, { displays: DISPLAYS, display: 2 });
  await page.goto("/");
  const msg = page.locator("#mktMsg");
  const add = page.locator("#mktAdd");
  await add.click();
  await expect(msg).toHaveText("Type a symbol, like AAPL or BTC.");
  await page.locator("#mktSym").fill("AA!PL");
  await expect(page.locator("#mktHint")).toHaveText("Letters and digits, like AAPL, BRK.B, ^GSPC or BTC-USD");
  await add.click();
  await expect(msg).toHaveText("The panel can't read that symbol. Use letters and digits, like AAPL, BRK.B, ^GSPC or BTC-USD, up to 10.");
  await page.locator("#mktSym").fill("aapl");
  await expect(msg).toBeHidden();
  await add.click();
  await expect(msg).toHaveText("AAPL is in the list already.");
  await page.locator("#mktSym").fill("^btc");
  await page.locator("#mktKind").selectOption("crypto");
  await add.click();
  await expect(msg).toHaveText("A ^ symbol is an index. Set Kind to Index or Auto.");
  expect((await sets(request)).filter((q) => q.mkt)).toEqual([]);
  // Another name for a listed index
  await reset(request, { displays: DISPLAYS, display: 2, markets: [{ sym: "SPX", kind: "index" }] });
  await page.reload();
  await page.locator("#mktSym").fill("^gspc");
  await add.click();
  await expect(msg).toHaveText("SPX is in the list already.");
  expect((await sets(request)).filter((q) => q.mkt)).toEqual([]);
  const full = ["SPY", "AAPL", "BTC", "ETH", "TSLA", "MSFT", "NVDA", "QQQ"].map((x) => ({ sym: x, kind: /BTC|ETH/.test(x) ? "crypto" : "stock" }));
  await reset(request, { displays: DISPLAYS, display: 2, markets: full });
  await page.reload();
  await page.locator("#mktKind").selectOption("");
  await page.locator("#mktSym").fill("doge");
  await add.click();
  await expect(msg).toHaveText("All 8 are in use. Remove one first.");
  expect((await sets(request)).filter((q) => q.mkt)).toEqual([]);
});

// The Flight Tracker (app_flights.h) and Open-Meteo's place search.
const FLIGHT_DISPLAYS = [
  { id: 0, key: "gameday", name: "Scoreboard", split: 5 },
  { id: 3, key: "flights", name: "Flight Tracker", split: 8 },
];
const BROOKLYN = { results: [
  { name: "Brooklyn", latitude: 40.6501, longitude: -73.94958, admin1: "New York", country: "United States" },
  { name: "Brooklyn", latitude: 41.73361, longitude: -92.44546, admin1: "Iowa", country: "United States" },
] };

test("the Flight Tracker card finds a home by name and keeps the radius and receiver", async ({ page, request }) => {
  await reset(request, {});
  await page.goto("/");
  await expect(page.locator("#flightCard")).toBeHidden();
  await reset(request, { displays: FLIGHT_DISPLAYS });
  let asked = "";
  await page.route("https://geocoding-api.open-meteo.com/**", (route) => {
    asked = new URL(route.request().url()).searchParams.get("name");
    return route.fulfill({ json: BROOKLYN });
  });
  await page.reload();
  const card = page.locator("#flightCard");
  await expect(card).toBeVisible();
  await expect(page.locator("#flightSum")).toHaveText("No location yet");
  await expect(page.locator("#flightNow")).toHaveText("Set a home location to see the planes near it.");
  await page.getByRole("textbox", { name: "Home location" }).fill("Brooklyn");
  await page.getByRole("button", { name: "Find" }).click();
  const picks = page.locator("#flightPicks button");
  await expect(picks).toHaveText(["Brooklyn, New York, United States", "Brooklyn, Iowa, United States"]);
  expect(asked).toBe("Brooklyn");
  await picks.first().click();
  await expectSet(request, { flyhome: "40.6501,-73.9496", flyplace: "Brooklyn, New York, United States" });
  await expect(page.locator("#flightPicks")).toBeHidden();
  await expect(page.locator("#flightHome")).toHaveText("Brooklyn, New York, United States (40.6501, -73.9496)");
  await expect(page.locator("#flightSum")).toHaveText("Brooklyn, New York, United States");
  await expect(page.locator("#flightNow")).toHaveText(
    "Looking for planes. Choose Flight Tracker under Showing to put it on the panel.");

  const radius = page.getByRole("combobox", { name: /^Within/ });
  await expect(radius.locator("option")).toHaveText(["5 mi", "10 mi", "15 mi", "25 mi", "50 mi", "100 mi"]);
  await expect(radius).toHaveValue("10mi");
  await radius.selectOption({ label: "25 mi" });
  await expectSet(request, { flyradius: "25mi" });
  await expect(radius).toHaveValue("25mi");

  await page.getByRole("textbox", { name: "Your own receiver" }).fill("my pi");
  await page.getByRole("button", { name: "Save" }).click();
  await expect(page.locator("#flightMsg")).toHaveText("A receiver's address has no spaces, like 192.168.1.50.");
  await page.getByRole("textbox", { name: "Your own receiver" }).fill("192.168.1.50");
  await page.getByRole("button", { name: "Save" }).click();
  await expectSet(request, { flyreceiver: "192.168.1.50" });
  await expect(page.locator("#flightMsg")).toBeHidden();

  await page.getByRole("combobox", { name: "Showing" }).selectOption({ label: "Flight Tracker" });
  await expectSet(request, { display: "3" });
  await expect(page.locator("#flightNow")).toHaveText("Looking for planes.");
  const st = await deviceState(request);
  expect(st.flights).toEqual({ home: "40.6501,-73.9496", place: "Brooklyn, New York, United States", radius: 25,
                               radius_unit: "mi", receiver: "192.168.1.50", units: "imperial" });
  expect(st.display_now).toBe("flights");

  await page.locator("#flightClear").click();
  await expectSet(request, { flyhome: "none" });
  await expect(page.locator("#flightHomeRow")).toBeHidden();
  expect((await deviceState(request)).flights.place).toBe("");
});

test("the Flight Tracker card takes a latitude and longitude and says where the planes come from", async ({ page, request }) => {
  await reset(request, { displays: FLIGHT_DISPLAYS, tz: 11, display: 3,
                         flights: { home: "48.1374,11.5755", place: "Munich", status: "ok", source: "adsbfi", planes: 12 } });
  await page.route("https://geocoding-api.open-meteo.com/**", (route) => route.abort());
  await page.goto("/");
  await expect(page.locator("#flightNow")).toHaveText("12 planes nearby, from adsb.fi while Flightradar24 is out.");
  const radius = page.getByRole("combobox", { name: /^Within/ });
  // Choices in the panel's units, plus the radius it has.
  await expect(radius.locator("option")).toHaveText(["5 km", "10 km", "25 km", "50 km", "100 km", "150 km", "10 mi"]);
  await expect(radius).toHaveValue("10mi");
  const where = page.getByRole("textbox", { name: "Home location" });
  await where.fill("95, 10");
  await where.press("Enter");
  await expect(page.locator("#flightMsg")).toHaveText("Latitude goes from -90 to 90 and longitude from -180 to 180.");
  await where.fill("51.5 -0.12");
  await page.getByRole("button", { name: "Find" }).click();
  await expectSet(request, { flyhome: "51.5000,-0.1200", flyplace: "" });
  await expect(page.locator("#flightHome")).toHaveText("51.5000, -0.1200");
  await where.fill("Atlantis");
  await page.getByRole("button", { name: "Find" }).click();
  await expect(page.locator("#flightMsg")).toHaveText(
    "Couldn't reach the place search. Type the latitude and longitude instead, like 40.64, -73.78.");

  await reset(request, { displays: FLIGHT_DISPLAYS, split: 8, panels: 4,
                         flights: { home: "48.1374,11.5755", status: "failing" } });
  await page.reload();
  await expect(page.locator("#flightNow")).toHaveText(
    "Can't reach the flight data right now. The panel keeps trying.");
  await expect(page.locator("#splitNow")).toHaveText("Showing Flight Tracker.");

  // Near the 180th meridian adsb.fi is read on purpose
  await reset(request, { displays: FLIGHT_DISPLAYS, display: 3,
                         flights: { home: "-16.4300,179.3800", status: "ok", source: "adsbfi", planes: 3, fr24: "skip" } });
  await page.reload();
  await expect(page.locator("#flightNow")).toHaveText("3 planes nearby, from adsb.fi.");

  // Nothing within the distance: it says how far it looked
  await reset(request, { displays: FLIGHT_DISPLAYS, display: 3,
                         flights: { home: "48.1374,11.5755", status: "wide", source: "fr24", planes: 2, wide: 50,
                                    radius: 10, radius_unit: "km" } });
  await page.reload();
  await expect(page.locator("#flightNow")).toHaveText(
    "No planes within 10 km; showing the nearest, up to 50 km away, from Flightradar24.");
  await reset(request, { displays: FLIGHT_DISPLAYS, display: 3, tz: 11,
                         flights: { home: "48.1374,11.5755", status: "ok", source: "fr24", planes: 0, wide: 400,
                                    radius: 10, radius_unit: "km" } });
  await page.reload();
  await expect(page.locator("#flightNow")).toHaveText("No planes nearby right now, out to 400 km, from Flightradar24.");
  // A new distance starts over at it
  await page.getByRole("combobox", { name: /^Within/ }).selectOption("25km");
  await expectSet(request, { flyradius: "25km" });
  const st = await deviceState(request);
  expect(st.flights.wide).toBeUndefined();
  expect(st.flights.radius).toBe(25);

  // In the second area at night: the date under the board's clock
  await reset(request, { displays: FLIGHT_DISPLAYS, split: 8, panels: 4, night_now: true,
                         flights: { home: "48.1374,11.5755", status: "old", source: "fr24", planes: 12 } });
  await page.reload();
  expect((await deviceState(request)).split_now).toBe("date");
  await expect(page.locator("#flightNow")).toHaveText("Not reading planes now: the panel reads them only while "
    + "Flight Tracker is on it. The clock is up for the night hours, and Flight Tracker comes back after them.");

  // Picked, with the night clock up and an old count
  await reset(request, { displays: FLIGHT_DISPLAYS, display: 3, night_now: true,
                         flights: { home: "48.1374,11.5755", status: "old", source: "fr24", planes: 12 } });
  await page.reload();
  await expect(page.locator("#flightNow")).toHaveText("Not reading planes now: the panel reads them only while "
    + "Flight Tracker is on it. The clock is up for the night hours, and Flight Tracker comes back after them.");
});

// Planespotters' photo API: by hex, then by registration.
const PNG_1PX = Buffer.from("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNkYPhfDwAChwGA60e6kgAAAABJRU5ErkJggg==", "base64");
const spotted = (id, by) => ({ photos: [{
  id,
  thumbnail: { src: `https://t.plnspttrs.net/1/${id}_t.jpg`, size: { width: 200, height: 133 } },
  thumbnail_large: { src: `https://t.plnspttrs.net/1/${id}_280.jpg`, size: { width: 420, height: 280 } },
  link: `https://www.planespotters.net/photo/${id}/n?utm_source=api`,
  photographer: by,
}] });
const NYC_PLANES = { home: "40.7100,-74.0100", status: "ok", source: "fr24", planes: 12 };
// answers by path, like "hex/accd69"; "down" fails the read
const routePhotos = async (page, answers) => {
  const asked = [];
  await page.route("https://api.planespotters.net/**", (route) => {
    const path = new URL(route.request().url()).pathname.replace("/pub/photos/", "");
    asked.push(path);
    const a = answers[path];
    return a === "down" ? route.abort() : route.fulfill({ json: a || { photos: [] } });
  });
  await page.route("https://t.plnspttrs.net/**", (route) => route.fulfill({ contentType: "image/png", body: PNG_1PX }));
  return asked;
};

test("the Flight Tracker card shows the card's plane's photo with its photographer and a link", async ({ page, request }) => {
  const asked = await routePhotos(page, {
    "hex/accd69": spotted("1987790", "Jay Huang"),
    "reg/N594JB": spotted("1871733", "Gerrit Griem"),
  });
  const show = (flights) => reset(request, { displays: FLIGHT_DISPLAYS, display: 3, flights: { ...NYC_PLANES, ...flights } });
  await show({ nearest: "DAL1011", nearest_hex: "accd69", nearest_reg: "N924DZ" });
  await page.clock.install();
  await page.goto("/");
  const fig = page.locator("#flightPhoto");
  const img = page.locator("#flightPhotoImg");
  const by = page.locator("#flightPhotoBy");
  await expect(fig).toBeVisible();
  await expect(img).toHaveAttribute("src", "https://t.plnspttrs.net/1/1987790_280.jpg");
  await expect(img).toHaveAttribute("alt", "Photo of DAL1011");
  await expect(page.locator("#flightPhotoOf")).toHaveText("DAL1011");
  await expect(by).toHaveText("Photo: Jay Huang, Planespotters.net");
  await expect(by).toHaveAttribute("href", "https://www.planespotters.net/photo/1987790/n?utm_source=api");
  await expect(page.locator("#flightPhotoLink")).toHaveAttribute("href", "https://www.planespotters.net/photo/1987790/n?utm_source=api");
  expect(asked).toEqual(["hex/accd69"]);

  // No photo under its hex: its registration's
  await show({ nearest: "JBU2128", nearest_hex: "a7ad0d", nearest_reg: "N594JB" });
  await page.clock.fastForward(16000);
  await expect(by).toHaveText("Photo: Gerrit Griem, Planespotters.net");
  await expect(img).toHaveAttribute("src", "https://t.plnspttrs.net/1/1871733_280.jpg");
  await expect(page.locator("#flightPhotoOf")).toHaveText("JBU2128");

  // Back to the first plane: kept from before
  await show({ nearest: "DAL1011", nearest_hex: "accd69", nearest_reg: "N924DZ" });
  await page.clock.fastForward(16000);
  await expect(by).toHaveText("Photo: Jay Huang, Planespotters.net");
  expect(asked).toEqual(["hex/accd69", "hex/a7ad0d", "reg/N594JB"]);

  // No photo anywhere: nothing shows
  await show({ nearest: "N7QD", nearest_hex: "a9513e", nearest_reg: "N7QD" });
  await page.clock.fastForward(16000);
  await expect(fig).toBeHidden();
  await expect.poll(() => asked.slice(3)).toEqual(["hex/a9513e", "reg/N7QD"]);
  await page.clock.fastForward(16000);
  await expect(fig).toBeHidden();
  expect(asked.length).toBe(5);

  // No planes nearby: nothing either
  await show({ nearest: "DAL1011", nearest_hex: "accd69", nearest_reg: "N924DZ" });
  await page.clock.fastForward(16000);
  await expect(fig).toBeVisible();
  await show({ planes: 0 });
  await page.clock.fastForward(16000);
  await expect(fig).toBeHidden();
  expect(asked.length).toBe(5);
});

test("the Flight Tracker card asks Planespotters again a minute after it can't be reached", async ({ page, request }) => {
  const answers = { "hex/accd69": "down" };
  const asked = await routePhotos(page, answers);
  await reset(request, { displays: FLIGHT_DISPLAYS, display: 3,
                         flights: { ...NYC_PLANES, nearest: "DAL1011", nearest_hex: "accd69" } });
  await page.clock.install();
  await page.goto("/");
  const fig = page.locator("#flightPhoto");
  await expect.poll(() => asked).toEqual(["hex/accd69"]);
  await expect(fig).toBeHidden();
  answers["hex/accd69"] = spotted("1987790", "Jay Huang");
  await page.clock.fastForward(16000);
  await expect(fig).toBeHidden();
  expect(asked).toEqual(["hex/accd69"]);
  await page.clock.fastForward(60000);
  await expect(fig).toBeVisible();
  await expect(page.locator("#flightPhotoBy")).toHaveText("Photo: Jay Huang, Planespotters.net");
  expect(asked).toEqual(["hex/accd69", "hex/accd69"]);
});

test("the second area keeps each tap through a slow re-read", async ({ page, request }) => {
  await reset(request, { panels: 4 });
  await page.goto("/");
  const split = page.getByRole("combobox", { name: /^Shows/ });
  await expect(split).toHaveValue("0");
  await slowReads(page, 1000);
  await split.selectOption("3");
  await sleep(600);
  await page.getByRole("switch", { name: "Night hours" }).click();
  await expect(split).toHaveValue("3");
  await staysAs(page.locator("#splitHint"),
    ["Recent final scores and the games still to come today, for your team's and your favorites' leagues."], 2500);
  expect(await sets(request)).toEqual([{ split: "3" }, { night: "1" }]);
});

test("with the second area rotating live games, big plays show there and Switch from my team goes", async ({ page, request }) => {
  await reset(request, { panels: 2, rows: 2, split: 1, split_n: 3 });
  await page.goto("/");
  await expect(page.locator("#splitNow")).toHaveText("Rotating 3 live games.");
  await expect(page.locator("#watchHint")).toContainText("shows in the second area");
  await expect(page.locator("#watchMineRow")).toBeHidden();
  await reset(request, { panels: 2, rows: 2, split: 1, split_n: 0 });
  await page.reload();
  await expect(page.locator("#splitNow")).toHaveText("No other live games: showing the clock.");
  await reset(request, { panels: 2, rows: 2, split: 4 });
  await page.reload();
  await expect(page.locator("#watchHint")).toContainText("about every 45 seconds");
  await expect(page.locator("#watchMineRow")).toBeVisible();
});

test("a night time cleared in its field isn't posted", async ({ page, request }) => {
  await reset(request, { night: true });
  await page.goto("/");
  await expect(page.locator("#nightRows")).toBeVisible();
  await page.locator("#nightstart").fill("");
  await sleep(500);
  expect(await sets(request)).toEqual([]);
  await page.locator("#nightstart").fill("21:45");
  await expectSet(request, { nightstart: "21:45" });
});

const BET = { slot: 1, l: "nfl", id: 6, abbr: "DAL", type: "spread", half: -7, text: "DAL -3.5" };
const openBets = async (page) => {
  if (!(await page.locator("#betCard").evaluate((d) => d.open))) await page.locator("#betCard summary").click();
  await expect(page.locator("#betAdd")).toBeVisible();
};

test("the Bets card adds a spread on a team from the picker, and the board shows it on its game", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#betCard")).toBeVisible();
  await openBets(page);
  await expect(page.locator("#betList")).toHaveText("No bets yet.");
  await expect(page.locator("#betline")).toBeHidden();
  await page.locator("#betTeam").click();
  await expect(page.locator(".sheet")).toHaveAttribute("aria-label", "Pick the bet's team");
  // A golf tour or a racing series takes no bet.
  await expect(page.locator(".tabs button", { hasText: "Golf" })).toBeHidden();
  await expect(page.locator(".tabs button", { hasText: "Racing" })).toBeHidden();
  await page.locator("#q").fill("Dallas Cowboys");
  await page.locator("#tiles .tile", { hasText: "Dallas Cowboys" }).click();
  await expect(page.locator("#modal")).not.toHaveClass(/open/);
  await expect(page.locator("#betTeam")).toHaveText("Dallas Cowboys");
  await page.locator("#betLine").fill("-3.5");
  await page.locator("#betAdd").click();
  // Slot 0: the panel picks the first empty slot
  await expectSet(request, { bet: "0,nfl,6,spread,-3.5" });
  await expect(page.locator("#toast")).toHaveText("Added DAL -3.5");
  await expect(page.locator("#betList .betrow label")).toHaveCount(1);
  await expect(page.locator("#betList .betrow label")).toContainText("DAL -3.5");
  await expect(page.locator("#betList .betrow small")).toContainText("DAL vs PHI");
  await expect(page.locator("#betSum")).toHaveText("1 of 8");
  // Before kickoff the board shows the line only.
  await expect(page.locator("#betline .bet")).toHaveText(["DAL -3.5"]);
  // The team stays picked for the next bet
  await page.locator("#betType").selectOption("over");
  await expect(page.locator("#betLineHint")).toHaveText("Total points in the game, like 47.5");
  await page.locator("#betLine").fill("47.5");
  await page.locator("#betLine").press("Enter");
  await expectSet(request, { bet: "0,nfl,6,over,47.5" });
  expect((await deviceState(request)).bets.map((b) => b.slot)).toEqual([1, 2]);
  await expect(page.locator("#betline .bet")).toHaveText(["DAL -3.5", "OVER 47.5"]);
});

test("the Bets card takes a bet on a minor league team, found by its level too", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await openBets(page);
  await page.locator("#betTeam").click();
  await expect(page.locator(".tabs button", { hasText: "MiLB" })).toBeVisible();
  await page.locator("#q").fill("triple-a durham");
  await expect(page.locator("#tiles .tile")).toHaveCount(1);
  await page.locator("#tiles .tile", { hasText: "Durham Bulls" }).click();
  await expect(page.locator("#betTeam")).toHaveText("Durham Bulls");
  await page.locator("#betType").selectOption("ml");
  await page.locator("#betAdd").click();
  await expectSet(request, { bet: "0,milb,234,ml," });
  await expect(page.locator("#toast")).toHaveText("Added DUR ML");
  await expect(page.locator("#betList .betrow label")).toContainText("DUR ML");
});

test("the Bets card takes a bet on an AHL or ECHL team, from its tab", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await openBets(page);
  await page.locator("#betTeam").click();
  await page.locator(".tabs button", { hasText: /^AHL$/ }).click();
  await page.locator("#tiles .tile", { hasText: "Syracuse Crunch" }).click();
  await expect(page.locator("#betTeam")).toHaveText("Syracuse Crunch");
  await page.locator("#betType").selectOption("ml");
  await page.locator("#betAdd").click();
  await expectSet(request, { bet: "0,ahl,324,ml," });
  await expect(page.locator("#toast")).toHaveText("Added SYR ML");
  await expect(page.locator("#betList .betrow label")).toContainText("SYR ML");
  // An ECHL total, found by search from any tab
  await page.locator("#betTeam").click();
  await page.locator("#q").fill("rapid city");
  await expect(page.locator("#tiles .tile")).toHaveCount(1);
  await page.locator("#tiles .tile", { hasText: "Rapid City Rush" }).click();
  await page.locator("#betType").selectOption("over");
  await page.locator("#betLine").fill("6.5");
  await page.locator("#betAdd").click();
  await expectSet(request, { bet: "0,echl,70,over,6.5" });
  await expect(page.locator("#betList .betrow label")).toContainText(["SYR ML", "OVER 6.5"]);
});

test("the Bets card says what's wrong with a bet before posting it", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await openBets(page);
  const msg = page.locator("#betMsg");
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("Pick the team first.");
  await page.locator("#betTeam").click();
  await page.locator("#q").fill("Buffalo");
  await page.locator("#tiles .tile", { hasText: "Buffalo Bills" }).click();
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("Type the spread, like 3.5.");
  await expect(page.locator("#betLine")).toBeFocused();
  await page.locator("#betLine").fill("3.25");
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("Lines go in whole or half points, like 3 or 3.5.");
  await page.locator("#betLine").fill("three");
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("That isn't a number. Type it like 3.5.");
  await page.locator("#betLine").fill("3,25");
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("Lines go in whole or half points, like 3 or 3.5.");
  await page.locator("#betLine").fill("-120");
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("The panel takes spreads up to 99.5.");
  await page.locator("#betType").selectOption("under");
  await expect(msg).toBeHidden();
  await page.locator("#betLine").fill("-44");
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("A total has no + or -. Type it like 47.5.");
  await page.locator("#betLine").fill("0");
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("A total is more than 0.");
  expect((await sets(request)).filter((q) => q.bet)).toEqual([]);
  // PK is 0, ML has no line, "+7.0" is +7
  await page.locator("#betType").selectOption("spread");
  await page.locator("#betLine").fill("PK");
  await page.locator("#betAdd").click();
  await expectSet(request, { bet: "0,nfl,2,spread,0" });
  await expect(msg).toBeHidden();
  await page.locator("#betType").selectOption("ml");
  await expect(page.locator("#betLineRow")).toBeHidden();
  await page.locator("#betAdd").click();
  await expectSet(request, { bet: "0,nfl,2,ml," });
  await page.locator("#betType").selectOption("spread");
  await page.locator("#betLine").fill("+7.0");
  await page.locator("#betAdd").click();
  await expectSet(request, { bet: "0,nfl,2,spread,+7" });
  await expect(page.locator("#betList .betrow")).toHaveCount(3);
  // An unsigned spread waits for the owner to pick
  await page.locator("#betLine").fill("7");
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("Tap \u2212 if the team is the favorite or + if it's the underdog.");
  await page.getByRole("button", { name: "Plus, the underdog" }).click();
  await expect(msg).toBeHidden();
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("You have that bet already.");
  // A comma decimal, as comma-locale phones type it
  await page.locator("#betLine").fill("3,5");
  await page.getByRole("button", { name: "Minus, the favorite" }).click();
  await page.locator("#betAdd").click();
  await expectSet(request, { bet: "0,nfl,2,spread,-3.5" });
  await expect(page.locator("#toast")).toHaveText("Added BUF -3.5");
  await page.locator("#betType").selectOption("under");
  await page.locator("#betLine").fill("44,5");
  await page.locator("#betAdd").click();
  await expectSet(request, { bet: "0,nfl,2,under,44.5" });
  expect((await sets(request)).filter((q) => q.bet).length).toBe(5);
});

test("the spread's sign comes from the minus and plus buttons, so no keyboard needs a minus", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await openBets(page);
  await page.locator("#betTeam").click();
  await page.locator("#q").fill("Buffalo");
  await page.locator("#tiles .tile", { hasText: "Buffalo Bills" }).click();
  // iPhone's decimal pad has no minus key
  await expect(page.locator("#betLine")).toHaveAttribute("inputmode", "decimal");
  const minus = page.getByRole("button", { name: "Minus, the favorite" });
  const plus = page.getByRole("button", { name: "Plus, the underdog" });
  await expect(minus).toHaveAttribute("aria-pressed", "false");
  await expect(plus).toHaveAttribute("aria-pressed", "false");
  await page.locator("#betLine").fill("3.5");
  await page.locator("#betAdd").click();
  await expect(page.locator("#betMsg")).toHaveText("Tap \u2212 if the team is the favorite or + if it's the underdog.");
  expect((await sets(request)).filter((q) => q.bet)).toEqual([]);
  await minus.click();
  await expect(minus).toHaveAttribute("aria-pressed", "true");
  await expect(page.locator("#betLine")).toBeFocused();
  await page.locator("#betAdd").click();
  await expectSet(request, { bet: "0,nfl,2,spread,-3.5" });
  await expect(page.locator("#toast")).toHaveText("Added BUF -3.5");
  // The next bet starts with neither side picked.
  await expect(minus).toHaveAttribute("aria-pressed", "false");
  await expect(page.locator("#betLine")).toHaveValue("");
  // Typed sign lights its button; the other button flips it
  await page.locator("#betLine").pressSequentially("-6");
  await expect(minus).toHaveAttribute("aria-pressed", "true");
  await plus.click();
  await expect(page.locator("#betLine")).toHaveValue("+6");
  await expect(plus).toHaveAttribute("aria-pressed", "true");
  await expect(minus).toHaveAttribute("aria-pressed", "false");
  await page.locator("#betAdd").click();
  await expectSet(request, { bet: "0,nfl,2,spread,+6" });
  // A total has no side.
  await page.locator("#betType").selectOption("over");
  await expect(page.locator("#betSign")).toBeHidden();
});

test("a double tap on Add bet adds the bet once", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await openBets(page);
  await page.locator("#betTeam").click();
  await page.locator("#q").fill("Buffalo");
  await page.locator("#tiles .tile", { hasText: "Buffalo Bills" }).click();
  await page.locator("#betType").selectOption("ml");
  await page.locator("#betAdd").dblclick();
  await expectSet(request, { bet: "0,nfl,2,ml," });
  await expect(page.locator("#betList .betrow")).toHaveCount(1);
  await sleep(1000);
  expect((await sets(request)).filter((q) => q.bet)).toEqual([{ bet: "0,nfl,2,ml," }]);
  expect((await deviceState(request)).bets.length).toBe(1);
});

test("two device pages adding a bet at the same time each keep theirs", async ({ page, request, baseURL }) => {
  await reset(request);
  const other = await page.context().newPage();
  await other.route((url) => url.origin !== new URL(baseURL).origin, (route) => route.fulfill({ status: 404, body: "" }));
  await other.route("https://site.api.espn.com/**", (route) => route.fulfill({ json: { events: [] } }));
  for (const p of [page, other]) {
    await p.goto("/");
    await openBets(p);
  }
  // Stale like a woken phone tab: slot 1 looks free
  const before = await deviceState(request);
  await other.route("**/gameday/state*", (route) => route.fulfill({ json: before }));
  const add = async (p, name) => {
    await p.locator("#betTeam").click();
    await p.locator("#q").fill(name);
    await p.locator("#tiles .tile", { hasText: name }).click();
    await p.locator("#betType").selectOption("ml");
    await p.locator("#betAdd").click();
  };
  // Neither page sees the other's bet before adding
  await add(page, "Buffalo Bills");
  await add(other, "Miami Dolphins");
  await expect.poll(async () => (await deviceState(request)).bets.map((b) => b.slot + " " + b.text)).toEqual(["1 BUF ML", "2 MIA ML"]);
  await other.close();
});

test("a full Bets card says to remove one first", async ({ page, request }) => {
  const bets = [1, 2, 3, 4, 5, 6, 7, 8].map((slot) => ({ ...BET, slot, half: -slot * 2, text: "DAL -" + slot, st: "waiting" }));
  await reset(request, { bets });
  await page.goto("/");
  await openBets(page);
  await expect(page.locator("#betSum")).toHaveText("8 of 8");
  await page.locator("#betTeam").click();
  await page.locator("#q").fill("Buffalo");
  await page.locator("#tiles .tile", { hasText: "Buffalo Bills" }).click();
  await page.locator("#betType").selectOption("ml");
  await page.locator("#betAdd").click();
  await expect(page.locator("#betMsg")).toHaveText("All 8 bets are in use. Remove one first.");
  expect((await sets(request)).filter((q) => q.bet)).toEqual([]);
});

test("a bet in a live game shows where it stands on the board and in the card, and can be removed", async ({ page, request }) => {
  await reset(request);
  const g = (await deviceState(request)).game;
  const live = { ...BET, st: "covering", ev: "401772001", kick: g.kick, oa: "PHI", ts: 14, os: 10 };
  const total = { slot: 3, l: "nfl", id: 21, abbr: "PHI", type: "under", half: 47, text: "UNDER 23.5", st: "not_covering",
    ev: "401772001", kick: g.kick, oa: "DAL", ts: 10, os: 14 };
  const waiting = { slot: 5, l: "nba", id: 2, abbr: "BOS", type: "ml", half: 0, text: "BOS ML", st: "waiting" };
  const won = { slot: 6, l: "nfl", id: 21, abbr: "PHI", type: "spread", half: 7, text: "PHI +3.5", st: "won",
    ev: "401771999", kick: g.kick - 7 * 86400, oa: "NYG", ts: 20, os: 21 };
  await reset(request, { game: { ...g, ...LIVE }, bets: [live, total, waiting, won] });
  await page.goto("/");
  await expect(page.locator("#betline .bet")).toHaveText(["DAL -3.5 COVERING", "UNDER 23.5 NOT COVERING"]);
  await expect(page.locator("#betline .bet").first()).toHaveClass(/good/);
  await expect(page.locator("#betline .bet").last()).toHaveClass(/bad/);
  await openBets(page);
  const rows = page.locator("#betList .betrow");
  await expect(rows).toHaveCount(4);
  await expect(rows.nth(0).locator("small")).toHaveText("DAL vs PHI · 14-10");
  await expect(rows.nth(0).locator(".bet")).toHaveText("COVERING");
  await expect(rows.nth(1).locator(".bet")).toHaveText("NOT COVERING");
  await expect(rows.nth(2).locator("small")).toHaveText("Starts when the panel shows a BOS game");
  await expect(rows.nth(2).locator(".bet")).toHaveCount(0);
  await expect(rows.nth(3).locator("small")).toHaveText("PHI vs NYG · Final 20-21");
  await expect(rows.nth(3).locator(".bet")).toHaveText("WON");
  await rows.nth(0).getByRole("button", { name: "Remove DAL -3.5" }).click();
  await expectSet(request, { betdel: "1" });
  await expect(page.locator("#toast")).toHaveText("Removed DAL -3.5");
  await expect(rows).toHaveCount(3);
  await expect(page.locator("#betline .bet")).toHaveText(["UNDER 23.5 NOT COVERING"]);
});

test("firmware without bets has no Bets card", async ({ page, request }) => {
  await reset(request, { bets: null, betmax: null });
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await expect(page.locator("#gstate")).toHaveText("UPCOMING");
  await expect(page.locator("#betCard")).toBeHidden();
  await expect(page.locator("#betline")).toBeHidden();
});

const BILLS_ROSTER = {
  team: { id: "2", abbreviation: "BUF" },
  athletes: [
    { position: "offense", items: [
      { id: "3918298", firstName: "Josh", lastName: "Allen", displayName: "Josh Allen", jersey: "17", position: { abbreviation: "QB" } },
      { id: "4379399", firstName: "James", lastName: "Cook", displayName: "James Cook", jersey: "4", position: { abbreviation: "RB" } },
      { id: "2576623", firstName: "Marquez", lastName: "Valdes-Scantling", displayName: "Marquez Valdes-Scantling", jersey: "11", position: { abbreviation: "WR" } },
    ] },
    { position: "specialTeam", items: [
      { id: "3051392", firstName: "Tyler", lastName: "Bass", displayName: "Tyler Bass", jersey: "2", position: { abbreviation: "PK" } },
    ] },
  ],
};
// Flat, as ESPN sends some leagues' rosters, with two brothers.
const DEVILS_ROSTER = {
  athletes: [
    { id: "4565222", firstName: "Jack", lastName: "Hughes", displayName: "Jack Hughes", jersey: "86", position: { abbreviation: "C" } },
    { id: "4697389", firstName: "Luke", lastName: "Hughes", displayName: "Luke Hughes", jersey: "43", position: { abbreviation: "D" } },
    { id: "3114758", firstName: "Nico", lastName: "Hischier", displayName: "Nico Hischier", jersey: "13", position: { abbreviation: "C" } },
    { id: "x", displayName: "Not an id" },
  ],
};
const ALLEN = { l: "nfl", id: 3918298, team: 2, name: "ALLEN" };
const pickPlayerTeam = async (page, name) => {
  await page.locator("#playerTeam").click();
  await expect(page.locator(".sheet")).toHaveAttribute("aria-label", "Pick the player's team");
  // Golf tours and racing series have no players
  await expect(page.locator(".tabs button", { hasText: "Golf" })).toBeHidden();
  await expect(page.locator(".tabs button", { hasText: "Racing" })).toBeHidden();
  await page.locator("#q").fill(name);
  await page.locator("#tiles .tile", { hasText: name }).click();
  await expect(page.locator("#modal")).not.toHaveClass(/open/);
  await expect(page.locator("#playerTeam")).toHaveText(name);
};

test("the Favorite players card adds a player from a team's roster and removes one", async ({ page, request }) => {
  await reset(request);
  await page.route("https://site.api.espn.com/apis/site/v2/sports/football/nfl/teams/2/roster", (route) => route.fulfill({ json: BILLS_ROSTER }));
  await page.goto("/");
  await expect(page.locator("#playerCard")).toBeVisible();
  await expect(page.locator("#playerList")).toHaveText("No favorite players yet.");
  await expect(page.locator("#playerAdd")).toBeHidden();
  await pickPlayerTeam(page, "Buffalo Bills");
  // Grouped by position: every group's players, by last name.
  await expect(page.locator("#playerPick option")).toHaveText([
    "Josh Allen \u00b7 QB #17", "Tyler Bass \u00b7 PK #2", "James Cook \u00b7 RB #4", "Marquez Valdes-Scantling \u00b7 WR #11",
  ]);
  await page.locator("#playerPick").selectOption("3918298");
  await page.locator("#playerAdd").click();
  // The name the panel shows: the last name in capitals.
  await expectSet(request, { player: "nfl,3918298,2,ALLEN" });
  await expect(page.locator("#toast")).toHaveText("Added Josh Allen");
  await expect(page.locator("#playerList .playerrow label")).toHaveCount(1);
  await expect(page.locator("#playerList .playerrow label")).toContainText("ALLEN");
  await expect(page.locator("#playerList .playerrow small")).toHaveText("Buffalo Bills");
  // Again: the page says so and posts nothing.
  await page.locator("#playerAdd").click();
  await expect(page.locator("#playerMsg")).toHaveText("Josh Allen is a favorite already.");
  // A long name is cut to the panel's 10 characters.
  await page.locator("#playerPick").selectOption("2576623");
  await page.locator("#playerAdd").click();
  await expectSet(request, { player: "nfl,2576623,2,VALDES-SCA" });
  expect((await deviceState(request)).players.map((pl) => pl.name)).toEqual(["ALLEN", "VALDES-SCA"]);
  await page.getByRole("button", { name: "Remove ALLEN" }).click();
  await expectSet(request, { playerdel: "nfl,3918298" });
  await expect(page.locator("#toast")).toHaveText("Removed ALLEN");
  await expect(page.locator("#playerList .playerrow label")).toHaveCount(1);
  await expect(page.locator("#playerList .playerrow label")).toContainText("VALDES-SCA");
});

test("the Favorite players card leaves minor league, AHL and ECHL teams out of its team chooser", async ({ page, request }) => {
  const side = (id, abbr, teamName, score) => ({ team: { id, abbreviation: abbr, teamName }, score });
  await page.route("https://statsapi.mlb.com/**", (route) => route.fulfill({
    json: { dates: [{ games: [
      { gamePk: 2, gameDate: "2026-07-04T23:05:00Z", status: { codedGameState: "I" },
        teams: { away: side(235, "MEM", "Redbirds", 3), home: side(234, "DUR", "Bulls", 2) },
        linescore: { currentInning: 7, inningState: "Bottom", scheduledInnings: 9 } },
    ] }] },
  }));
  // Following MiLB, the chooser opens on an ESPN tab
  await reset(request, { team: { l: "milb", id: 234, abbr: "DUR", name: "Durham Bulls" } });
  await page.goto("/");
  await page.locator("#playerTeam").click();
  await expect(page.locator(".sheet")).toHaveAttribute("aria-label", "Pick the player's team");
  await expect(page.locator(".tabs button", { hasText: "MiLB" })).toBeHidden();
  await expect(page.locator(".tabs button", { hasText: "AHL" })).toBeHidden();
  await expect(page.locator(".tabs button", { hasText: "ECHL" })).toBeHidden();
  await expect(page.locator(".tabs button", { hasText: "NHL" })).toBeVisible();
  await expect(page.locator(".tabs button", { hasText: "On now" })).toBeVisible();
  // On now's minor league sides pick no roster
  await page.locator(".tabs button", { hasText: "On now" }).click();
  await expect(page.locator("#tiles .game .side", { hasText: "Bulls" })).toBeDisabled();
  await expect(page.locator("#tiles .game .side", { hasText: "Redbirds" })).toBeDisabled();
  // Search across the tabs finds none of them either.
  await page.locator(".tabs button", { hasText: "MLB" }).first().click();
  for (const q of ["durham", "triple-a", "single-a", "crunch", "adirondack"]) {
    await page.locator("#q").fill(q);
    await expect(page.locator("#tiles .none")).toHaveText("No team matches");
  }
  await page.getByRole("button", { name: "Close" }).click();
  // Choosing the team still has them.
  await page.locator("#pick").click();
  await expect(page.locator(".tabs button", { hasText: "AHL" })).toBeVisible();
  await expect(page.locator(".tabs button", { hasText: "ECHL" })).toBeVisible();
  await page.locator(".tabs button", { hasText: "MiLB" }).click();
  await expect(page.locator("#tiles .tile")).toHaveCount(120);
  await page.locator("#q").fill("durham");
  await expect(page.locator("#tiles .tile .n")).toHaveText(["Durham Bulls"]);
});

test("the Favorite players card says when ESPN's roster can't be read, and tells two brothers apart", async ({ page, request }) => {
  await reset(request);
  let fail = true;
  await page.route("https://site.api.espn.com/apis/site/v2/sports/hockey/nhl/teams/11/roster",
    (route) => (fail ? route.fulfill({ status: 500, body: "" }) : route.fulfill({ json: DEVILS_ROSTER })));
  await page.goto("/");
  await pickPlayerTeam(page, "New Jersey Devils");
  await expect(page.locator("#playerMsg")).toHaveText(
    "Couldn't read the New Jersey Devils roster from ESPN. Check this device's internet connection and try again.");
  await expect(page.locator("#playerAdd")).toBeHidden();
  fail = false;
  await pickPlayerTeam(page, "New Jersey Devils");
  await expect(page.locator("#playerMsg")).toBeHidden();
  // Flat: each player once, any without an id dropped
  await expect(page.locator("#playerPick option")).toHaveCount(3);
  await page.locator("#playerPick").selectOption("4697389");
  await page.locator("#playerAdd").click();
  // Same last name as a teammate: add the initial
  await expectSet(request, { player: "nhl,4697389,11,L. HUGHES" });
  await page.locator("#playerPick").selectOption("3114758");
  await page.locator("#playerAdd").click();
  await expectSet(request, { player: "nhl,3114758,11,HISCHIER" });
  await expect(page.locator("#playerList .playerrow label")).toHaveCount(2);
});

test("a full Favorite players card says to remove one first", async ({ page, request }) => {
  const sixteen = Array.from({ length: 16 }, (_, i) => ({ l: "nfl", id: 1001 + i, team: 2, name: "P" + (i + 1) }));
  await reset(request, { players: sixteen });
  await page.route("https://site.api.espn.com/apis/site/v2/sports/football/nfl/teams/2/roster", (route) => route.fulfill({ json: BILLS_ROSTER }));
  await page.goto("/");
  await expect(page.locator("#playerList .playerrow label")).toHaveCount(16);
  await expect(page.locator("#playerSum")).toHaveText("16 of 16");
  await pickPlayerTeam(page, "Buffalo Bills");
  await page.locator("#playerAdd").click();
  await expect(page.locator("#playerMsg")).toHaveText("All 16 players are in use. Remove one first.");
  await sleep(300);
  expect((await sets(request)).filter((q) => q.player)).toEqual([]);
});

const FIFTEEN = Array.from({ length: 15 }, (_, i) => ({ l: "nfl", id: 1001 + i, team: 2, name: "P" + (i + 1) }));
const FIFTEEN_NAMES = FIFTEEN.map((pl) => pl.name);
const BILLS_URL = "https://site.api.espn.com/apis/site/v2/sports/football/nfl/teams/2/roster";
// Seventeen teammates: one more than the panel keeps
const SQUAD = ["Adams", "Baker", "Clark", "Davis", "Evans", "Foster", "Green", "Hill", "Irwin", "Jones",
  "King", "Lewis", "Moore", "Nash", "Owens", "Price", "Quinn"];
const SQUAD_ROSTER = { athletes: SQUAD.map((last, i) => ({ id: String(5001 + i), firstName: "Sam", lastName: last,
  displayName: "Sam " + last, jersey: String(i + 1), position: { abbreviation: "WR" } })) };

test("the Favorite players card fills all 16 slots, and the next player takes a removed one's slot", async ({ page, request }) => {
  test.setTimeout(60000);  // sixteen posts, each waiting for a re-read
  await reset(request);
  await page.route(BILLS_URL, (route) => route.fulfill({ json: SQUAD_ROSTER }));
  await page.goto("/");
  await pickPlayerTeam(page, "Buffalo Bills");
  for (let i = 0; i < 16; i++) {
    await page.locator("#playerPick").selectOption(String(5001 + i));
    await page.locator("#playerAdd").click();
    await expect(page.locator("#playerList .playerrow label")).toHaveCount(i + 1);
  }
  await expect(page.locator("#playerSum")).toHaveText("16 of 16");
  const names = SQUAD.slice(0, 16).map((last) => last.toUpperCase());
  expect((await sets(request)).filter((q) => q.player).map((q) => q.player))
    .toEqual(names.map((name, i) => `nfl,${5001 + i},2,${name}`));
  await page.locator("#playerPick").selectOption("5017");
  await page.locator("#playerAdd").click();
  await expect(page.locator("#playerMsg")).toHaveText("All 16 players are in use. Remove one first.");
  await sleep(300);
  expect((await sets(request)).filter((q) => q.player)).toHaveLength(16);
  // The 12th goes; the next add fills its slot
  await page.getByRole("button", { name: "Remove LEWIS" }).click();
  await expectSet(request, { playerdel: "nfl,5012" });
  await expect(page.locator("#playerList .playerrow label")).toHaveCount(15);
  await page.locator("#playerAdd").click();
  await expectSet(request, { player: "nfl,5017,2,QUINN" });
  await expect(page.locator("#playerList .playerrow label")).toHaveCount(16);
  names[11] = "QUINN";
  expect((await deviceState(request)).players.map((pl) => pl.name)).toEqual(names);
  await expect(page.locator("#playerList .playerrow label").nth(11)).toContainText("QUINN");
});

test("a player posted counts until the panel lists them, so two quick adds can't both take the last slot", async ({ page, request }) => {
  await reset(request, { players: FIFTEEN });
  await page.route(BILLS_URL, (route) => route.fulfill({ json: BILLS_ROSTER }));
  await page.goto("/");
  await expect(page.locator("#playerList .playerrow label")).toHaveCount(15);
  await pickPlayerTeam(page, "Buffalo Bills");
  await page.locator("#playerPick").selectOption("3918298");
  await page.locator("#playerAdd").click();
  await page.locator("#playerPick").selectOption("4379399");
  await page.locator("#playerAdd").click();
  await expect(page.locator("#playerMsg")).toHaveText("All 16 players are in use. Remove one first.");
  // "Added" once the panel lists him.
  await expect(page.locator("#toast")).toHaveText("Added Josh Allen");
  await expect(page.locator("#playerList .playerrow label")).toHaveCount(16);
  expect((await sets(request)).filter((q) => q.player)).toEqual([{ player: "nfl,3918298,2,ALLEN" }]);
  expect((await deviceState(request)).players.map((pl) => pl.name)).toEqual([...FIFTEEN_NAMES, "ALLEN"]);
});

test("a double tap on Add player posts the player once", async ({ page, request }) => {
  await reset(request);
  await page.route(BILLS_URL, (route) => route.fulfill({ json: BILLS_ROSTER }));
  await page.goto("/");
  await pickPlayerTeam(page, "Buffalo Bills");
  await page.locator("#playerPick").selectOption("3918298");
  await page.locator("#playerAdd").dblclick();
  await expect(page.locator("#toast")).toHaveText("Added Josh Allen");
  await sleep(300);
  expect((await sets(request)).filter((q) => q.player)).toEqual([{ player: "nfl,3918298,2,ALLEN" }]);
  await expect(page.locator("#playerMsg")).toBeHidden();
});

test("a player the panel didn't keep is never shown as added", async ({ page, request }) => {
  await reset(request, { players: FIFTEEN });
  // Another page took the last slot; ours reads stale state
  let stale = null;
  await page.route("**/gameday/state*", async (route) => {
    const res = await route.fetch();
    await route.fulfill(stale ? { json: stale } : { response: res });
  });
  await page.route("**/gameday/set*", async (route) => {
    stale = null;
    await route.continue();
  });
  await page.route(BILLS_URL, (route) => route.fulfill({ json: BILLS_ROSTER }));
  await page.goto("/");
  await expect(page.locator("#playerList .playerrow label")).toHaveCount(15);
  await pickPlayerTeam(page, "Buffalo Bills");
  stale = await deviceState(request);
  await request.post("/gameday/set?player=" + encodeURIComponent("nfl,4379399,2,COOK"));
  await page.locator("#playerPick").selectOption("3918298");
  await page.locator("#playerAdd").click();
  await expectSet(request, { player: "nfl,3918298,2,ALLEN" });
  await expect(page.locator("#playerMsg")).toHaveText("All 16 players are in use. Remove one first.");
  await expect(page.locator("#playerList .playerrow label").last()).toContainText("COOK");
  expect(await page.locator("#toast").textContent()).not.toBe("Added Josh Allen");
  expect((await deviceState(request)).players.map((pl) => pl.name)).toEqual([...FIFTEEN_NAMES, "COOK"]);
});

// ---- player props ----
const pickPropTeam = async (page, name) => {
  await page.locator("#betTeam").click();
  await expect(page.locator(".sheet")).toHaveAttribute("aria-label", "Pick the player's team");
  await page.locator("#q").fill(name);
  await page.locator("#tiles .tile", { hasText: name }).click();
  await expect(page.locator("#modal")).not.toHaveClass(/open/);
  await expect(page.locator("#betTeam")).toHaveText(name);
};

test("the Bets card adds a player prop on a player from the team's roster", async ({ page, request }) => {
  await reset(request);
  await page.route(BILLS_URL, (route) => route.fulfill({ json: BILLS_ROSTER }));
  await page.goto("/");
  await openBets(page);
  await expect(page.locator("#propRows")).toBeHidden();
  await page.locator("#betType").selectOption("prop");
  await expect(page.locator("#propRows")).toBeVisible();
  await expect(page.locator("#betTeamHint")).toHaveText("The player's team. Minor league teams have no player props.");
  // Minor league teams have no rosters on ESPN.
  await page.locator("#betTeam").click();
  await expect(page.locator(".tabs button", { hasText: "MiLB" })).toBeHidden();
  await expect(page.locator(".tabs button", { hasText: "AHL" })).toBeHidden();
  await expect(page.locator(".tabs button", { hasText: "Golf" })).toBeHidden();
  await page.getByRole("button", { name: "Close" }).click();
  await pickPropTeam(page, "Buffalo Bills");
  await expect(page.locator("#propPick option")).toHaveText([
    "Josh Allen · QB #17", "Tyler Bass · PK #2", "James Cook · RB #4", "Marquez Valdes-Scantling · WR #11",
  ]);
  // Football's stats, in the page's words.
  await expect(page.locator("#propStat option").first()).toHaveText("Passing yards");
  await expect(page.locator("#propStat option", { hasText: "Anytime touchdown" })).toHaveCount(1);
  await expect(page.locator("#propStat option", { hasText: "Rebounds" })).toHaveCount(0);
  await page.locator("#propPick").selectOption("nfl:3918298");
  await page.locator("#propStat").selectOption("passyds");
  await page.locator("#propSide").selectOption("over");
  await expect(page.locator("#betLine")).toHaveAttribute("inputmode", "decimal");
  await page.locator("#betLine").fill("250.5");
  await page.locator("#betAdd").click();
  await expectSet(request, { prop: "0,nfl,3918298,2,ALLEN,passyds,over,250.5" });
  await expect(page.locator("#toast")).toHaveText("Added ALLEN O 250.5 PASS YDS");
  await expect(page.locator("#betList .proprow label")).toContainText("ALLEN O 250.5 PASS YDS");
  await expect(page.locator("#betList .proprow small")).toHaveText("Starts when the panel shows a BUF game");
  await expect(page.locator("#betSum")).toHaveText("1 prop");
  // A yes prop has no side or line.
  await page.locator("#propPick").selectOption("nfl:4379399");
  await page.locator("#propStat").selectOption("td");
  await expect(page.locator("#propSideRow")).toBeHidden();
  await expect(page.locator("#betLineRow")).toBeHidden();
  await page.locator("#betAdd").click();
  await expectSet(request, { prop: "0,nfl,4379399,2,COOK,td,yes," });
  await expect(page.locator("#toast")).toHaveText("Added COOK ANY TD");
  // An under on a whole number
  await page.locator("#propStat").selectOption("rushyds");
  await page.locator("#propSide").selectOption("under");
  await page.locator("#betLine").fill("70");
  await page.locator("#betLine").press("Enter");
  await expectSet(request, { prop: "0,nfl,4379399,2,COOK,rushyds,under,70" });
  expect((await deviceState(request)).props.map((p) => p.slot)).toEqual([1, 2, 3]);
  await page.getByRole("button", { name: "Remove COOK ANY TD" }).click();
  await expectSet(request, { propdel: "2" });
  await expect(page.locator("#betList .proprow label")).toHaveCount(2);
  // Back to a spread: the prop's rows go.
  await page.locator("#betType").selectOption("spread");
  await expect(page.locator("#propRows")).toBeHidden();
  await expect(page.locator("#betSign")).toBeVisible();
});

test("the Bets card fills all 16 prop slots, removes slot 12 and fills it again", async ({ page, request }) => {
  test.setTimeout(60000);  // sixteen posts, each waiting for a re-read
  await reset(request);
  await page.route(BILLS_URL, (route) => route.fulfill({ json: BILLS_ROSTER }));
  await page.goto("/");
  await openBets(page);
  await page.locator("#betType").selectOption("prop");
  await pickPropTeam(page, "Buffalo Bills");
  await page.locator("#propPick").selectOption("nfl:3918298");
  await page.locator("#propStat").selectOption("passyds");
  await page.locator("#propSide").selectOption("over");
  const line = (i) => 200 + i + ".5";
  for (let i = 0; i < 16; i++) {
    await page.locator("#betLine").fill(line(i));
    await page.locator("#betAdd").click();
    await expect(page.locator("#betList .proprow")).toHaveCount(i + 1);
  }
  await expect(page.locator("#betSum")).toHaveText("16 props");
  const slots = Array.from({ length: 16 }, (_, i) => i + 1);
  expect((await sets(request)).filter((q) => q.prop).map((q) => q.prop))
    .toEqual(slots.map((_, i) => "0,nfl,3918298,2,ALLEN,passyds,over," + line(i)));
  expect((await deviceState(request)).props.map((p) => p.slot)).toEqual(slots);
  await page.locator("#betLine").fill("300.5");
  await page.locator("#betAdd").click();
  await expect(page.locator("#betMsg")).toHaveText("All 16 props are in use. Remove one first.");
  await sleep(300);
  expect((await sets(request)).filter((q) => q.prop)).toHaveLength(16);
  // Slot 12 empties, then the next prop refills it
  await page.getByRole("button", { name: "Remove ALLEN O 211.5 PASS YDS" }).click();
  await expectSet(request, { propdel: "12" });
  await expect(page.locator("#betList .proprow")).toHaveCount(15);
  expect((await deviceState(request)).props.map((p) => p.slot)).toEqual(slots.filter((s) => s !== 12));
  await page.locator("#betLine").fill("300.5");
  await page.locator("#betAdd").click();
  await expectSet(request, { prop: "0,nfl,3918298,2,ALLEN,passyds,over,300.5" });
  await expect(page.locator("#betList .proprow")).toHaveCount(16);
  const props = (await deviceState(request)).props;
  expect(props.map((p) => p.slot)).toEqual(slots);
  expect(props.find((p) => p.slot === 12).text).toBe("ALLEN O 300.5 PASS YDS");
});

test("on a 375 px phone the prop's player list spans the card under its label", async ({ page, request }) => {
  await page.setViewportSize({ width: 375, height: 800 });
  await reset(request);
  await page.route(BILLS_URL, (route) => route.fulfill({ json: BILLS_ROSTER }));
  await page.goto("/");
  await openBets(page);
  await page.locator("#betType").selectOption("prop");
  await pickPropTeam(page, "Buffalo Bills");
  await page.locator("#propPick").selectOption("nfl:2576623");
  const box = (sel) => page.locator(sel).boundingBox();
  const row = await box("#propRows > .ctl:first-of-type");
  const label = await box("label[for=propPick]");
  const pick = await box("#propPick");
  const favs = await box("#propFavs");
  expect(label.width).toBeGreaterThan(row.width * 0.9);
  expect(pick.width).toBeGreaterThan(row.width * 0.9);
  expect(pick.y).toBeGreaterThanOrEqual(label.y + label.height);
  expect(favs.y).toBeGreaterThanOrEqual(pick.y + pick.height);
  expect(await page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth)).toBeLessThanOrEqual(0);
});

test("the Favorite players button narrows the prop's players to the favorites, across teams", async ({ page, request }) => {
  await reset(request, { players: [ALLEN, { l: "nba", id: 4594268, team: 16, name: "EDWARDS" }] });
  await page.goto("/");
  await openBets(page);
  await page.locator("#betType").selectOption("prop");
  const favs = page.locator("#propFavs");
  await expect(favs).toHaveAttribute("aria-pressed", "false");
  await expect(page.locator("#propPickHint")).toHaveText("From the team's roster, or tap Favorite players");
  await favs.click();
  await expect(favs).toHaveAttribute("aria-pressed", "true");
  await expect(page.locator("#betTeamRow")).toBeHidden();
  await expect(page.locator("#propPick option")).toHaveText(["ALLEN · Buffalo Bills", "EDWARDS · Minnesota Timberwolves"]);
  // The stats follow the picked player's sport.
  await page.locator("#propPick").selectOption("nba:4594268");
  await expect(page.locator("#propStat option").first()).toHaveText("Points");
  await page.locator("#propStat").selectOption("pra");
  await page.locator("#propSide").selectOption("under");
  await page.locator("#betLine").fill("40.5");
  await page.locator("#betAdd").click();
  await expectSet(request, { prop: "0,nba,4594268,16,EDWARDS,pra,under,40.5" });
  await expect(page.locator("#toast")).toHaveText("Added EDWARDS U 40.5 PTS+REB+AST");
  await page.locator("#propPick").selectOption("nfl:3918298");
  await expect(page.locator("#propStat option").first()).toHaveText("Passing yards");
  await page.locator("#propStat").selectOption("td");
  await page.locator("#betAdd").click();
  await expectSet(request, { prop: "0,nfl,3918298,2,ALLEN,td,yes," });
  // Off again: the team's roster.
  await favs.click();
  await expect(page.locator("#betTeamRow")).toBeVisible();
  await expect(page.locator("#propPick option")).toHaveCount(0);
});

test("a favorite player no longer on their saved team's roster takes no prop", async ({ page, request }) => {
  await reset(request, { players: [ALLEN] });
  const traded = { ...BILLS_ROSTER, athletes: BILLS_ROSTER.athletes.map((g) => ({ ...g, items: g.items.filter((a) => a.id !== "3918298") })) };
  let roster = traded;
  await page.route(BILLS_URL, (route) => route.fulfill({ json: roster }));
  await page.goto("/");
  await openBets(page);
  await page.locator("#betType").selectOption("prop");
  await page.locator("#propFavs").click();
  await page.locator("#propPick").selectOption("nfl:3918298");
  await page.locator("#propStat").selectOption("passyds");
  await page.locator("#propSide").selectOption("over");
  await page.locator("#betLine").fill("250.5");
  await page.locator("#betAdd").click();
  await expect(page.locator("#betMsg")).toHaveText(
    "ALLEN isn't on the Buffalo Bills roster at ESPN now. Turn off Favorite players and pick their new team.");
  await sleep(300);
  expect((await sets(request)).filter((q) => q.prop)).toEqual([]);
  // Back on the roster, on a fresh page
  roster = BILLS_ROSTER;
  await page.reload();
  await openBets(page);
  await page.locator("#betType").selectOption("prop");
  await page.locator("#propFavs").click();
  await page.locator("#propPick").selectOption("nfl:3918298");
  await page.locator("#propStat").selectOption("passyds");
  await page.locator("#propSide").selectOption("over");
  await page.locator("#betLine").fill("250.5");
  await page.locator("#betAdd").click();
  await expectSet(request, { prop: "0,nfl,3918298,2,ALLEN,passyds,over,250.5" });
  await expect(page.locator("#betMsg")).toBeHidden();
});

test("the Favorite players button waits for a favorite player", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await openBets(page);
  await page.locator("#betType").selectOption("prop");
  await expect(page.locator("#propFavs")).toBeDisabled();
  await expect(page.locator("#propPickHint")).toHaveText("From the team's roster");
});

test("the Bets card says what's wrong with a prop before posting it", async ({ page, request }) => {
  await reset(request);
  await page.route(BILLS_URL, (route) => route.fulfill({ json: BILLS_ROSTER }));
  await page.goto("/");
  await openBets(page);
  const msg = page.locator("#betMsg");
  // A minor league team has no players.
  await page.locator("#betTeam").click();
  await page.locator("#q").fill("triple-a durham");
  await page.locator("#tiles .tile", { hasText: "Durham Bulls" }).click();
  await page.locator("#betType").selectOption("prop");
  await expect(msg).toHaveText("Minor league teams have no player props. Pick another team, or tap Favorite players.");
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("Minor league teams have no player props. Pick another team, or tap Favorite players.");
  await pickPropTeam(page, "Buffalo Bills");
  await expect(msg).toBeHidden();
  await page.locator("#propPick").selectOption("nfl:3918298");
  await page.locator("#propSide").selectOption("over");
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("Type the line, like 24.5.");
  await expect(page.locator("#betLine")).toBeFocused();
  for (const [line, says] of [["-10.5", "A prop's line has no + or -. Type it like 24.5."],
    ["250.25", "Lines go in whole or half numbers, like 6 or 6.5."], ["lots", "That isn't a number. Type it like 24.5."],
    ["0", "A line is more than 0."], ["1000", "The panel takes lines up to 999.5."]]) {
    await page.locator("#betLine").fill(line);
    await page.locator("#betAdd").click();
    await expect(msg).toHaveText(says);
  }
  expect((await sets(request)).filter((q) => q.prop)).toEqual([]);
  // A comma decimal, as comma-locale phones type it
  await page.locator("#betLine").fill("250,5");
  await page.locator("#betAdd").click();
  await expectSet(request, { prop: "0,nfl,3918298,2,ALLEN,passyds,over,250.5" });
  await page.locator("#betLine").fill("250.5");
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("You have that prop already.");
});

test("a new prop's pick is N+, with its own hint, whole numbers only", async ({ page, request }) => {
  await reset(request);
  await page.route(BILLS_URL, (route) => route.fulfill({ json: BILLS_ROSTER }));
  await page.goto("/");
  await openBets(page);
  await page.locator("#betType").selectOption("prop");
  await pickPropTeam(page, "Buffalo Bills");
  await page.locator("#propPick").selectOption("nfl:4379399");
  await page.locator("#propStat").selectOption("rushyds");
  // Sportsbooks list props as N+, so it comes first.
  await expect(page.locator("#propSide option")).toHaveText(["N+ (at least)", "Over", "Under"]);
  await expect(page.locator("#propSide")).toHaveValue("plus");
  await expect(page.locator("#betLineHint")).toHaveText("The number in the bet, like 3 for 3+");
  await expect(page.locator("#betLine")).toHaveAttribute("placeholder", "3");
  await page.locator("#propSide").selectOption("over");
  await expect(page.locator("#betLineHint")).toHaveText("The sportsbook's line for the stat, like 24.5. A whole number can push");
  await expect(page.locator("#betLine")).toHaveAttribute("placeholder", "24.5");
  await page.locator("#propSide").selectOption("plus");
  await expect(page.locator("#betLineHint")).toHaveText("The number in the bet, like 3 for 3+");
  const msg = page.locator("#betMsg");
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("Type the number in the bet, like 3 for 3+.");
  for (const [line, says] of [
    ["2.5", "N+ takes a whole number, like 3 for 3+. For a line like 2.5, pick Over or Under."],
    ["2,5", "N+ takes a whole number, like 3 for 3+. For a line like 2.5, pick Over or Under."],
    ["0", "N+ starts at 1, like 1 for 1+."], ["-3", "A prop's line has no + or -. Type it like 3."],
    ["lots", "That isn't a number. Type it like 3."], ["1000", "The panel takes up to 999+."]]) {
    await page.locator("#betLine").fill(line);
    await page.locator("#betAdd").click();
    await expect(msg).toHaveText(says);
  }
  await sleep(300);
  expect((await sets(request)).filter((q) => q.prop)).toEqual([]);
  await page.locator("#betLine").fill("75");
  await page.locator("#betAdd").click();
  await expectSet(request, { prop: "0,nfl,4379399,2,COOK,rushyds,plus,75" });
  await expect(page.locator("#toast")).toHaveText("Added COOK 75+ RUSH YDS");
  await expect(page.locator("#betList .proprow label")).toContainText("COOK 75+ RUSH YDS");
  await expect(msg).toBeHidden();
  // Typed as the sportsbook writes it
  await page.locator("#propStat").selectOption("rec");
  await page.locator("#betLine").fill("3+");
  await page.locator("#betAdd").click();
  await expectSet(request, { prop: "0,nfl,4379399,2,COOK,rec,plus,3" });
  await expect(page.locator("#toast")).toHaveText("Added COOK 3+ REC");
  const props = (await deviceState(request)).props;
  expect(props.map((p) => [p.side, p.half, p.text])).toEqual([["plus", 150, "COOK 75+ RUSH YDS"], ["plus", 6, "COOK 3+ REC"]]);
  // Over 74.5 is another bet than 75+.
  await page.locator("#propStat").selectOption("rushyds");
  await page.locator("#betLine").fill("75");
  await page.locator("#betAdd").click();
  await expect(msg).toHaveText("You have that prop already.");
  await page.locator("#propSide").selectOption("over");
  await page.locator("#betLine").fill("74.5");
  await page.locator("#betAdd").click();
  await expectSet(request, { prop: "0,nfl,4379399,2,COOK,rushyds,over,74.5" });
  // A yes prop still has no pick.
  await page.locator("#propStat").selectOption("td");
  await expect(page.locator("#propSideRow")).toBeHidden();
});

test("an N+ prop on the board's game shows its number and whether it's hit", async ({ page, request }) => {
  const live = { slot: 1, l: "nba", id: 4432174, team: 17, name: "THOMAS", stat: "threes", side: "plus", half: 6,
    text: "THOMAS 3+ 3PM", st: "hit", v: 6, ev: "401810001", kick: 1792531500, oa: "BOS" };
  const done = { slot: 2, l: "nba", id: 4432174, team: 17, name: "THOMAS", stat: "pts", side: "plus", half: 50,
    text: "THOMAS 25+ PTS", st: "lost", v: 48, ev: "401810000", kick: 1791926700, oa: "NYK" };
  await reset(request, { game: { s: "IN", l: "nba", ta: "BKN", ti: 17, ts: 80, oa: "BOS", oi: 2, os: 77, id: "401810001" },
    props: [live, done] });
  await page.goto("/");
  await openBets(page);
  await expect(page.locator("#betline .bet")).toHaveText(["THOMAS 3+ 3PM 3 HIT"]);
  await expect(page.locator("#betline .bet")).toHaveClass(/good/);
  await expect(page.locator("#betList .proprow label")).toContainText(["THOMAS 3+ 3PM", "THOMAS 25+ PTS"]);
  await expect(page.locator("#betList .proprow small")).toHaveText(["BKN vs BOS · 3 so far", "BKN vs NYK · Final, 24"]);
  await expect(page.locator("#betList .proprow .bet")).toHaveText(["HIT", "LOST"]);
});

test("the Bets card says when ESPN's roster can't be read for a prop", async ({ page, request }) => {
  await reset(request);
  await page.route(BILLS_URL, (route) => route.fulfill({ status: 500, body: "" }));
  await page.goto("/");
  await openBets(page);
  await page.locator("#betType").selectOption("prop");
  await pickPropTeam(page, "Buffalo Bills");
  await expect(page.locator("#betMsg")).toHaveText(
    "Couldn't read the Buffalo Bills roster from ESPN. Check this device's internet connection and try again.");
  await page.locator("#betAdd").click();
  await expect(page.locator("#betMsg")).toHaveText("Pick the player first.");
});

test("a prop on the board's game shows its number and whether it's on track", async ({ page, request }) => {
  const prop = { slot: 1, l: "nfl", id: 2577417, team: 6, name: "PRESCOTT", stat: "passyds", side: "over", half: 501,
    text: "PRESCOTT O 250.5 PASS YDS", st: "on_track", v: 374, ev: "401772001", kick: 1792531500, oa: "PHI" };
  const done = { slot: 2, l: "nfl", id: 2577417, team: 6, name: "PRESCOTT", stat: "td", side: "yes", half: 0,
    text: "PRESCOTT ANY TD", st: "won", v: 2, ev: "401772000", kick: 1791926700, oa: "NYG" };
  await reset(request, { game: { s: "IN", l: "nfl", ta: "DAL", ti: 6, ts: 14, oa: "PHI", oi: 21, os: 10, id: "401772001" },
    props: [prop, done] });
  await page.goto("/");
  await openBets(page);
  await expect(page.locator("#betline .bet")).toHaveText(["PRESCOTT O 250.5 PASS YDS 187 ON TRACK"]);
  await expect(page.locator("#betline .bet")).toHaveClass(/good/);
  await expect(page.locator("#betList .proprow small")).toHaveText(["DAL vs PHI · 187 so far", "DAL vs NYG · Final"]);
  await expect(page.locator("#betList .proprow .bet")).toHaveText(["ON TRACK", "WON"]);
  await expect(page.locator("#betSum")).toHaveText("2 props");
});

// Folded letters, and teammates sharing a last name and initial
const NAMES_ROSTER = {
  athletes: [
    { id: "203669", firstName: "Martin", lastName: "\u00d8degaard", displayName: "Martin \u00d8degaard", jersey: "8" },
    { id: "5001", firstName: "Ceadach", lastName: "O\u2019Neill", displayName: "Ceadach O\u2019Neill" },
    { id: "5002", firstName: "Rasmus", lastName: "H\u00f8jlund", displayName: "Rasmus H\u00f8jlund" },
    { id: "5003", firstName: "Jeremiah", lastName: "Smith", displayName: "Jeremiah Smith" },
    { id: "5004", firstName: "James", lastName: "Smith", displayName: "James Smith" },
    { id: "5005", firstName: "Elias", lastName: "Pettersson", displayName: "Elias Pettersson" },
    { id: "5006", firstName: "Elias", lastName: "Pettersson", displayName: "Elias N. Pettersson" },
  ],
};

test("the Favorite players card folds letters as the panel does and tells teammates apart", async ({ page, request }) => {
  await reset(request);
  await page.route("https://site.api.espn.com/apis/site/v2/sports/soccer/eng.1/teams/359/roster", (route) => route.fulfill({ json: NAMES_ROSTER }));
  await page.goto("/");
  await pickPlayerTeam(page, "Arsenal");
  const add = async (id, name) => {
    await page.locator("#playerPick").selectOption(id);
    await page.locator("#playerAdd").click();
    await expectSet(request, { player: "epl," + id + ",359," + name });
  };
  await add("203669", "ODEGAARD");
  await add("5001", "O'NEILL");
  await add("5002", "HOJLUND");
  await add("5003", "JE. SMITH");
  await add("5004", "JA. SMITH");
  // Same first name too: nothing tells them apart
  await add("5005", "E. PETTERS");
  await expect(page.locator("#playerList .playerrow label")).toHaveCount(6);
});

test("the board shows the favorite players' stat lines on its game", async ({ page, request }) => {
  await reset(request);
  const g = (await deviceState(request)).game;
  await reset(request, {
    game: { ...g, ...LIVE, pl: ["PRESCOTT 18/24, 211 YDS, 1 TD", "LAMB 6 REC, 88 YDS"] },
    players: [{ l: "nfl", id: 3059915, team: 6, name: "PRESCOTT" }, { l: "nfl", id: 4241389, team: 6, name: "LAMB" }],
    status: "DAL 14 PHI 10 | 8:12 2nd | PRESCOTT 18/24, 211 YDS, 1 TD | LAMB 6 REC, 88 YDS",
  });
  await page.goto("/");
  await expect(page.locator("#playerline .bet")).toHaveText(["PRESCOTT 18/24, 211 YDS, 1 TD", "LAMB 6 REC, 88 YDS"]);
  await expect(page.locator("#ticker")).toContainText("LAMB 6 REC, 88 YDS");
  // No line while ESPN names none of them.
  await reset(request, { game: { ...g, ...LIVE }, players: [ALLEN] });
  await page.reload();
  await expect(page.locator("#gstate")).toHaveText("LIVE");
  await expect(page.locator("#playerline")).toBeHidden();
});

test("firmware without favorite players has no card and no switch for them", async ({ page, request }) => {
  await reset(request, { players: null, playermax: null, team: {}, favs: [{}, {}, {}, {}] });
  await page.goto("/");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await expect(page.getByRole("switch", { name: "Hockey: Goal", exact: true })).toBeVisible();
  await expect(page.locator("#playerCard")).toBeHidden();
  await expect(page.locator("#playerline")).toBeHidden();
  await expect(page.getByRole("switch", { name: "Favorite players: Scores", exact: true })).toBeHidden();
});

// Without the expand hook, as an owner sees it
test.describe("cards that fold", () => {
  test.use({ expand: false });
  const card = (page, id) => page.locator("#" + id);
  const isOpen = (page, id) => card(page, id).evaluate((d) => d.open);
  const FOLDED = ["tickerCard", "celebCard", "remoteCard", "setupCard", "deviceCard"];

  test("Quick settings sits under the board with power, brightness and the idle display, and the mode under it", async ({ page, request }) => {
    await reset(request);
    await page.goto("/");
    const quick = page.locator("#quick");
    await expect(quick.getByRole("switch", { name: "Panel on" })).toBeChecked();
    await expect(quick.getByRole("slider", { name: "Brightness", exact: true })).toHaveValue("128");
    await expect(quick.getByRole("combobox", { name: /^Idle display/ })).toHaveValue("0");
    // My team can't follow; one row has no second area
    await expect(quick.getByRole("switch", { name: "Follow this game" })).toBeHidden();
    await expect(page.locator("#splitCtls")).toBeHidden();
    const order = await page.evaluate(() => ["#board", "#quick", "#modes", "#teambar", ".grid"]
      .map((sel) => document.querySelector(sel).getBoundingClientRect().top));
    expect(order).toEqual([...order].sort((a, b) => a - b));
    expect(await page.evaluate(() => document.querySelector("#quick").nextElementSibling.id)).toBe("modes");
    // Power and brightness work from there, as Home Assistant's entities.
    const off = page.waitForRequest((r) => r.method() === "POST" && r.url().endsWith("/switch/Power/turn_off"));
    await quick.getByRole("switch", { name: "Panel on" }).click();
    await off;
    await quick.getByRole("combobox", { name: /^Idle display/ }).selectOption("1");
    await expectSet(request, { idle: "1" });

    // Live games can follow; a 2x2 has a second area
    const g = (await deviceState(request)).game;
    await reset(request, { mode: 5, panels: 2, rows: 2, game: { ...g, ...LIVE } });
    await page.reload();
    await expect(quick.getByRole("switch", { name: "Follow this game" })).toBeVisible();
    await expect(quick.locator("#splitTitle")).toHaveText("Bottom half");
    await quick.getByRole("combobox", { name: /^Shows/ }).selectOption("3");
    await expectSet(request, { split: "3" });
    await quick.getByRole("switch", { name: "Follow this game" }).click();
    await expectSet(request, { follow: "1" });
    // Size settings stay in the Panel card, open by default
    await expect(card(page, "panelCard").getByRole("combobox", { name: "Clock size", exact: true })).toBeVisible();
  });

  test("the advanced cards start folded, Panel open, and Favorites, Favorite players and Bets open only when they hold anything", async ({ page, request }) => {
    await reset(request);
    await page.goto("/");
    await expect(page.locator("#favCtls .ctl.fav")).toHaveCount(3);
    for (const id of FOLDED) expect(await isOpen(page, id), id).toBe(false);
    await expect(page.getByRole("switch", { name: "Down and distance" })).toBeHidden();
    await expect(page.locator("#dangerActions button", { hasText: "Reboot" })).toBeHidden();
    await expect(page.locator("#panels")).toBeHidden();
    // What a folded card holds shows beside its name.
    await expect(card(page, "deviceCard").locator("summary")).toContainText("Updates, Wi-Fi, diagnostics");
    expect(await isOpen(page, "panelCard")).toBe(true);
    await expect(page.getByRole("slider", { name: "Ticker speed" })).toBeVisible();
    // Three favorites: open. No players or bets: folded.
    await expect.poll(() => isOpen(page, "favCard")).toBe(true);
    await expect(page.locator("#favSum")).toHaveText("3 of 16");
    expect(await isOpen(page, "playerCard")).toBe(false);
    expect(await isOpen(page, "betCard")).toBe(false);
    await expect(page.locator("#betAdd")).toBeHidden();
    await expect(page.locator("#betSum")).toHaveText("");

    // Tapping the name opens a card; again folds it
    await card(page, "tickerCard").locator("summary").click();
    await expect(page.getByRole("switch", { name: "Down and distance" })).toBeVisible();
    await card(page, "tickerCard").locator("summary").click();
    await expect(page.getByRole("switch", { name: "Down and distance" })).toBeHidden();
    // From the keyboard too.
    await card(page, "deviceCard").locator("summary").focus();
    await page.keyboard.press("Enter");
    await expect(page.locator("#dangerActions button", { hasText: "Reboot" })).toBeVisible();

    // No favorites: folded. A bet and a player: open.
    await reset(request, {
      favs: [{}, {}, {}, {}],
      bets: [{ slot: 1, l: "nfl", id: 6, abbr: "DAL", type: "spread", half: -7, text: "DAL -3.5" }],
      players: [{ l: "nfl", id: 3059915, team: 6, name: "PRESCOTT" }],
    });
    await page.evaluate(() => localStorage.removeItem("gd.cards"));
    await page.reload();
    await expect(page.locator("#betList .betrow")).toHaveCount(1);
    await expect.poll(() => isOpen(page, "betCard")).toBe(true);
    await expect(page.locator("#betSum")).toHaveText("1 of 8");
    expect(await isOpen(page, "playerCard")).toBe(true);
    await expect(page.locator("#playerSum")).toHaveText("1 of 16");
    expect(await isOpen(page, "favCard")).toBe(false);
    // Folding a card posts nothing to the panel.
    expect(await sets(request)).toEqual([]);
  });

  test("each card stays as the viewer left it in this browser, and a card filled later stays as it is", async ({ page, request }) => {
    await reset(request);
    await page.goto("/");
    await expect.poll(() => isOpen(page, "favCard")).toBe(true);
    await card(page, "setupCard").locator("summary").click();
    await card(page, "panelCard").locator("summary").click();
    await card(page, "favCard").locator("summary").click();
    expect(await page.evaluate(() => JSON.parse(localStorage.getItem("gd.cards"))))
      .toEqual({ setupCard: true, panelCard: false, favCard: false });
    await page.reload();
    await expect(page.locator("#favCtls .ctl.fav")).toHaveCount(3);
    await expect(page.locator("#panels")).toBeVisible();
    expect(await isOpen(page, "setupCard")).toBe(true);
    expect(await isOpen(page, "panelCard")).toBe(false);
    // Favorites stays folded, as the viewer left it
    await sleep(500);
    expect(await isOpen(page, "favCard")).toBe(false);
    expect(await isOpen(page, "tickerCard")).toBe(false);

    // A bet added later leaves Bets folded
    await page.evaluate(() => localStorage.clear());
    await page.clock.install();
    await page.reload();
    await expect.poll(() => isOpen(page, "favCard")).toBe(true);
    expect(await isOpen(page, "betCard")).toBe(false);
    await reset(request, { bets: [{ slot: 1, l: "nfl", id: 6, abbr: "DAL", type: "spread", half: -7, text: "DAL -3.5" }] });
    await page.clock.fastForward(16000);
    await expect(page.locator("#betSum")).toHaveText("1 of 8");
    expect(await isOpen(page, "betCard")).toBe(false);
  });

  test("with no storage the page works and each card starts the default way", async ({ page, request }) => {
    await page.addInitScript(() => {
      Object.defineProperty(window, "localStorage", { get() { throw new Error("blocked"); } });
    });
    await reset(request);
    await page.goto("/");
    await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
    await expect.poll(() => isOpen(page, "favCard")).toBe(true);
    for (const id of FOLDED) expect(await isOpen(page, id), id).toBe(false);
    await card(page, "tickerCard").locator("summary").click();
    await expect(page.getByRole("switch", { name: "Down and distance" })).toBeVisible();
    await page.reload();
    await expect.poll(() => isOpen(page, "favCard")).toBe(true);
    expect(await isOpen(page, "tickerCard")).toBe(false);
  });

  test("an update on offer opens Device, and a folded Device says an update, one that didn't take or a weak signal beside its name", async ({ page, request }) => {
    await page.setViewportSize({ width: 375, height: 800 });
    await reset(request, { autoupd: false, beta: true });
    const fw = { id: "update/Firmware", domain: "update", name: "Firmware", state: "UPDATE AVAILABLE", summary: "", release_url: "" };
    let entity = { ...fw, value: "2026.11.0-beta.812", current_version: "2026.10.2" };
    await page.route("**/update/Firmware*", (route) => route.fulfill({ json: entity }));
    const peek = card(page, "deviceCard").locator("summary .peek");
    const wide = () => page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth);
    await page.goto("/");
    // The card opens by itself, with Install in sight.
    await expect(page.locator("#fwInstall")).toBeVisible();
    expect(await isOpen(page, "deviceCard")).toBe(true);
    // Viewer-folded: the peek says Update available, stays folded
    await card(page, "deviceCard").locator("summary").click();
    await expect(page.locator("#fwInstall")).toBeHidden();
    await expect(peek).toBeVisible();
    await expect(peek).toHaveText("Update available: v2026.11.0-beta.812");
    await expect(peek).toHaveClass(/\balert\b/);
    expect(await wide()).toBeLessThanOrEqual(0);
    await page.reload();
    await expect(peek).toHaveText("Update available: v2026.11.0-beta.812");
    await sleep(500);
    expect(await isOpen(page, "deviceCard")).toBe(false);
    await expect(peek).toBeVisible();

    // A failed update opens it too, and says so
    await page.evaluate(() => localStorage.clear());
    entity = { ...fw, value: "2026.10.3", current_version: "2026.10.2" };
    await reset(request, { update_failed: "2026.10.3" });
    await page.reload();
    await expect(page.locator("#fwText")).toHaveText("The update to v2026.10.3 didn't take and the panel went back to v2026.10.2");
    await expect(page.locator("#fwInstall")).toBeVisible();
    await card(page, "deviceCard").locator("summary").click();
    await expect(peek).toHaveText("Update didn't take");
    await expect(peek).toBeVisible();

    // An older offer isn't an update: Device stays folded
    await page.evaluate(() => localStorage.clear());
    entity = { ...fw, value: "2026.10.2", current_version: "2026.11.0-beta.812" };
    await reset(request);
    await page.reload();
    await expect(page.locator("#fwText")).toHaveText("You're ahead of the latest release, v2026.11.0-beta.812");
    await sleep(500);
    expect(await isOpen(page, "deviceCard")).toBe(false);
    await expect(peek).toHaveText("Updates, Wi-Fi, diagnostics");
    await expect(peek).not.toHaveClass(/\balert\b/);

    // Weak signal shows in the peek; the card stays folded
    entity = { ...fw, state: "NO UPDATE", value: "2026.10.2", current_version: "2026.10.2" };
    await reset(request, { wifi: { rssi: -81, step: 300, hist: [-80, -81], weak: true, drops: 0, day: 0, causes: {} } });
    await page.reload();
    await expect(page.locator("#fwText")).toHaveText("You're up to date, v2026.10.2");
    await expect(peek).toHaveText("Weak signal");
    await expect(peek).toBeVisible();
    expect(await isOpen(page, "deviceCard")).toBe(false);
    // None of it is posted to the panel.
    expect(await sets(request)).toEqual([]);
  });

  test("the restart and reset buttons are together at the bottom of the Device card", async ({ page, request }) => {
    await reset(request);
    await page.goto("/");
    await card(page, "deviceCard").locator("summary").click();
    await expect(page.locator("#dangerActions button")).toHaveText(["Reboot", "Reset Wi-Fi", "Factory reset"]);
    await expect(page.locator("#actions button")).toHaveText(["Refresh scores", "Check for updates"]);
    expect(await page.evaluate(() => document.querySelector("#deviceCard").lastElementChild.id)).toBe("dangerActions");
  });

  test("nothing scrolls sideways on a 375 px phone, folded or with every card open", async ({ page, request }) => {
    await page.setViewportSize({ width: 375, height: 800 });
    const g = (await (await request.get("/gameday/state")).json()).game;
    for (const state of [{}, { mode: 5, panels: 2, rows: 2, split: 2, game: { ...g, ...LIVE },
      bets: [{ slot: 1, l: "nfl", id: 6, abbr: "DAL", type: "spread", half: -7, text: "DAL -3.5" }] }]) {
      await reset(request, state);
      await page.goto("/");
      await expect(page.locator("#hostname")).not.toBeEmpty();
      const wide = () => page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth);
      expect(await wide()).toBeLessThanOrEqual(0);
      const shut = await page.locator("details.card:not([hidden]):not([open])").evaluateAll((ds) => ds.map((d) => d.id));
      expect(shut.length).toBeGreaterThan(3);
      for (const id of shut) await page.locator("#" + id + " > summary").click();
      expect(await page.locator("details.card:not([hidden]):not([open])").count()).toBe(0);
      expect(await wide()).toBeLessThanOrEqual(0);
      await page.evaluate(() => localStorage.clear());
    }
  });
});

// Weather (app_weather.h): the Flight Tracker's home, its own ticker switch.
// Weather's firmware has the Flight Tracker, the home's keeper.
const WX_DISPLAYS = [
  { id: 0, key: "gameday", name: "Scoreboard", split: 5 },
  { id: 3, key: "flights", name: "Flight Tracker", split: 8 },
  { id: 4, key: "weather", name: "Weather", split: 9 },
];

test("the Weather card finds a home, shares it and turns warnings in the ticker on", async ({ page, request }) => {
  await reset(request, {});
  await page.goto("/");
  await expect(page.locator("#wxCard")).toBeHidden();
  await reset(request, { displays: WX_DISPLAYS });
  await page.route("https://geocoding-api.open-meteo.com/**", (route) => route.fulfill({ json: BROOKLYN }));
  await page.reload();
  await expect(page.locator("#wxCard")).toBeVisible();
  await expect(page.locator("#wxSum")).toHaveText("No home yet");
  await expect(page.locator("#wxNow")).toHaveText("Set a home location to see its weather.");
  await page.locator("#wxWhere").fill("Brooklyn");
  await page.locator("#wxFind").click();
  const picks = page.locator("#wxPicks button");
  await expect(picks).toHaveText(["Brooklyn, New York, United States", "Brooklyn, Iowa, United States"]);
  await picks.nth(1).click();
  await expectSet(request, { flyhome: "41.7336,-92.4455", flyplace: "Brooklyn, Iowa, United States" });
  await expect(page.locator("#wxHome")).toHaveText("Brooklyn, Iowa, United States (41.7336, -92.4455)");
  await expect(page.locator("#wxSum")).toHaveText("Brooklyn, Iowa, United States");
  // The Flight Tracker's card shows the same home
  await expect(page.locator("#flightSum")).toHaveText("Brooklyn, Iowa, United States");
  await expect(page.locator("#wxNow")).toHaveText(
    "Looking up the weather. Choose Weather under Showing to put it on the panel.");
  const sw = page.getByRole("switch", { name: "Weather warnings in the ticker" });
  await expect(sw).toHaveAttribute("aria-checked", "false");
  await sw.click();
  await expectSet(request, { wxticker: "1" });
  await expect(sw).toHaveAttribute("aria-checked", "true");
  const st = await deviceState(request);
  expect(st.weather).toEqual({ ticker: 1, units: "imperial", home: "41.7336,-92.4455",
                               place: "Brooklyn, Iowa, United States" });
  expect(st.flights.home).toBe("41.7336,-92.4455");
  await page.getByRole("combobox", { name: "Showing" }).selectOption({ label: "Weather" });
  await expectSet(request, { display: "4" });
  await expect(page.locator("#wxNow")).toHaveText("Looking up the weather.");
  await page.locator("#wxClear").click();
  await expectSet(request, { flyhome: "none" });
  await expect(page.locator("#wxHomeRow")).toBeHidden();
});

test("the Weather card says what the panel has", async ({ page, request }) => {
  const home = { home: "38.9399,-119.9772", place: "South Lake Tahoe, California, United States" };
  await reset(request, { displays: WX_DISPLAYS, display: 4, flights: home,
                         weather: { status: "ok", temp: "31°F", sky: "Cloudy", source: "open-meteo", alerts: 1,
                                    alert: "Winter Storm Warning", aqi: 41 } });
  await page.goto("/");
  await expect(page.locator("#wxNow")).toHaveText(
    "31°F, Cloudy, from Open-Meteo. 1 alert: Winter Storm Warning. Air quality 41.");
  await expect(page.locator("#wxSum")).toHaveText("South Lake Tahoe, California, United States");
  await reset(request, { displays: WX_DISPLAYS, display: 4, flights: home, weather: { status: "failing" } });
  await page.reload();
  await expect(page.locator("#wxNow")).toHaveText("Can't reach the weather right now. The panel keeps trying.");
  await reset(request, { displays: WX_DISPLAYS, flights: home, weather: { status: "old", ticker: 1 } });
  await page.reload();
  await expect(page.locator("#wxNow")).toHaveText("Not reading the weather now: the panel reads it only while "
    + "Weather is on it. Choose Weather under Showing to put it on the panel.");
  await expect(page.getByRole("switch", { name: "Weather warnings in the ticker" })).toHaveAttribute("aria-checked", "true");
  // The second area's Shows offers it too
  await reset(request, { panels: 4, displays: WX_DISPLAYS, flights: home });
  await page.reload();
  await expect(page.locator("#split option").last()).toHaveText("Weather");
  await expect(page.locator("#fullHint")).toContainText("With Showing on Flight Tracker or Weather, it fills the whole row");
  await page.getByRole("combobox", { name: /^Shows/ }).selectOption({ label: "Weather" });
  await expectSet(request, { split: "9" });
  await expect(page.locator("#splitNow")).toHaveText("Showing Weather.");
});

// ---- Map landmarks: the project site's files, from the browser -------------
const LAND_FS = require("fs");
const LAND_PATH = require("path");
const REPO = LAND_PATH.join(__dirname, "..", "..");
const SITE = /const SITE_URL = "([^"]+)"/.exec(LAND_FS.readFileSync(LAND_PATH.join(REPO, "firmware/web/app.js"), "utf8"))[1];
const LAND_URL = SITE + "/land/1/";
// A square as scripts/build_landmarks.py writes it
const tileBytes = ({ lat0, lon0, places = [], lines = [] }) => {
  const b = [];
  const u16 = (v) => b.push(v & 255, (v >> 8) & 255);
  const uv = (v) => { for (; v > 127; v >>>= 7) b.push((v & 127) | 128); b.push(v); };
  const g = (lat, lon) => {
    const x = Math.round((lon - lon0) * 4000), y = Math.round((lat - lat0) * 4000);
    if (x < 0 || x > 16000 || y < 0 || y > 16000) throw new Error(`${lat},${lon} is not in ${lat0}_${lon0}`);
    return [x, y];
  };
  b.push(71, 84, 1, 0);
  u16(lat0);
  u16(lon0);
  b.push(4, 0);
  u16(places.length);
  u16(lines.length);
  u16(0);
  for (const p of places) {
    g(p.lat, p.lon).forEach(u16);
    b.push(p.cls, p.pop || 100, p.name.length, ...Buffer.from(p.name, "ascii"));
  }
  for (const l of lines) {
    const q = l.pts.map(([la, lo]) => g(la, lo));
    b.push(l.kind);
    uv(q.length);
    q[0].forEach(u16);
    for (let i = 1; i < q.length; i++)
      for (const k of [0, 1]) { const d = q[i][k] - q[i - 1][k]; uv(d < 0 ? -2 * d - 1 : 2 * d); }
  }
  return Buffer.from(b);
};
// index.json listing these squares, rows from 88 S
const landIndex = (names) => {
  const bits = Buffer.alloc(495);
  for (const n of names) {
    const [a, o] = n.split("_").map(Number);
    const i = (a + 88) / 4 * 90 + (o + 180) / 4;
    bits[i >> 3] |= 1 << (i & 7);
  }
  return { format: 1, grid: 4, built: "2026-11-16", sources: {}, credit: "test", tiles: bits.toString("base64") };
};
// The squares app.js's landTiles asks for
const squaresAround = (lat, lon) => {
  const a = Math.floor(lat / 4) * 4, o = Math.floor(lon / 4) * 4, far = Math.min(85, Math.max(Math.abs(a), Math.abs(a + 4)));
  const dy = 250 / 111.32, dx = 250 / (111.32 * Math.cos(far * Math.PI / 180)), out = [];
  for (let r = Math.floor(Math.max(-85, a - dy) / 4); r <= Math.floor(Math.min(85, a + 4 + dy) / 4); r++)
    for (let c = Math.floor(Math.max(-180, o - dx) / 4); c <= Math.floor(Math.min(179.9999, o + 4 + dx) / 4); c++)
      out.push(r * 4 + "_" + c * 4);
  return out;
};
// tiles: name to bytes, or a route answer
const serveLand = async (page, tiles, { index } = {}) => {
  const asked = [];
  await page.route(LAND_URL + "**", (route) => {
    const name = route.request().url().slice(LAND_URL.length);
    asked.push(name);
    if (name === "index.json") return route.fulfill({ json: index || landIndex(Object.keys(tiles)) });
    const t = tiles[name.replace(/\.bin$/, "")];
    if (typeof t === "function") return t(route);
    return t ? route.fulfill({ body: t, contentType: "application/octet-stream" }) : route.fulfill({ status: 404, body: "" });
  });
  return asked;
};
// The committed files, from disk
const serveRealLand = async (page) => {
  const asked = [];
  await page.route(LAND_URL + "**", (route) => {
    const name = route.request().url().slice(LAND_URL.length);
    asked.push(name);
    const file = LAND_PATH.join(REPO, "docs/site/land/1", name);
    if (!/^[\w.-]+$/.test(name) || !LAND_FS.existsSync(file)) return route.fulfill({ status: 404, body: "" });
    return route.fulfill({ body: LAND_FS.readFileSync(file) });
  });
  return asked;
};
// Invented towns and lines in the home's own square
const landAround = (lat, lon, { places = 6, ways = 3, points = 12 } = {}) => {
  const lat0 = Math.floor(lat / 4) * 4, lon0 = Math.floor(lon / 4) * 4;
  const t = { lat0, lon0, places: [], lines: [] };
  for (let i = 0; i < places; i++)
    t.places.push({ lat: lat + Math.sin(i * 1.7) * 0.4, lon: lon + Math.cos(i * 1.3) * 0.5, cls: i % 3 ? 2 : 4,
                    pop: 160 - i, name: "Town " + String.fromCharCode(65 + (i % 26)) + (i >= 26 ? i : "") });
  for (const kind of [0, 1, 2])
    for (let w = 0; w < ways; w++)
      t.lines.push({ kind, pts: Array.from({ length: points }, (_, k) =>
        [lat - 0.45 + (0.9 * k) / (points - 1), lon + (w - ways / 2) * 0.15 + (k % 2 ? 0.04 : -0.04)]) });
  return { [lat0 + "_" + lon0]: tileBytes(t) };
};
const landPosts = async (request) =>
  (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/landmarks");
// The set as landmarks.h reads it
const landRead = (buf) => {
  const v = new DataView(buf.buffer, buf.byteOffset, buf.byteLength);
  const h = { magic: String.fromCharCode(buf[0], buf[1]), lat: v.getInt16(4, true), lon: v.getInt16(6, true),
              np: v.getUint16(8, true), nl: v.getUint16(10, true), npt: v.getUint16(12, true), reach: v.getUint16(14, true),
              places: [], kinds: [] };
  for (let i = 0; i < h.np; i++) {
    const at = 16 + 20 * i;
    h.places.push({ dlat: v.getInt16(at, true), dlon: v.getInt16(at + 2, true), cls: buf[at + 4],
                    name: String.fromCharCode(...buf.slice(at + 6, at + 6 + buf[at + 5])) });
  }
  for (let i = 0; i < h.nl; i++) h.kinds.push(buf[16 + 20 * h.np + 2 * i]);
  return h;
};
// The panel's posts, their bodies kept
const keepBodies = async (page) => {
  const bodies = [];
  await page.route("**/gameday/landmarks", async (route) => {
    bodies.push(route.request().postDataBuffer());
    await route.continue();
  });
  return bodies;
};
const CREDIT = "Map landmarks from Natural Earth and GeoNames (CC BY 4.0)";

test("setting a home reads its squares from the project site once and hands the set to the panel", async ({ page, request, baseURL }) => {
  await reset(request, { displays: WX_DISPLAYS });
  await page.route("https://geocoding-api.open-meteo.com/**", (route) => route.fulfill({ json: BROOKLYN }));
  const tiles = { ...landAround(40.65, -73.95), "36_-76": tileBytes({ lat0: 36, lon0: -76 }), "44_-72": tileBytes({ lat0: 44, lon0: -72 }) };
  const asked = await serveLand(page, tiles);
  const away = [];
  page.on("request", (r) => {
    const u = r.url();
    // Team logos are images the page always shows
    const pageOwn = [baseURL, "https://geocoding-api.open-meteo.com/", "https://site.api.espn.com/", "https://a.espncdn.com/"];
    if (!pageOwn.some((h) => u.startsWith(h))) away.push(u);
  });
  const bodies = await keepBodies(page);
  await page.goto("/");
  await expect(page.locator("#flightMarks")).toBeHidden();
  await expect(page.locator("#wxMarks")).toBeHidden();
  await page.locator("#flightWhere").fill("Brooklyn");
  await page.locator("#flightFind").click();
  await page.locator("#flightPicks button").first().click();
  await expectSet(request, { flyhome: "40.6501,-73.9496", flyplace: "Brooklyn, New York, United States" });
  await expect.poll(() => landPosts(request)).toHaveLength(1);
  // The index, then each listed square near the rounded home
  expect(asked[0]).toBe("index.json");
  expect(asked.slice(1).sort()).toEqual(["36_-76.bin", "40_-76.bin", "44_-72.bin"]);
  for (const n of ["36_-76", "40_-76", "44_-72"]) expect(squaresAround(40.65, -73.95)).toContain(n);
  // Only squares leave the browser, never the home
  expect(away.length).toBe(asked.length);
  for (const u of away) expect(u).toMatch(new RegExp("^" + LAND_URL.replace(/[.]/g, "\\.") + "(index\\.json|-?\\d+_-?\\d+\\.bin)$"));
  const [post] = await landPosts(request);
  expect(post.type).toBe("application/octet-stream");
  expect(post.n).toBeLessThanOrEqual(8192);
  const h = landRead(bodies[0]);
  expect([h.magic, h.lat, h.lon, h.np, h.reach]).toEqual(["GL", 4065, -7395, 6, 250]);
  expect(bodies[0][2]).toBe(2);
  expect(new Set(h.kinds)).toEqual(new Set([0, 1, 2]));
  const st = await deviceState(request);
  expect([st.landmarks, st.landmarks_n, st.landmarks_saved]).toEqual(["ok", 6, true]);
  for (const p of ["flight", "wx"]) {
    await expect(page.locator(`#${p}MarksSay`)).toHaveText("Map landmarks added: 6 towns and cities.");
    await expect(page.locator(`#${p}MarksGo`)).toBeHidden();
    await expect(page.locator(`#${p}Marks`)).toContainText(CREDIT);
    const links = page.locator(`#${p}Marks a`);
    await expect(links).toHaveCount(3);
    expect(await links.evaluateAll((as) => as.map((a) => [a.href, a.target, a.rel]))).toEqual([
      ["https://www.naturalearthdata.com/", "_blank", "noopener"],
      ["https://www.geonames.org/", "_blank", "noopener"],
      ["https://creativecommons.org/licenses/by/4.0/", "_blank", "noopener"]]);
  }
  // The same home, and state polls, read nothing more
  const n = asked.length;
  await page.waitForResponse((r) => r.url().includes("/gameday/state"));
  await page.locator("#wxWhere").fill("40.6501, -73.9496");
  await page.locator("#wxFind").click();
  await sleep(1500);
  expect(asked).toHaveLength(n);
  await page.reload();
  await expect(page.locator("#wxMarksSay")).toHaveText("Map landmarks: 6 towns and cities.");
  await expect(page.locator("#wxMarksGo")).toBeHidden();
  await sleep(1000);
  expect(asked).toHaveLength(n);
  await page.locator("#wxClear").click();
  await expectSet(request, { flyhome: "none" });
  await expect(page.locator("#wxMarks")).toBeHidden();
  await expect(page.locator("#flightMarks")).toBeHidden();
});

test("typed coordinates read the squares around the rounded home", async ({ page, request }) => {
  await reset(request, { displays: FLIGHT_DISPLAYS });
  const asked = await serveLand(page, landAround(38.05, -84.73));
  const bodies = await keepBodies(page);
  await page.goto("/");
  await page.locator("#flightWhere").fill("38.0512, -84.7349");
  await page.locator("#flightFind").click();
  await expect.poll(() => landPosts(request)).toHaveLength(1);
  expect(asked).toEqual(["index.json", "36_-88.bin"]);
  const h = landRead(bodies[0]);
  expect([h.lat, h.lon]).toEqual([3805, -8473]);
  await expect(page.locator("#flightMarksSay")).toHaveText("Map landmarks added: 6 towns and cities.");
});

test("every home in a square asks for the same squares", async ({ page, request }) => {
  await reset(request, { displays: FLIGHT_DISPLAYS });
  const names = squaresAround(38.05, -84.73);
  expect(names).toHaveLength(9);
  const tiles = Object.fromEntries(names.map((n) => {
    const [a, o] = n.split("_").map(Number);
    return [n, tileBytes({ lat0: a, lon0: o })];
  }));
  const asked = await serveLand(page, tiles);
  await page.goto("/");
  const seen = [];
  for (const home of ["36.0100, -87.9900", "39.9900, -84.0100", "38.0512, -84.7349"]) {
    asked.length = 0;
    await page.locator("#flightWhere").fill(home);
    await page.locator("#flightFind").click();
    await expect.poll(() => asked.length).toBe(10);
    await expect(page.locator("#flightMarksSay")).toHaveText("There are no map landmarks for this area yet.");
    expect(asked).toHaveLength(10);
    seen.push(asked.slice().sort());
  }
  expect(seen[1]).toEqual(seen[0]);
  expect(seen[2]).toEqual(seen[0]);
  expect(seen[0]).toEqual(["index.json", ...names.map((n) => n + ".bin")].sort());
});

test("a square that won't load shows Try again, and Try again reads once more", async ({ page, request }) => {
  await reset(request, { displays: WX_DISPLAYS, flights: { home: "38.0512,-84.7349" } });
  const good = landAround(38.05, -84.73)["36_-88"];
  let how = "500";
  const asked = await serveLand(page, {
    "36_-88": (route) => (how === "ok" ? route.fulfill({ body: good })
      : how === "net" ? route.abort()
        : how === "magic" ? route.fulfill({ body: Buffer.concat([Buffer.from("GX"), good.subarray(2)]) })
          : route.fulfill({ status: Number(how), body: "" })),
  });
  await page.goto("/");
  // A home from before, without landmarks: nothing read until asked
  await expect(page.locator("#wxMarksSay")).toHaveText("The radar can show nearby towns, roads and borders.");
  await expect(page.locator("#flightMarksGo")).toHaveText("Add landmarks");
  await expect(page.locator("#wxMarks")).toContainText(CREDIT);
  await sleep(1000);
  expect(asked).toEqual([]);
  for (const [i, bad] of ["500", "net", "magic"].entries()) {
    how = bad;
    await page.locator(i ? "#wxMarksGo" : "#flightMarksGo").click();
    await expect(page.locator("#flightMarksSay")).toHaveText("Couldn't load map landmarks. The radar works without them.");
    await expect(page.locator("#wxMarksSay")).toHaveText("Couldn't load map landmarks. The radar works without them.");
    await expect(page.locator("#wxMarksGo")).toHaveText("Try again");
    expect(asked).toHaveLength(2 * (i + 1));
  }
  expect(await landPosts(request)).toHaveLength(0);
  how = "ok";
  await page.locator("#wxMarksGo").click();
  await expect.poll(() => landPosts(request)).toHaveLength(1);
  expect(asked).toHaveLength(8);
  await expect(page.locator("#flightMarksSay")).toHaveText("Map landmarks added: 6 towns and cities.");

  // No index: the same
  await reset(request, { displays: WX_DISPLAYS, flights: { home: "38.0512,-84.7349" } });
  await page.unroute(LAND_URL + "**");
  await page.route(LAND_URL + "**", (route) => route.fulfill({ status: 404, body: "" }));
  await page.reload();
  await page.locator("#wxMarksGo").click();
  await expect(page.locator("#wxMarksGo")).toHaveText("Try again");
  expect(await landPosts(request)).toHaveLength(0);
});

test("a home with no squares says there are no landmarks there yet", async ({ page, request }) => {
  await reset(request, { displays: WX_DISPLAYS, flights: { home: "30.0000,-140.0000" } });
  const asked = await serveLand(page, landAround(38.05, -84.73));
  await page.goto("/");
  await page.locator("#wxMarksGo").click();
  for (const p of ["flight", "wx"]) {
    await expect(page.locator(`#${p}MarksSay`)).toHaveText("There are no map landmarks for this area yet.");
    await expect(page.locator(`#${p}MarksGo`)).toBeHidden();
  }
  expect(asked).toEqual(["index.json"]);
  expect(await landPosts(request)).toHaveLength(0);
  // Squares with nothing in reach: the same
  await reset(request, { displays: WX_DISPLAYS, flights: { home: "38.0512,-84.7349" } });
  await page.unroute(LAND_URL + "**");
  await serveLand(page, { "36_-88": tileBytes({ lat0: 36, lon0: -88, places: [{ lat: 36.1, lon: -87.9, cls: 1, name: "Far" }] }) });
  await page.reload();
  await page.locator("#wxMarksGo").click();
  await expect(page.locator("#wxMarksSay")).toHaveText("There are no map landmarks for this area yet.");
  expect(await landPosts(request)).toHaveLength(0);
});

test("the set joins lines across squares, keeps the panel's caps, cleans names and drops what is out of reach", async ({ page, request }) => {
  // A home near the corner of four squares
  await reset(request, { displays: FLIGHT_DISPLAYS, flights: { home: "44.1000,4.1000" }, land_set: { lat: 100, lon: 100 } });
  const kmLon = 111.32 * Math.cos(44.1 * Math.PI / 180);
  const P = (lat, lon, cls, name, pop) => ({ lat, lon, cls, name, pop });
  const ne = { lat0: 44, lon0: 4, lines: [], places: [
    P(44.15, 4.15, 4, "Saint-Genevieve", 150), P(44.2, 4.3, 2, "Mount Pleasant"), P(44.25, 4.2, 2, "Fort Collins"),
    P(44.3, 4.35, 4, "Tokyo", 145), P(44.35, 4.1, 2, "North Platte"), P(44.4, 4.4, 2, "Coeur d'Alene"),
    P(47.5, 7.9, 4, "Faraway", 160), P(44.2, 4.1, 1, "Nearby"), P(44.6, 4.1, 1, "Outer"),
    P(44.151, 4.151, 2, "Saint-Genevieve"), P(44.45, 4.45, 3, "Colorado Springs", 140),
    P(44.5, 4.2, 2, "West Palm Beach Gardens"), P(44.55, 4.3, 2, "Llanfairpwllgwyngyll"), P(44.6, 4.6, 2, "Key West"),
    P(44.12, 4.62, 2, "Southend-on-Sea"), P(44.14, 4.64, 2, "Kingston upon Hull"), P(44.16, 4.66, 2, "Castle Pines North"),
    P(44.18, 4.68, 2, "North Miami Beach")] };
  // One road through four squares, cut at their edges
  const sw = { lat0: 40, lon0: 0, places: [], lines: [{ kind: 2, pts: [[43.9, 3.95], [44, 3.95]] }] };
  const nw = { lat0: 44, lon0: 0, places: [], lines: [{ kind: 2, pts: [[44, 3.95], [44.05, 3.95], [44.05, 4]] }] };
  ne.lines.push({ kind: 2, pts: [[44.05, 4], [44.05, 4.1], [44, 4.1]] });
  const se = { lat0: 40, lon0: 4, places: [], lines: [{ kind: 2, pts: [[44, 4.1], [43.9, 4.1]] }] };
  // A dual carriageway: two roads 100 m apart
  for (const off of [0, 0.1])
    ne.lines.push({ kind: 2, pts: Array.from({ length: 30 }, (_, k) => [44.2 + k * 0.01 + (k % 3) * 0.002, 4.5 + off / kmLon]) });
  const tiles = {};
  for (const t of [sw, nw, ne, se]) tiles[t.lat0 + "_" + t.lon0] = tileBytes(t);
  const asked = await serveLand(page, tiles);
  const bodies = await keepBodies(page);
  await page.goto("/");
  await expect(page.locator("#flightMarksGo")).toHaveText("Add landmarks");
  await page.locator("#flightMarksGo").click();
  await expect.poll(() => landPosts(request)).toHaveLength(1);
  expect(asked.slice(1).sort()).toEqual(["40_0.bin", "40_4.bin", "44_0.bin", "44_4.bin"]);
  const h = landRead(bodies[0]);
  expect([h.magic, h.lat, h.lon]).toEqual(["GL", 4410, 410]);
  // A name too long after shortening is left out, never cut
  expect(h.places.map((p) => p.name).sort()).toEqual(
    ["COEUR D'ALENE", "COLORADO SPGS", "FORT COLLINS", "KEY WEST", "MOUNT PLEASANT", "NORTH PLATTE", "NEARBY",
     "N MIAMI BCH", "ST-GENEVIEVE", "TOKYO"].sort());
  expect(h.places.find((p) => p.name === "ST-GENEVIEVE").cls).toBe(4);
  expect(h.places.find((p) => p.name === "NEARBY").cls).toBe(1);
  // The road rejoined, one carriageway kept
  expect(h.kinds).toEqual([2, 2]);
  expect((await deviceState(request)).landmarks).toBe("ok");

  // Far too much: the caps hold
  await reset(request, { displays: FLIGHT_DISPLAYS, flights: { home: "44.1000,4.1000" } });
  await page.unroute(LAND_URL + "**");
  const dense = { lat0: 44, lon0: 4, places: [], lines: [] };
  for (let i = 0; i < 3000; i++)
    dense.places.push(P(44 + (i % 60) * 0.025, 4 + Math.floor(i / 60) * 0.04, 1 + (i % 4), "Place " + i, 100 + (i % 50)));
  for (let w = 0; w < 300; w++)
    dense.lines.push({ kind: w % 3, pts: Array.from({ length: 60 }, (_, k) =>
      [44.01 + k * 0.02, 4.02 + w * 0.01 + (k % 2 ? 0.03 : 0)]) });
  await serveLand(page, { "44_4": tileBytes(dense) });
  await page.reload();
  await page.locator("#flightMarksGo").click();
  // The reset emptied the log
  await expect.poll(() => landPosts(request)).toHaveLength(1);
  const big = landRead(bodies[1]);
  expect(bodies[1].length).toBeLessThanOrEqual(8192);
  expect(big.np).toBe(64);
  expect(big.nl).toBeLessThanOrEqual(200);
  expect(big.npt).toBeLessThanOrEqual(1600);
  expect(big.npt).toBeGreaterThan(1000);
  // Each kind gets a share; coast never crowds out
  for (const kd of [0, 1, 2]) expect(big.kinds.filter((k) => k === kd).length).toBeGreaterThanOrEqual(5);
  for (const p of big.places) expect(p.name).toMatch(/^[A-Z0-9](?:[A-Z0-9 .'-]{0,12}[A-Z0-9])?$/);
  expect((await deviceState(request)).landmarks).toBe("ok");
});

test("a panel whose home moved on answers 409, and the page shows no error", async ({ page, request }) => {
  await reset(request, { displays: FLIGHT_DISPLAYS, flights: { home: "38.0512,-84.7349" } });
  await serveLand(page, landAround(38.05, -84.73));
  let n = 0;
  await page.route("**/gameday/landmarks", (route) => { n++; return route.fulfill({ status: 409, json: { error: "home changed" } }); });
  await page.goto("/");
  await page.locator("#flightMarksGo").click();
  await expect.poll(() => n, { timeout: 8000 }).toBe(2);
  await sleep(500);
  await expect(page.locator("#flightMarksSay")).toContainText("On four panels in a row or two rows of two");
  await expect(page.locator("#flightMarksGo")).toHaveText("Add landmarks");
});

test("the project's own landmark files build sets the panel takes", async ({ page, request }) => {
  const asked = await serveRealLand(page);
  const bodies = await keepBodies(page);
  const homes = [["versailles", "38.0512,-84.7349"], ["miami", "25.7617,-80.1918"], ["toronto", "43.6532,-79.3832"],
                 ["london", "51.5072,-0.1276"], ["sydney", "-33.8688,151.2093"]];
  const sets = {};
  for (const [name, home] of homes) {
    await reset(request, { displays: WX_DISPLAYS, flights: { home } });
    await page.goto("/");
    await page.locator("#wxMarksGo").click();
    await expect.poll(() => landPosts(request)).toHaveLength(1);
    expect((await deviceState(request)).landmarks).toBe("ok");
    sets[name] = landRead(bodies[bodies.length - 1]);
    sets[name].bytes = bodies[bodies.length - 1];
    expect(sets[name].np).toBeGreaterThan(30);
  }
  const names = sets.versailles.places.map((p) => p.name);
  for (const town of ["LEXINGTON", "FRANKFORT", "LOUISVILLE"]) expect(names).toContain(town);
  expect(sets.versailles.kinds).toContain(0);
  expect(sets.versailles.kinds).toContain(2);
  expect(sets.miami.kinds).toContain(1);
  expect(sets.toronto.kinds).toContain(1);
  // The host tests read this set (tests/test_landmarks.cpp)
  const fixture = LAND_PATH.join(REPO, "tests/fixtures/land_versailles.bin");
  if (process.env.UPDATE_LAND_FIXTURE === "1") LAND_FS.writeFileSync(fixture, sets.versailles.bytes);
  expect(Buffer.compare(sets.versailles.bytes, LAND_FS.readFileSync(fixture))).toBe(0);
  // Open ocean has no squares
  await reset(request, { displays: WX_DISPLAYS, flights: { home: "30.0000,-140.0000" } });
  asked.length = 0;
  await page.goto("/");
  await page.locator("#wxMarksGo").click();
  await expect(page.locator("#wxMarksSay")).toHaveText("There are no map landmarks for this area yet.");
  expect(asked).toEqual(["index.json"]);
});

// Golf and NASCAR displays and their cards (app_board.h)
const ALL_DISPLAYS = [
  { id: 0, key: "gameday", name: "Scoreboard", split: 5 },
  { id: 1, key: "f1", name: "F1", split: 6 },
  { id: 2, key: "markets", name: "Stocks & Crypto", split: 7 },
  { id: 3, key: "flights", name: "Flight Tracker", split: 8 },
  { id: 4, key: "weather", name: "Weather", split: 9 },
  { id: 5, key: "golf", name: "Golf", split: 10 },
  { id: 6, key: "nascar", name: "NASCAR", split: 11 },
];
const DISPLAY_ORDER = ["Scoreboard", "F1", "Stocks & Crypto", "Flight Tracker", "Weather", "Golf", "NASCAR"];
// The header's 21 golfers; the panel's leaderboard keeps 10
const LPGA_FIELD = ["Aki Iwai", "Miyu Yamashita", "Akie Iwai", "Mao Saigo", "Ayaka Furue", "Nasa Hataoka", "Hinako Shibuno",
  "Yuka Saso", "Rio Takeda", "Minami Katsu", "Momoko Ueda", "Ai Suzuki", "Shiho Oyama", "Sakura Koiwai",
  "Chanettee Wannasaen", "Lydia Ko", "Hyo Joo Kim", "Celine Boutier", "Jin Young Ko", "Ruoning Yin", "Lilia Vu"]
  .map((name, i) => ({ id: 5129950 + i * 101, name }));
const WANNASAEN = LPGA_FIELD[14];
const GOLF_LIVE = { tour: "lpga", phase: "live", event: "TOTO Japan Classic", status: "Round 3", card: "live",
                    read: Math.floor(Date.now() / 1000), field: LPGA_FIELD };
const NASCAR_FIELD = [{ id: 4269, name: "William Byron", num: "24" }, { id: 3893, name: "Chase Elliott", num: "9" },
  { id: 4683, name: "Austin Dillon", num: "3" }, { id: 4064, name: "Ty Dillon", num: "10" }];
const NASCAR_LIVE = { phase: "live", event: "Xfinity 500", status: "Race lap 143/500", card: "live",
                      read: Math.floor(Date.now() / 1000), field: NASCAR_FIELD };
// The event stream first says the Clock page
const onClockPage = (page) => {
  let first = true;
  return page.route("**/events", (route) => {
    if (!first) return route.continue();
    first = false;
    return route.fulfill({
      status: 200, contentType: "text/event-stream",
      body: "event: state\ndata: " + JSON.stringify({ id: "select/Select Page", domain: "select", name: "Select Page",
        state: "Clock", value: "Clock", option: ["Scoreboard", "Clock"] }) + "\n\n",
    });
  });
};

test("On the panel has a button for each display, and Golf put there from the Clock page shows on the main board", async ({ page, request }) => {
  // Only the scoreboard listed: the row, no card links
  await reset(request);
  await page.goto("/");
  const row = page.getByRole("group", { name: "On the panel" });
  await expect(row.getByRole("button")).toHaveText(["Scoreboard"]);
  await expect(row.getByRole("button", { name: "Scoreboard" })).toHaveAttribute("aria-pressed", "true");
  await expect(page.locator("#onPanelMore")).toBeHidden();
  await expect(page.locator("#golfCard")).toBeHidden();
  await expect(page.locator("#nascarCard")).toBeHidden();

  await reset(request, { displays: ALL_DISPLAYS, golf: GOLF_LIVE });
  await onClockPage(page);
  await page.reload();
  await expect(row.getByRole("button")).toHaveText(DISPLAY_ORDER);
  await expect(page.getByRole("combobox", { name: "Showing" })).toHaveValue("Clock");
  await expect(row.locator('button[aria-pressed="true"]')).toHaveCount(0);
  await expect(page.locator("#onPanelNow")).toHaveText("The panel shows its Clock page now. Tap one to put it on the panel instead.");
  const toPage = page.waitForRequest((r) => r.method() === "POST"
    && decodeURIComponent(r.url()).endsWith("/select/Select Page/set?option=Scoreboard"));
  await row.getByRole("button", { name: "Golf", exact: true }).click();
  await expectSet(request, { display: "5" });
  await toPage;
  await expect(row.getByRole("button", { name: "Golf", exact: true })).toHaveAttribute("aria-pressed", "true");
  await expect(page.locator("#golfNow")).toHaveText("TOTO Japan Classic: Round 3. On the panel now.");
  expect((await deviceState(request)).display_now).toBe("golf");
  // Back to the scoreboard from the row
  await row.getByRole("button", { name: "Scoreboard" }).click();
  await expectSet(request, { display: "0" });
  await expect(row.getByRole("button", { name: "Scoreboard" })).toHaveAttribute("aria-pressed", "true");
  // NASCAR on the Scoreboard page: no page post
  await row.getByRole("button", { name: "NASCAR" }).click();
  await expectSet(request, { display: "6" });
  await expect(page.getByRole("combobox", { name: "Showing" })).toHaveValue("display:6");
});

test("Rotate displays: the switch, the first on ticking every display, and ticks and times posted", async ({ page, request }) => {
  await reset(request, { displays: ALL_DISPLAYS });
  await page.goto("/");
  const sw = page.getByRole("switch", { name: "Rotate displays" });
  const list = page.getByRole("group", { name: "Displays in the rotation" });
  await expect(sw).toHaveAttribute("aria-checked", "false");
  await expect(list).toBeHidden();
  await sw.click();
  await expectSet(request, { turns: "1" });
  await expect(sw).toHaveAttribute("aria-checked", "true");
  await expect(list).toBeVisible();
  // Zero setup: every display ticked, 30 s each
  for (const name of DISPLAY_ORDER) {
    await expect(list.getByRole("checkbox", { name, exact: true })).toBeChecked();
    await expect(list.getByRole("combobox", { name: name + ": time on the panel" })).toHaveValue("30");
  }
  await expect(page.locator("#onPanelNow")).toHaveText("Rotating: Scoreboard now. Tap one to hold it for 5 minutes.");
  // No home yet: both say where to set it
  const note = (id) => list.locator('.trow[data-id="' + id + '"] .tnote');
  await expect(note(3)).toHaveText("Skipped: set your home on the Flight Tracker card.");
  await expect(note(4)).toHaveText("Skipped: set your home on the Weather card.");
  await expect(note(1)).toBeHidden();
  await list.getByRole("checkbox", { name: "Weather" }).uncheck();
  await expectSet(request, { turnshow: "4,0" });
  await list.getByRole("combobox", { name: "F1: time on the panel" }).selectOption({ label: "15 seconds" });
  await expectSet(request, { turnsec: "1,15" });
  await list.getByRole("combobox", { name: "Golf: time on the panel" }).selectOption({ label: "5 minutes" });
  await expectSet(request, { turnsec: "5,300" });
  await expect.poll(async () => (await deviceState(request)).displays.map((d) => [d.id, d.turn, d.secs]))
    .toEqual([[0, true, 30], [1, true, 15], [2, true, 30], [3, true, 30], [4, false, 30], [5, true, 300], [6, true, 30]]);
  await page.reload();
  await expect(list.getByRole("checkbox", { name: "Weather" })).not.toBeChecked();
  await expect(list.getByRole("combobox", { name: "F1: time on the panel" })).toHaveValue("15");
  // Off again: the list goes, the ticks stay
  await sw.click();
  await expectSet(request, { turns: "0" });
  await expect(list).toBeHidden();
  await sw.click();
  await expect(list.getByRole("checkbox", { name: "Weather" })).not.toBeChecked();
  // Old firmware: no switch
  await reset(request, { displays: ALL_DISPLAYS, turns: null });
  await page.reload();
  await expect(page.locator("#turnRow")).toBeHidden();
  await expect(list).toBeHidden();
});

test("Rotate displays: a tap holds a display, the page says until when, and Resume now rotates again", async ({ page, request }) => {
  await reset(request, { displays: ALL_DISPLAYS, turns: true, turnmask: 127, turnchosen: true, turns_now: { why: "run", next: "f1" } });
  await page.goto("/");
  const row = page.getByRole("group", { name: "On the panel" });
  await expect(page.locator("#onPanelNow")).toHaveText("Rotating: Scoreboard now, F1 next. Tap one to hold it for 5 minutes.");
  // The Scoreboard already up still posts: it holds
  await row.getByRole("button", { name: "Scoreboard" }).click();
  await expectSet(request, { display: "0" });
  await expect(page.locator("#onPanelNow")).toHaveText(/^Holding Scoreboard until \d{1,2}:\d{2}\s[AP]M, then rotating again\. Resume now$/);
  await row.getByRole("button", { name: "Weather" }).click();
  await expectSet(request, { display: "4" });
  await expect(row.getByRole("button", { name: "Weather" })).toHaveAttribute("aria-pressed", "true");
  const until = new Date(((await deviceState(request)).turns_now.until) * 1000)
    .toLocaleTimeString("en-US", { hour: "numeric", minute: "2-digit", timeZone: "America/Chicago" });
  await expect(page.locator("#onPanelNow")).toHaveText("Holding Weather until " + until + ", then rotating again. Resume now");
  await page.locator("#onPanelNow").getByRole("link", { name: "Resume now" }).click();
  await expectSet(request, { turns: "1" });
  await expect(page.locator("#onPanelNow")).toHaveText("Rotating: Weather now. Tap one to hold it for 5 minutes.");
  expect((await deviceState(request)).turns_now.why).toBe("run");
});

test("Rotate displays: what the page says for a live game, night hours, Off or dim, a dark panel and nothing to show", async ({ page, request }) => {
  const on = { displays: ALL_DISPLAYS, turns: true, turnmask: 127, turnchosen: true };
  const now = page.locator("#onPanelNow");
  await reset(request, { ...on, turns_now: { why: "live" } });
  await page.goto("/");
  await expect(now).toHaveText("A game you follow is on, so the scoreboard stays up. Rotation picks up after it.");
  await reset(request, { ...on, turns_now: { why: "night" }, night: true, night_now: true });
  await page.reload();
  await expect(now).toHaveText("Night hours: the clock is up, and rotation picks up after them.");
  await reset(request, { ...on, idle: 4, display: 3, turns_now: { why: "dim" } });
  await page.reload();
  await expect(now).toHaveText("Off or dim is on, so the panel rotates only through displays with something happening now.");
  await reset(request, { ...on, idle: 4, idle_view: "clock", dark: true, display: 4, turns_now: { why: "dim" } });
  await page.reload();
  await expect(now).toHaveText("The panel is dark: Off or dim is on, and nothing in the rotation has something happening now. It lights up when one does.");
  // A hold neither lights the panel nor beats the clock
  await reset(request, { ...on, idle: 4, dark: true, display: 4, turns_now: { why: "hold" } });
  await page.reload();
  await expect(now).toHaveText("Weather is picked for a few minutes, but the panel stays dark: Off or dim is on. Resume now");
  await reset(request, { ...on, night: true, night_now: true, display: 4, turns_now: { why: "hold" } });
  await page.reload();
  await expect(now).toHaveText("Weather is picked for a few minutes, but the clock is up for the night hours. Resume now");
  await reset(request, { ...on, turnmask: 126, turns_now: { why: "none" } });
  await page.reload();
  await expect(now).toHaveText("Nothing to show on the ticked displays, so the scoreboard is up. Tap one to hold it for 5 minutes.");
  await reset(request, { ...on, turnmask: 0, turns_now: { why: "none" } });
  await page.reload();
  await expect(now).toHaveText("No display is ticked, so the scoreboard is up. Tap one to hold it for 5 minutes.");
  // Waiting on the scoreboard's first read
  await reset(request, { ...on, turns_now: { why: "wait" } });
  await page.reload();
  await expect(now).toHaveText("Rotation starts in a moment, once the scoreboard has read.");
  // The Clock page: as without rotation
  await reset(request, on);
  await onClockPage(page);
  await page.reload();
  await expect(now).toHaveText("The panel shows its Clock page now. Tap one to put it on the panel instead.");
});

test("Rotate displays: each row says why a display is left out or read early", async ({ page, request }) => {
  const shown = ALL_DISPLAYS.map((d) => ({ ...d, has: d.id === 1 ? 0 : d.id === 5 ? 1 : 2 }));
  const on = { turns: true, turnmask: 127, turnchosen: true, flights: { home: "40.7100,-74.0100" } };
  await reset(request, { ...on, displays: shown, panels: 4, split: 9 });
  await page.goto("/");
  const note = (id) => page.locator('#turnList .trow[data-id="' + id + '"] .tnote');
  await expect(note(1)).toHaveText("Skipped: nothing to show right now.");
  await expect(note(5)).toHaveText("Read just before its turn.");
  await expect(note(4)).toHaveText("Already in the second area.");
  await expect(note(3)).toBeHidden();
  await expect(note(0)).toBeHidden();
  // Unticked: no turn, so no note
  await reset(request, { ...on, turnmask: 127 & ~(1 << 5) & ~(1 << 4), displays: shown });
  await page.reload();
  await expect(note(5)).toBeHidden();
  await expect(note(4)).toBeHidden();
  // Full screen beside an area: no idle Scoreboard turn
  await reset(request, { ...on, displays: shown, panels: 2, rows: 2, full: true, display: 2 });
  await page.reload();
  await expect(note(0)).toHaveText("Left out while Full screen is on; a live game still takes the panel.");
  // Creator Stats with no accounts
  await reset(request, { ...on, turnmask: 255, displays: [...ALL_DISPLAYS, { id: 7, key: "creators", name: "Creator Stats", split: 12 }] });
  await page.reload();
  await expect(note(7)).toHaveText("Skipped: add accounts on the Creator Stats card.");
});

test("the Golf card shows what the panel has, puts it on the panel, in the second area and changes the tour", async ({ page, request }) => {
  await reset(request, { displays: ALL_DISPLAYS, panels: 2, rows: 2, golf: GOLF_LIVE });
  await page.goto("/");
  const card = page.locator("#golfCard");
  await expect(card).toBeVisible();
  await expect(page.locator("#golfNow")).toHaveText("TOTO Japan Classic: Round 3.");
  await expect(page.locator("#golfSum")).toHaveText("LPGA Tour");
  await expect(card.getByRole("button", { name: "LPGA Tour" })).toHaveAttribute("aria-pressed", "true");
  await card.getByRole("button", { name: "PGA Tour", exact: true }).click();
  await expectSet(request, { golftour: "pga" });
  await expect(card.getByRole("button", { name: "PGA Tour", exact: true })).toHaveAttribute("aria-pressed", "true");
  await expect(page.locator("#golfSum")).toHaveText("PGA Tour");
  // Another tour starts afresh
  await expect(page.locator("#golfNow")).toHaveText("Nothing read yet: the panel reads golf while Golf is on it.");

  await card.getByRole("button", { name: "Show now" }).click();
  await expectSet(request, { display: "5" });
  await expect(card.getByRole("button", { name: "Show now" })).toBeHidden();
  await expect(page.locator("#golfNow")).toHaveText("Nothing read yet: the panel reads golf while Golf is on it. On the panel now.");
  await expect(page.locator("#golfSum")).toHaveText("PGA Tour · on the panel");
  await card.getByRole("button", { name: "Back to Scoreboard" }).click();
  await expectSet(request, { display: "0" });
  await expect(card.getByRole("button", { name: "Show now" })).toBeVisible();
  await expect(card.getByRole("button", { name: "Back to Scoreboard" })).toBeHidden();

  // The 2x2's bottom half
  await expect(page.locator("#golfAreaHint")).toHaveText("Puts Golf in the bottom half while the main board shows something else.");
  await card.getByRole("button", { name: "Show there" }).click();
  await expectSet(request, { split: "10" });
  await expect(card.getByRole("button", { name: "Show there" })).toBeHidden();
  await expect(page.locator("#golfAreaHint")).toHaveText("Golf shows in the bottom half while the main board shows something else. "
    + "Change it under Shows in Quick settings.");
  await expect(page.locator("#split")).toHaveValue("10");
  expect((await deviceState(request)).split_now).toBe("golf");

  // Between events, and the panel unable to read
  await reset(request, { displays: ALL_DISPLAYS, tz_iana: "America/Chicago",
    golf: { phase: "none", read: Math.floor(Date.now() / 1000), next: "Charles Schwab Cup Championship", next_at: 1794459600 } });
  await page.reload();
  await expect(page.locator("#golfNow")).toHaveText("Nothing on this week. Next: Charles Schwab Cup Championship, Nov 12.");
  await reset(request, { displays: ALL_DISPLAYS, golf: { ...GOLF_LIVE, failing: true } });
  await page.reload();
  await expect(page.locator("#golfNow")).toHaveText("Can't reach the golf scores right now. The panel keeps trying.");
});

test("a golfer outside the top 10 is followed by searching this week's field, and shows as a chip to remove", async ({ page, request }) => {
  await reset(request, { displays: ALL_DISPLAYS, golf: GOLF_LIVE });
  await page.goto("/");
  const card = page.locator("#golfCard");
  const find = card.getByRole("searchbox", { name: /^Find a golfer/ });
  await expect(page.locator("#golfChips")).toHaveText("Nobody yet.");
  await expect(page.locator("#golfFindHint")).toHaveText("Search the golfers on this week's leaderboard by name. One you follow "
    + "shows on the panel wherever they stand, even outside the top 10. Up to 4.");
  await find.fill("Smith");
  await expect(page.locator("#golfPicks")).toHaveText("Nobody on this week's list matches.");
  // Letters with or without their accents
  await find.fill("chanettée");
  await expect(page.locator("#golfPicks button")).toHaveText(["Chanettee Wannasaen"]);
  await find.fill("WANNA");
  await expect(page.locator("#golfPicks button")).toHaveText(["Chanettee Wannasaen"]);
  await page.locator("#golfPicks button").click();
  await expectSet(request, { golffollow: WANNASAEN.id + ":Chanettee Wannasaen" });
  await expect(find).toHaveValue("");
  await expect(page.locator("#golfChips .fchip b")).toHaveText(["Chanettee Wannasaen"]);
  await expect(page.locator("#golfSum")).toHaveText("LPGA Tour · following 1");
  // Already followed: not offered again
  await find.fill("wannasaen");
  await expect(page.locator("#golfPicks")).toHaveText("Nobody on this week's list matches.");
  await find.press("Enter");
  expect((await deviceState(request)).golf.follow).toEqual([{ id: WANNASAEN.id, name: "Chanettee Wannasaen" }]);

  // The panel's next read places her
  await reset(request, { displays: ALL_DISPLAYS, golf: { ...GOLF_LIVE,
    follow: [{ id: WANNASAEN.id, name: "Chanettee Wannasaen", pos: "T15", score: "-8", thru: "14" }] } });
  await page.reload();
  await expect(page.locator("#golfChips .fchip")).toHaveText(["Chanettee WannasaenT15 -8 thru 14×"]);
  await card.getByRole("button", { name: "Stop following Chanettee Wannasaen" }).click();
  await expectSet(request, { golfunfollow: String(WANNASAEN.id) });
  await expect(page.locator("#golfChips")).toHaveText("Nobody yet.");

  // Four is the most
  const four = LPGA_FIELD.slice(0, 4).map((f) => ({ ...f }));
  await reset(request, { displays: ALL_DISPLAYS, golf: { ...GOLF_LIVE, follow: four } });
  await page.reload();
  await expect(find).toBeDisabled();
  await expect(page.locator("#golfFindHint")).toHaveText("You follow 4, the most. Remove one to add another.");

  // No field yet: read, or never on the panel
  await reset(request, { displays: ALL_DISPLAYS, golf: { phase: "none", read: Math.floor(Date.now() / 1000), field: [] } });
  await page.reload();
  await expect(find).toBeDisabled();
  await expect(page.locator("#golfFindHint")).toHaveText("This week's field appears Wednesday.");
  await reset(request, { displays: ALL_DISPLAYS });
  await page.reload();
  await expect(page.locator("#golfFindHint")).toHaveText("This week's field appears Wednesday. The names come once Golf has been on the panel.");
});

test("the F1 card switches its animations and tries each one", async ({ page, request }) => {
  const actions = async () => (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/action").map((p) => p.q);
  await reset(request, { displays: [ALL_DISPLAYS[0]] });
  await page.goto("/");
  await expect(page.locator("#f1Card")).toBeHidden();
  await reset(request, { displays: ALL_DISPLAYS });
  await page.reload();
  const card = page.locator("#f1Card");
  await expect(card).toBeVisible();
  await card.evaluate((d) => { d.open = true; });
  const sw = card.getByRole("switch", { name: "F1 animations" });
  await expect(sw).toBeChecked();
  await expect(page.locator("#f1Sum")).toHaveText("Animations on");
  await expect(page.locator("#f1Anim").locator("..")).toContainText("not where each car really is");
  await expect(page.locator("#f1Anim").locator("..")).toContainText("the five red lights go out");
  for (const [name, play] of [["Lights out", "f1start"], ["New leader", "f1pass"], ["Winner", "f1win"],
    ["Yellow flag", "flagyellow"], ["Red flag", "flagred"], ["Green flag", "flaggreen"]]) {
    await card.getByRole("button", { name, exact: true }).click();
    await expect(page.locator("#toast")).toHaveText("Playing on the panel");
    await expect.poll(actions).toContainEqual({ do: "anim", play });
  }
  await sw.click();
  await expectSet(request, { f1anim: "0" });
  await expect(sw).not.toBeChecked();
  expect((await deviceState(request)).f1.anim).toBe(false);
  await expect(page.locator("#f1Sum")).toHaveText("Full table");
  await sw.click();
  await expectSet(request, { f1anim: "1" });
  await expect(sw).toBeChecked();
});

test("the Golf and NASCAR cards switch their animations and try each one", async ({ page, request }) => {
  const actions = async () => (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/action").map((p) => p.q);
  await reset(request, { displays: ALL_DISPLAYS, golf: GOLF_LIVE, nascar: NASCAR_LIVE });
  await page.goto("/");
  const golf = page.locator("#golfCard"), nascar = page.locator("#nascarCard");
  const gsw = golf.getByRole("switch", { name: "Golf animations" });
  await expect(gsw).toBeChecked();
  await expect(page.locator("#golfAnim").locator("..")).toContainText("A ball flies to the pin when the lead changes");
  await gsw.click();
  await expectSet(request, { golfanim: "0" });
  await expect(gsw).not.toBeChecked();
  expect((await deviceState(request)).golf.anim).toBe(false);
  await gsw.click();
  await expectSet(request, { golfanim: "1" });
  await expect(gsw).toBeChecked();
  // Each sample through the Try it path
  for (const [name, play] of [["New leader", "golflead"], ["Birdie", "golfbirdie"], ["Winner", "golfwin"]]) {
    await golf.getByRole("button", { name, exact: true }).click();
    await expect(page.locator("#toast")).toHaveText("Playing on the panel");
    await expect.poll(actions).toContainEqual({ do: "anim", play });
  }
  const nsw = nascar.getByRole("switch", { name: "NASCAR animations" });
  await expect(nsw).toBeChecked();
  await expect(page.locator("#nascarAnim").locator("..")).toContainText("colored by maker: Chevrolet gold, Ford blue, Toyota red");
  await nsw.click();
  await expectSet(request, { nascaranim: "0" });
  await expect(nsw).not.toBeChecked();
  // The hint the docs quote
  await expect(nascar.locator(".ctl", { has: page.locator("[data-anim]") }).locator("label small"))
    .toHaveText(/^Plays a sample now on the Scoreboard page, its name line marked SAMPLE, /);
  await expect(page.locator("#nascarAnim").locator("..")).toContainText("a yellow flag under caution");
  await expect(page.locator("#nascarAnim").locator("..")).toContainText("does donuts in tire smoke");
  await expect(nascar.locator("[data-anim]")).toHaveText(["New leader", "Winner", "Yellow flag", "Green flag", "Red flag"]);
  for (const [name, play] of [["New leader", "nascarpass"], ["Winner", "nascarwin"], ["Yellow flag", "flagyellow"], ["Green flag", "flaggreen"], ["Red flag", "flagred"]]) {
    await nascar.getByRole("button", { name, exact: true }).click();
    await expect(page.locator("#toast")).toHaveText("Playing on the panel");
    await expect.poll(actions).toContainEqual({ do: "anim", play });
  }
  // Saved off, and firmware that sends no switch: on
  await reset(request, { displays: ALL_DISPLAYS, golf: { ...GOLF_LIVE, anim: false }, nascar: { ...NASCAR_LIVE, anim: null } });
  await page.reload();
  expect((await deviceState(request)).nascar).not.toHaveProperty("anim");
  await expect(page.getByRole("switch", { name: "Golf animations" })).not.toBeChecked();
  await expect(page.getByRole("switch", { name: "NASCAR animations" })).toBeChecked();
});

test("the Golf and NASCAR Try it play nothing off the Scoreboard page or while the panel is dark", async ({ page, request }) => {
  const actions = async () => (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/action").map((p) => p.q);
  await reset(request, { displays: ALL_DISPLAYS, golf: GOLF_LIVE, nascar: NASCAR_LIVE });
  await onClockPage(page);
  await page.goto("/");
  await expect(page.getByRole("combobox", { name: "Showing" })).toHaveValue("Clock");
  await page.locator("#golfCard").getByRole("button", { name: "Winner", exact: true }).click();
  await expect(page.locator("#toast")).toHaveText("Set Showing to Scoreboard to try it");
  await page.locator("#nascarCard").getByRole("button", { name: "New leader", exact: true }).click();
  await expect(page.locator("#toast")).toHaveText("Set Showing to Scoreboard to try it");
  // Golf on the main board with Off or dim: dark
  await reset(request, { displays: ALL_DISPLAYS, golf: GOLF_LIVE, nascar: NASCAR_LIVE, display: 5, idle: 4, idle_view: "clock", dark: true });
  await page.unroute("**/events");
  await page.reload();
  await expect(page.getByRole("combobox", { name: "Showing" })).toHaveValue("display:5");
  await page.locator("#golfCard").getByRole("button", { name: "Birdie", exact: true }).click();
  await expect(page.locator("#toast")).toHaveText("The panel is dark now, so there's nothing to see");
  await page.locator("#nascarCard").getByRole("button", { name: "Winner", exact: true }).click();
  await expect(page.locator("#toast")).toHaveText("The panel is dark now, so there's nothing to see");
  await sleep(300);
  expect((await actions()).filter((q) => q.do === "anim")).toEqual([]);
});

test("the NASCAR card follows a driver by car number and says the lap", async ({ page, request }) => {
  await reset(request, { displays: ALL_DISPLAYS, nascar: NASCAR_LIVE });
  await page.goto("/");
  const card = page.locator("#nascarCard");
  await expect(page.locator("#nascarNow")).toHaveText("Xfinity 500: Race lap 143/500.");
  await expect(card.getByRole("button", { name: "LPGA Tour" })).toHaveCount(0);
  const find = card.getByRole("searchbox", { name: /^Find a driver/ });
  await find.fill("#24");
  await expect(page.locator("#nascarPicks button")).toHaveText(["#24 William Byron"]);
  await find.press("Enter");
  await expectSet(request, { nascarfollow: "4269:William Byron" });
  await expect(page.locator("#nascarChips .fchip b")).toHaveText(["#24 William Byron"]);
  await find.fill("dillon");
  await expect(page.locator("#nascarPicks button")).toHaveText(["#3 Austin Dillon", "#10 Ty Dillon"]);
  await reset(request, { displays: ALL_DISPLAYS, nascar: { ...NASCAR_LIVE, follow: [
    { id: 4064, name: "Ty Dillon", num: "10", pos: "22", detail: "+2 laps" },
    { id: 4269, name: "William Byron", num: "24", pos: "1", led: 362 }] } });
  await page.reload();
  await expect(page.locator("#nascarChips .fchip")).toHaveText(["#10 Ty DillonP22 +2 laps×", "#24 William ByronP1, led 362×"]);
  await expect(page.locator("#nascarSum")).toHaveText("Following 2");
  await card.getByRole("button", { name: "Show now" }).click();
  await expectSet(request, { display: "6" });
  await expect(page.locator("#nascarSum")).toHaveText("Following 2 · on the panel");
  // One row: no second area to offer
  await expect(page.locator("#nascarAreaRow")).toBeHidden();
});

test("with Idle display Off or dim, the cards and Quick settings say Golf leaves the panel dark", async ({ page, request }) => {
  await reset(request, { displays: ALL_DISPLAYS, golf: GOLF_LIVE, display: 5, idle: 4, idle_view: "clock", dark: true });
  await page.goto("/");
  const dark = "The panel stays dark while Golf is on the main board: golf doesn't light it.";
  await expect(page.locator("#golfNow")).toHaveText("TOTO Japan Classic: Round 3. " + dark);
  await expect(page.locator("#idleNow")).toHaveText(dark);
  await expect(page.locator("#onPanelNow")).toHaveText(dark + " Tap one to switch the panel to it.");
  // NASCAR lights it for a race
  await reset(request, { displays: ALL_DISPLAYS, nascar: NASCAR_LIVE, display: 6, idle: 4, idle_view: "clock", dark: true });
  await page.reload();
  await expect(page.locator("#nascarNow")).toHaveText("Xfinity 500: Race lap 143/500. The panel is dark until a NASCAR race is on.");
  await expect(page.locator("#idleNow")).toHaveText("The panel is dark until a NASCAR race is on.");
});

test("from the Clock page, Show there brings back the Scoreboard page, and Show now stands alone", async ({ page, request }) => {
  await reset(request, { displays: ALL_DISPLAYS, panels: 2, rows: 2, golf: GOLF_LIVE, display: 5 });
  await onClockPage(page);
  await page.goto("/");
  const card = page.locator("#golfCard");
  await expect(page.getByRole("combobox", { name: "Showing" })).toHaveValue("Clock");
  // Golf is the main display, but the Clock page is up
  await expect(card.getByRole("button", { name: "Show now" })).toBeVisible();
  await expect(card.getByRole("button", { name: "Back to Scoreboard" })).toBeHidden();
  await reset(request, { displays: ALL_DISPLAYS, panels: 2, rows: 2, nascar: NASCAR_LIVE });
  await onClockPage(page);
  await page.reload();
  await expect(page.getByRole("combobox", { name: "Showing" })).toHaveValue("Clock");
  const toPage = page.waitForRequest((r) => r.method() === "POST"
    && decodeURIComponent(r.url()).endsWith("/select/Select Page/set?option=Scoreboard"));
  await page.locator("#nascarCard").getByRole("button", { name: "Show there" }).click();
  await expectSet(request, { split: "11" });
  await toPage;
  await expect(page.getByRole("combobox", { name: "Showing" })).toHaveValue("Scoreboard");
  await expect(page.locator("#nascarNow")).toHaveText("Xfinity 500: Race lap 143/500. In the bottom half now.");
});

test("the NASCAR card names the next race and its start before it", async ({ page, request }) => {
  await reset(request, { displays: ALL_DISPLAYS, tz_iana: "America/New_York",
    nascar: { phase: "pre", event: "NASCAR Cup Series at Miami", read: Math.floor(Date.now() / 1000),
              next: "NASCAR Cup Series at Miami", next_at: 1793581200, field: [] } });
  await page.goto("/");
  await expect(page.locator("#nascarNow")).toHaveText("Up next: NASCAR Cup Series at Miami, Sun 8:00 PM.");
});

test("the team chooser's Golf and Racing tabs point to the Golf and NASCAR cards", async ({ page, request }) => {
  await reset(request, { displays: ALL_DISPLAYS });
  await page.goto("/");
  await page.locator("#pick").click();
  await page.locator(".tabs button", { hasText: "Golf" }).click();
  await expect(page.locator("#tiles .cbanner")).toHaveText("Want golf on a page of its own, without changing your team?Open the Golf card");
  await expect(page.locator("#tiles .tile .n")).toHaveText(["PGA Tour", "LPGA Tour"]);
  await page.locator(".tabs button", { hasText: "Racing" }).click();
  await expect(page.locator("#tiles .cbanner")).toHaveText("Want NASCAR on a page of its own, without changing your team?Open the NASCAR card");
  // Searching shows teams only
  await page.locator("#q").fill("nascar");
  await expect(page.locator("#tiles .cbanner")).toHaveCount(0);
  await page.locator(".tabs button", { hasText: "Golf" }).click();
  await page.getByRole("button", { name: "Open the Golf card" }).click();
  await expect(page.locator("#modal")).not.toHaveClass(/open/);
  await expect(page.locator("#golfCard")).toHaveJSProperty("open", true);
  await expect(page.locator("#golfCard > summary")).toBeFocused();
  await expect(page.locator("#golfCard > summary")).toBeInViewport();
  // Other tabs, and firmware without the displays: none
  await page.locator("#pick").click();
  await page.locator(".tabs button", { hasText: "NFL" }).click();
  await expect(page.locator("#tiles .cbanner")).toHaveCount(0);
  await page.getByRole("button", { name: "Close" }).click();
  await reset(request);
  await page.reload();
  await page.locator("#pick").click();
  await page.locator(".tabs button", { hasText: "Golf" }).click();
  await expect(page.locator("#tiles .cbanner")).toHaveCount(0);
});

test.describe("Golf and NASCAR as an owner finds them", () => {
  test.use({ expand: false });

  test("the cards start open, and Quick settings' links open a folded one and scroll to it", async ({ page, request }) => {
    await reset(request, { displays: ALL_DISPLAYS });
    await page.goto("/");
    await expect(page.locator("#golfCard")).toHaveJSProperty("open", true);
    await expect(page.locator("#nascarCard")).toHaveJSProperty("open", true);
    // Folded by the owner, it stays folded
    await page.locator("#golfCard > summary").click();
    await page.reload();
    await expect(page.locator("#golfCard")).toHaveJSProperty("open", false);
    await expect(page.locator("#nascarCard")).toHaveJSProperty("open", true);
    const more = page.locator("#onPanelMore");
    await expect(more).toHaveText("Golf and NASCAR settings, like who you follow: Golf card · NASCAR card");
    await more.getByRole("link", { name: "Golf card" }).click();
    await expect(page.locator("#golfCard")).toHaveJSProperty("open", true);
    await expect(page.locator("#golfCard > summary")).toBeInViewport();
    await expect(page.locator("#golfCard").getByRole("button", { name: "Show now" })).toBeVisible();
  });

  test("on a 375 px phone the row and both cards fit without sideways scrolling", async ({ page, request }) => {
    await page.setViewportSize({ width: 375, height: 800 });
    await reset(request, { displays: ALL_DISPLAYS, panels: 2, rows: 2, golf: { ...GOLF_LIVE,
      follow: [{ id: WANNASAEN.id, name: "Chanettee Wannasaen", pos: "T15", score: "-8", thru: "14" }] },
    nascar: { ...NASCAR_LIVE, follow: [{ id: 4064, name: "Ty Dillon", num: "10", pos: "22", detail: "+2 laps" }] } });
    await page.goto("/");
    await expect(page.locator("#golfChips .fchip")).toHaveCount(1);
    const wide = () => page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth);
    expect(await wide()).toBeLessThanOrEqual(0);
    // The row starts within the first screen
    const top = await page.locator("#dispBtns").evaluate((n) => n.getBoundingClientRect().top + window.scrollY);
    expect(top).toBeLessThan(800);
  });
});

// ---- Creator Stats ----------------------------------------------------------
const CR_DISPLAYS = ALL_DISPLAYS.concat([{ id: 7, key: "creators", name: "Creator Stats", split: 12 }]);
// Built here so no key-shaped text sits in the repo
const crKey = (end) => "AIza" + "x".repeat(31) + end;
const CR_ACCOUNTS = [
  { svc: "yt", handle: "@apolloautomation", st: "ok", main: 2420000, second: 123456789, third: 6000, ago: 120 },
  { svc: "yt", handle: "@hiddenexample", st: "ok", main: 98765, second: 12, hidden: true, ago: 300 },
  { svc: "bs", handle: "example.bsky.social", st: "unreach", main: 12345, second: 890, ago: 5400 },
  { svc: "md", handle: "example@mastodon.example", st: "notfound" },
  { svc: "gh", handle: "example-org/example-repo", st: "wait" },
];

test("the Creator Stats card shows only with the display, and each account's counts and problems", async ({ page, request }) => {
  await reset(request, { displays: ALL_DISPLAYS });
  await page.goto("/");
  await expect(page.locator("#golfCard")).toBeVisible();
  await expect(page.locator("#crCard")).toBeHidden();

  await reset(request, { displays: CR_DISPLAYS, creators: { list: CR_ACCOUNTS, key: crKey("k3Fz") } });
  await page.reload();
  const card = page.locator("#crCard");
  await expect(card).toBeVisible();
  await expect(page.locator("#crSum")).toHaveText("5 of 6");
  await expect(page.locator("#crNow")).toHaveText("The counts update only while Creator Stats is up.");
  await expect(page.locator("#crList .crrow > label")).toHaveText([
    "@apolloautomationYouTube · 2,420,000 subscribers · 123,456,789 views · 6,000 videosChecked 2 min ago.",
    "@hiddenexampleYouTube · 98,765 views · 12 videosChecked 5 min ago. This channel hides its subscriber count, so views show first.",
    "example.bsky.socialBluesky · 12,345 followers · 890 postsCan't reach Bluesky right now. The panel keeps trying. Counts from 1 h 30 min ago.",
    "@example@mastodon.exampleMastodonmastodon.example has no account example. Check that it's the server from your profile link. "
      + "The panel looks again every hour.",
    "example-org/example-repoGitHubWaiting for its first check.",
  ]);
  // Problems stand out; a good read or a wait doesn't
  await expect(page.locator("#crList .crrow small.crst")).toHaveCount(2);
  await expect(page.locator("#crKeyNow")).toHaveText("Saved, ending in k3Fz.");
  await expect(card.getByRole("button", { name: "Remove", exact: true })).toBeVisible();
  // The full key never reaches the page
  const doc = await deviceState(request);
  expect(JSON.stringify(doc)).not.toContain(crKey("k3Fz"));
  expect(doc.creators.key).toEqual({ set: true, end: "k3Fz" });

  // Every other state's sentence
  const each = ["badkey", "refused", "apioff", "blocked", "quota", "signin", "limit"];
  await reset(request, { displays: CR_DISPLAYS, creators: { key: crKey("abcd"),
    list: each.map((st, i) => ({ svc: st === "signin" ? "md" : st === "limit" ? "gh" : "yt",
      handle: st === "signin" ? "name@social.example" : st === "limit" ? "user" + i : "@channel" + i, st })) } });
  await page.reload();
  await expect(page.locator("#crList .crst")).toHaveText([
    "YouTube didn't accept the key. Copy it again from Google Cloud. The panel tries again in an hour, or when you save the key again.",
    "YouTube refused the key. Check that YouTube Data API v3 is turned on for it. The panel tries again in an hour, or when you save the key again.",
    "YouTube Data API v3 isn't turned on for this key. Turn it on in Google Cloud. The panel tries again in 10 minutes, or when you save the key again.",
    "The key's API restrictions leave out YouTube Data API v3. Allow it in Google Cloud. The panel tries again in an hour, or when you save the key again.",
    "Today's YouTube quota for this key is used up. It starts again at midnight Pacific time.",
    "This Mastodon server only answers apps that sign in, so the panel can't read it.",
    "GitHub's hourly limit for your home network is used up. The panel tries again later.",
  ]);
  // A refused saved account, a project, no key
  await reset(request, { displays: CR_DISPLAYS, creators: { list: [
    { svc: "gh", handle: "-bad-", st: "ok" },
    { svc: "gh", handle: "example-org/example-repo", st: "ok", main: 1500, second: 42, ago: 30 },
    { svc: "gh", handle: "example", st: "notfound" },
    { svc: "yt", handle: "@apolloautomation", st: "ok", main: 10, ago: 30 }] } });
  await page.reload();
  await expect(page.locator("#crList .crrow > label")).toHaveText([
    "-bad-GitHubThe panel can't use this account as saved. Remove it and add it again.",
    "example-org/example-repoGitHub · 1,500 stars · 42 forksChecked 30 s ago.",
    "exampleGitHubGitHub has no user example. Check the spelling. The panel looks again every hour.",
    "@apolloautomationYouTubeNeeds a YouTube key, below.",
  ]);
  await expect(page.locator("#crKeyNow")).toHaveText("No key saved. YouTube accounts wait for one.");
  await expect(card.getByRole("button", { name: "Remove", exact: true })).toBeHidden();
});

test("Creator Stats adds an account as the panel saves it, and refuses a bad, repeated or seventh one before posting", async ({ page, request }) => {
  await reset(request, { displays: CR_DISPLAYS });
  await page.goto("/");
  const card = page.locator("#crCard");
  const svc = card.getByRole("combobox", { name: "Service" });
  const handle = card.getByRole("textbox", { name: /^Account/ });
  await expect(page.locator("#crSum")).toHaveText("No accounts yet");
  await expect(page.locator("#crList")).toHaveText("None yet.");
  await expect(page.locator("#crNow")).toHaveText("No accounts yet. Add one below.");
  await expect(handle).toHaveAttribute("placeholder", "@apolloautomation");
  await expect(page.locator("#crHint")).toHaveText("Your handle, like @apolloautomation, or a channel ID starting with UC. "
    + "A link to the channel works too. Up to 6 in all.");
  await svc.selectOption("md");
  await expect(handle).toHaveAttribute("placeholder", "@name@mastodon.social");
  await expect(page.locator("#crHint")).toContainText("Use the server from your profile link");

  // A link, as the panel will save it
  await svc.selectOption("yt");
  await handle.fill("https://www.youtube.com/@ApolloAutomation/videos");
  await expect(page.locator("#crHint")).toHaveText("Saves as @ApolloAutomation on YouTube");
  await handle.press("Enter");
  await expectSet(request, { cr: "0,yt,@ApolloAutomation" });
  await expect(page.locator("#toast")).toHaveText("Added @ApolloAutomation on YouTube");
  await expect(handle).toHaveValue("");
  await expect(page.locator("#crList .crrow > label")).toHaveText(["@ApolloAutomationYouTubeNeeds a YouTube key, below."]);
  await expect(page.locator("#crSum")).toHaveText("1 of 6");

  for (const [s, typed, saved, name] of [["bs", "@Example", "example.bsky.social", "example.bsky.social on Bluesky"],
    ["md", "https://fosstodon.org/@example_name", "example_name@fosstodon.org", "@example_name@fosstodon.org on Mastodon"],
    ["gh", "github.com/Example-Org/example-repo.git", "Example-Org/example-repo", "Example-Org/example-repo on GitHub"]]) {
    await svc.selectOption(s);
    await handle.fill(typed);
    await expect(page.locator("#crHint")).toHaveText("Saves as " + name);
    await card.getByRole("button", { name: "Add", exact: true }).click();
    await expectSet(request, { cr: "0," + s + "," + saved });
  }
  await expect(page.locator("#crList .crrow > label")).toHaveCount(4);

  // Refused here, never posted
  const before = (await sets(request)).length;
  const refuse = async (s, typed, say) => {
    await svc.selectOption(s);
    await handle.fill(typed);
    await card.getByRole("button", { name: "Add", exact: true }).click();
    await expect(page.locator("#crMsg")).toHaveText(say);
  };
  await refuse("yt", "", "Type an account first.");
  await refuse("yt", "youtube.com/c/Example", /^A YouTube handle has 3 to 30 letters.*A \/c\/ link won't do: use the @handle\.$/);
  await refuse("yt", "@APOLLOAUTOMATION", "@APOLLOAUTOMATION on YouTube is on the list already.");
  await refuse("bs", "not a handle", "A Bluesky handle looks like a web address, like name.bsky.social.");
  await refuse("md", "name@panel.local", "A Mastodon address has two parts, like @name@mastodon.social, on a server out on the internet.");
  await refuse("md", "name@192.168.1.20", "A Mastodon address has two parts, like @name@mastodon.social, on a server out on the internet.");
  await refuse("gh", "-example", "A GitHub name has letters, numbers and dashes, like ApolloAutomation, or a project like ApolloAutomation/gameday-scoreboard-main.");
  await expect(page.locator("#crHint")).toHaveText("A GitHub name has letters, numbers and dashes, like ApolloAutomation, or a project like ApolloAutomation/gameday-scoreboard-main.");
  await refuse("md", "name@192.168.1.0x1", "A Mastodon address has two parts, like @name@mastodon.social, on a server out on the internet.");
  // www. and m. come off a link only
  for (const [s, typed, name] of [["md", "https://m.example.org/@name", "@name@m.example.org on Mastodon"],
    ["yt", "m.example", "@m.example on YouTube"], ["bs", "www.example.com", "www.example.com on Bluesky"],
    ["gh", "https://github.com/orgs/Example-Org/repositories", "Example-Org on GitHub"]]) {
    await svc.selectOption(s);
    await handle.fill(typed);
    await expect(page.locator("#crHint")).toHaveText("Saves as " + name);
  }
  // Typing clears the message
  await handle.fill("example");
  await expect(page.locator("#crMsg")).toBeHidden();
  expect((await sets(request)).length).toBe(before);

  // A double tap adds once; six is the most
  await handle.fill("fifth");
  await card.getByRole("button", { name: "Add", exact: true }).click();
  await handle.fill("fifth");
  await card.getByRole("button", { name: "Add", exact: true }).click();
  await expect(page.locator("#crMsg")).toHaveText("fifth on GitHub is on the list already.");
  await handle.fill("sixth");
  await card.getByRole("button", { name: "Add", exact: true }).click();
  await expect(page.locator("#crList .crrow > label")).toHaveCount(6);
  await handle.fill("seventh");
  await card.getByRole("button", { name: "Add", exact: true }).click();
  await expect(page.locator("#crMsg")).toHaveText("All 6 are in use. Remove one first.");
  expect((await sets(request)).filter((q) => q.cr).map((q) => q.cr.split(",")[2]))
    .toEqual(["@ApolloAutomation", "example.bsky.social", "example_name@fosstodon.org", "Example-Org/example-repo", "fifth", "sixth"]);
  expect((await deviceState(request)).creators.list.map((a) => a.handle))
    .toEqual(["@ApolloAutomation", "example.bsky.social", "example_name@fosstodon.org", "Example-Org/example-repo", "fifth", "sixth"]);
});

test("Creator Stats moves and removes accounts, a tap at a time", async ({ page, request }) => {
  await reset(request, { displays: CR_DISPLAYS, creators: { list: CR_ACCOUNTS.slice(0, 3), key: crKey("k3Fz") } });
  await page.goto("/");
  const card = page.locator("#crCard");
  const names = page.locator("#crList .crrow > label");
  await expect(card.getByRole("button", { name: "Move @apolloautomation on YouTube up" })).toBeDisabled();
  await expect(card.getByRole("button", { name: "Move example.bsky.social on Bluesky down" })).toBeDisabled();
  await card.getByRole("button", { name: "Move example.bsky.social on Bluesky up" }).click();
  await expectSet(request, { crmove: "3,2" });
  await expect(names.nth(1)).toContainText(/^example\.bsky\.social/);
  await card.getByRole("button", { name: "Remove @apolloautomation on YouTube" }).click();
  await expectSet(request, { crdel: "1" });
  await expect(page.locator("#toast")).toHaveText("Removed @apolloautomation");
  await expect(names).toHaveCount(2);
  await expect(names.first()).toContainText(/^example\.bsky\.social/);
  expect((await deviceState(request)).creators.list.map((a) => a.slot + ":" + a.handle)).toEqual(["1:example.bsky.social", "2:@hiddenexample"]);
});

test("the YouTube key is posted in the request body, never kept in the field or shown back whole", async ({ page, request }) => {
  await reset(request, { displays: CR_DISPLAYS, creators: { list: [{ svc: "yt", handle: "@apolloautomation" }] } });
  await page.goto("/");
  const card = page.locator("#crCard");
  const key = card.getByRole("textbox", { name: /^Key/ });
  await expect(key).toHaveAttribute("type", "text");
  await expect(key).toHaveAttribute("autocomplete", "off");
  await expect(page.locator("#crKeyNow")).toHaveText("No key saved. YouTube accounts wait for one.");
  await expect(page.locator("#crList .crst")).toHaveText(["Needs a YouTube key, below."]);
  await expect(card.locator(".howto summary")).toHaveText("How to get a free YouTube key");
  await expect(card).toContainText("The page sends the key to the panel unencrypted, and the panel trusts your home network");

  const save = card.getByRole("button", { name: "Save", exact: true });
  const before = (await sets(request)).length;
  await save.click();
  await expect(page.locator("#crKeyMsg")).toHaveText("Paste the key first.");
  await key.fill("AIza-too-short");
  await save.click();
  await expect(page.locator("#crKeyMsg")).toHaveText("A YouTube key is 39 letters and numbers starting with AIza. Copy it again from Google Cloud.");
  await key.fill("GOCSPX-" + "x".repeat(28));
  await save.click();
  await expect(page.locator("#crKeyMsg")).toHaveText("That's from an OAuth client, not an API key. Make an API key under Create credentials.");
  expect((await sets(request)).length).toBe(before);

  // Paste spaces go; the key travels in the body
  const k = crKey("Zq9_");
  await key.fill(" " + k + " ");
  const posted = page.waitForRequest((r) => r.url().includes("/gameday/set") && r.method() === "POST");
  await save.click();
  const req = await posted;
  expect(req.url()).not.toContain("AIza");
  expect(req.url()).toMatch(/\/gameday\/set$/);
  expect(req.headers()["content-type"]).toBe("application/x-www-form-urlencoded");
  expect(req.postData()).toBe("crytkey=" + k);
  await expectSet(request, { crytkey: k });
  await expect(page.locator("#toast")).toHaveText("YouTube key saved");
  await expect(key).toHaveValue("");
  await expect(page.locator("#crKeyMsg")).toBeHidden();
  await expect(page.locator("#crKeyNow")).toHaveText("Saved, ending in Zq9_.");
  await expect(page.locator("#crList .crrow > label")).toHaveText(["@apolloautomationYouTubeWaiting for its first check."]);
  expect(JSON.stringify(await deviceState(request))).not.toContain(k);

  // Removed the same way
  const gone = page.waitForRequest((r) => r.url().includes("/gameday/set") && r.method() === "POST");
  await card.getByRole("button", { name: "Remove", exact: true }).click();
  expect((await gone).postData()).toBe("crytkey=none");
  await expect(page.locator("#toast")).toHaveText("YouTube key removed");
  await expect(page.locator("#crKeyNow")).toHaveText("No key saved. YouTube accounts wait for one.");

  // A saved key the panel can't use
  await reset(request, { displays: CR_DISPLAYS, creators: { key: "short" } });
  await page.reload();
  await expect(page.locator("#crKeyNow")).toHaveText("The saved key isn't one the panel can use. Save it again.");
});

test("saving the same YouTube key again checks a channel the key's problem held", async ({ page, request }) => {
  await reset(request, { displays: CR_DISPLAYS, creators: { key: crKey("k3Fz"),
    list: [{ svc: "yt", handle: "@apolloautomation", st: "badkey", main: 10, ago: 7200 }] } });
  await page.goto("/");
  const card = page.locator("#crCard");
  await expect(page.locator("#crList .crst")).toHaveText("YouTube didn't accept the key. Copy it again from Google Cloud. "
    + "The panel tries again in an hour, or when you save the key again. Counts from 2 h ago.");
  await card.getByRole("textbox", { name: /^Key/ }).fill(crKey("k3Fz"));
  await card.getByRole("button", { name: "Save", exact: true }).click();
  await expectSet(request, { crytkey: crKey("k3Fz") });
  await expect(page.locator("#toast")).toHaveText("YouTube key saved");
  await expect(page.locator("#crList .crrow > label")).toHaveText(["@apolloautomationYouTube · 10 subscribersWaiting to be checked. Counts from 2 h ago."]);
});

test("Creator Stats goes on the panel, in the second area, and says when Idle display leaves it dark", async ({ page, request }) => {
  await reset(request, { displays: CR_DISPLAYS, panels: 2, rows: 2, creators: { list: CR_ACCOUNTS.slice(0, 1) } });
  await page.goto("/");
  const card = page.locator("#crCard");
  await card.getByRole("button", { name: "Show now" }).click();
  await expectSet(request, { display: "7" });
  await expect(page.locator("#toast")).toHaveText("Creator Stats is going on the panel");
  await expect(page.locator("#crNow")).toHaveText("On the panel now.");
  await expect(page.locator("#crSum")).toHaveText("1 of 6 · on the panel");
  await expect(page.getByRole("group", { name: "On the panel" }).getByRole("button", { name: "Creator Stats" }))
    .toHaveAttribute("aria-pressed", "true");
  await card.getByRole("button", { name: "Back to Scoreboard" }).click();
  await expectSet(request, { display: "0" });
  await expect(card.getByRole("button", { name: "Show now" })).toBeVisible();
  await expect(page.locator("#crAreaHint")).toHaveText("Puts Creator Stats in the bottom half while the main board shows something else.");
  await card.getByRole("button", { name: "Show there" }).click();
  await expectSet(request, { split: "12" });
  await expect(page.locator("#crNow")).toHaveText("In the bottom half now.");
  await expect(card.getByRole("button", { name: "Show there" })).toBeHidden();
  await expect(page.locator("#split")).toHaveValue("12");

  // Off or dim: nothing on it lights the panel
  await reset(request, { displays: CR_DISPLAYS, display: 7, idle: 4, idle_view: "clock", dark: true, creators: { list: [] } });
  await page.reload();
  const dark = "The panel stays dark while Creator Stats is on the main board: nothing there lights it.";
  await expect(page.locator("#crNow")).toHaveText("No accounts yet. Add one below. " + dark);
  await expect(page.locator("#idleNow")).toHaveText(dark);
  await expect(page.locator("#onPanelNow")).toHaveText(dark + " Tap one to switch the panel to it.");
  // The night hours' clock
  await reset(request, { displays: CR_DISPLAYS, display: 7, night_now: true, creators: { list: CR_ACCOUNTS.slice(0, 1) } });
  await page.reload();
  await expect(page.locator("#crNow")).toHaveText("The clock is up for the night hours, and Creator Stats comes back after them.");
});

test.describe("Creator Stats as an owner finds it", () => {
  test.use({ expand: false });

  test("the card starts open, Quick settings links to it, and it fits a 375 px phone", async ({ page, request }) => {
    await page.setViewportSize({ width: 375, height: 800 });
    await reset(request, { displays: CR_DISPLAYS, panels: 2, rows: 2, creators: { list: CR_ACCOUNTS, key: crKey("k3Fz") } });
    await page.goto("/");
    await expect(page.locator("#crCard")).toHaveJSProperty("open", true);
    const more = page.locator("#onPanelMore");
    await expect(more).toHaveText("Golf, NASCAR and Creator Stats settings, like who you follow and your accounts: "
      + "Golf card · NASCAR card · Creator Stats card");
    await page.locator("#crCard > summary").click();
    await expect(page.locator("#crCard")).toHaveJSProperty("open", false);
    await more.getByRole("link", { name: "Creator Stats card" }).click();
    await expect(page.locator("#crCard")).toHaveJSProperty("open", true);
    await expect(page.locator("#crCard > summary")).toBeInViewport();
    await page.locator("#crCard .howto summary").click();
    await expect(page.locator("#crCard .howto ol li")).toHaveCount(6);
    const wide = () => page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth);
    expect(await wide()).toBeLessThanOrEqual(0);
    // Creator Stats alone: its own words
    await reset(request, { displays: [ALL_DISPLAYS[0], CR_DISPLAYS[7]] });
    await page.reload();
    await expect(more).toHaveText("Creator Stats settings, like your accounts: Creator Stats card");
  });
});

// ---- Pulse Arcade -----------------------------------------------------------
const arcadePosts = async (request) =>
  (await (await request.get("/_log")).json()).filter((p) => p.path === "/gameday/action" && p.q.do === "arcade");

test("the arcade start shows only on a build that has the arcade", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#arcadeRow")).toBeVisible();
  await expect(page.locator("#arcadeGo")).toHaveText("Start");
  await expect(page.locator("#arcadeGo")).toBeEnabled();
  // scoreboard75 and the bar build send no "arcade"
  await reset(request, { arcade: null });
  await page.reload();
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
  await expect(page.locator("#arcadeRow")).toBeHidden();
  // Started from Home Assistant: no second press here
  await reset(request, { arcade: 1 });
  await page.reload();
  await expect(page.locator("#arcadeGo")).toHaveText("Starting");
  await expect(page.locator("#arcadeGo")).toBeDisabled();
});

test("cancelling the arcade start posts nothing", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#ip")).toHaveText("10.10.10.97");
  let asked = "";
  page.once("dialog", (d) => { asked = d.message(); d.dismiss(); });
  await page.locator("#arcadeGo").click();
  expect(asked).toContain("leaves Apollo Pulse");
  expect(asked).toContain("hold View or Share on the Xbox controller for 2 seconds");
  expect(asked).toContain("downloads about 5 MB and can take a minute");
  expect(asked).toContain("Note the panel's address first: 10.10.10.97.");
  await sleep(300);
  expect(await arcadePosts(request)).toEqual([]);
  await expect(page.locator("#arcadeGo")).toBeEnabled();
  await expect(page.locator("#gone")).toBeHidden();
});

test("the arcade starts once, says so, and the page comes back with Pulse", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  page.once("dialog", (d) => d.accept());
  await page.locator("#arcadeGo").click();
  await expect.poll(async () => (await arcadePosts(request)).length).toBe(1);
  await expect(page.locator("#arcadeGo")).toBeDisabled();
  await expect(page.locator("#arcadeGo")).toHaveText("Starting");
  await expect(page.locator("#gone")).toContainText("Starting the arcade");
  await page.locator("#arcadeGo").click({ force: true });
  await sleep(300);
  expect((await arcadePosts(request)).length).toBe(1);
  // The panel restarts into the arcade
  await reset(request, { arcade: 1 }, ["down"]);
  await expect(page.locator("#gone")).toContainText("The panel is running the arcade", { timeout: 10000 });
  await expect(page.locator("#gone")).toContainText("http://10.10.10.97/arcade/back");
  // Pulse is back: the page reloads
  await reset(request);
  await expect(page.locator("#gone")).toBeHidden({ timeout: 15000 });
  await expect(page.locator("#arcadeGo")).toHaveText("Start");
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
});

test("a start already running elsewhere keeps the button waiting", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  await expect(page.locator("#arcadeGo")).toBeEnabled();
  // Home Assistant pressed it; the page hasn't seen it yet
  await reset(request, { arcade: 1 });
  page.once("dialog", (d) => d.accept());
  await page.locator("#arcadeGo").click();
  await expect(page.locator("#toast")).toHaveText("The arcade is already starting");
  await expect(page.locator("#arcadeGo")).toBeDisabled();
  await expect(page.locator("#arcadeGo")).toHaveText("Starting");
  await expect(page.locator("#gone")).toContainText("Starting the arcade");
  await reset(request, { arcade: 1 }, ["down"]);
  await expect(page.locator("#gone")).toContainText("The panel is running the arcade", { timeout: 10000 });
});

test("an arcade download that fails leaves the page on Pulse", async ({ page, request }) => {
  await reset(request);
  await page.goto("/");
  page.once("dialog", (d) => d.accept());
  await page.locator("#arcadeGo").click();
  await expect(page.locator("#gone")).toContainText("Starting the arcade");
  // Pulse ran on and the start ended
  await reset(request, { arcade: 0 });
  await expect(page.locator("#toast")).toHaveText(/The arcade didn't start/, { timeout: 10000 });
  await expect(page.locator("#gone")).toBeHidden();
  await expect(page.locator("#arcadeGo")).toBeEnabled();
  await expect(page.locator("#conn")).toHaveClass(/\bon\b/);
});

test("a refused arcade start says why and lets the page go on", async ({ page, request }) => {
  await request.post("/_reset", { data: { arcade_refuse: "updating" } });
  await page.goto("/");
  page.once("dialog", (d) => d.accept());
  await page.locator("#arcadeGo").click();
  await expect(page.locator("#toast")).toHaveText("Not now: a Pulse update is installing. Try again in a few minutes.");
  await expect(page.locator("#arcadeGo")).toBeEnabled();
  await expect(page.locator("#gone")).toBeHidden();
  await request.post("/_reset", { data: { arcade_refuse: "unconfirmed" } });
  page.once("dialog", (d) => d.accept());
  await page.locator("#arcadeGo").click();
  await expect(page.locator("#toast")).toHaveText("Not now: Pulse just updated. Try again in a few minutes.");
});
