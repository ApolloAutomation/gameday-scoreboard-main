// Installer screenshots for the M-1 install guide
// node installer_shots.js <installer-copy> <out-dir>
// Real install dialog, stand-in port and client
// Then run scripts/build_install_walkthrough.py --shots-dir
const fs = require("fs");
const http = require("http");
const path = require("path");
const { chromium } = require("@playwright/test");

const MANIFEST = "https://apolloautomation.github.io/gameday-scoreboard-main/firmware/moonhub75/manifest.json";
const NAME = "Apollo Automation Pulse";
// The repo's own version, unless PULSE_VERSION is set
function repoVersion() {
  const yaml = fs.readFileSync(path.join(__dirname, "..", "..", "firmware", "gameday-common.yaml"), "utf8");
  const m = yaml.match(/^  version: "([^"]+)"/m);
  if (!m) throw new Error("no version in firmware/gameday-common.yaml");
  return m[1];
}
const VERSION = process.env.PULSE_VERSION || repoVersion();
const NETWORKS = [
  { name: "Home WiFi", secured: true, rssi: -48 },
  { name: "Upstairs WiFi", secured: true, rssi: -63 },
  { name: "Neighbor WiFi", secured: true, rssi: -79 },
];
const TYPES = {
  ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".json": "application/json",
  ".png": "image/png", ".jpg": "image/jpeg", ".svg": "image/svg+xml", ".mp4": "video/mp4",
};

function serve(dir) {
  const server = http.createServer((req, res) => {
    let p = decodeURIComponent(new URL(req.url, "http://x").pathname);
    if (p.endsWith("/")) p += "index.html";
    const file = path.join(dir, p);
    if (!file.startsWith(dir) || !fs.existsSync(file) || fs.statSync(file).isDirectory()) {
      res.writeHead(404).end();
      return;
    }
    res.writeHead(200, { "Content-Type": TYPES[path.extname(file)] || "application/octet-stream" });
    fs.createReadStream(file).pipe(res);
  });
  return new Promise((ok) => server.listen(0, "127.0.0.1", () => ok(server)));
}

async function shot(page, locator, file, pad = 0, until = null) {
  const box = await locator.boundingBox();
  if (until) {
    const end = await until.boundingBox();
    box.height = end.y + end.height - box.y;
  }
  const vp = page.viewportSize();
  const x = Math.max(0, box.x - pad), y = Math.max(0, box.y - pad);
  await page.screenshot({
    path: file,
    clip: { x, y, width: Math.min(vp.width - x, box.width + 2 * pad), height: box.height + 2 * pad },
  });
  console.log("wrote", file);
}

async function main() {
  const [installerDir, outDir] = process.argv.slice(2).map((p) => p && path.resolve(p));
  if (!installerDir || !outDir) throw new Error("usage: node installer_shots.js <installer-dir> <out-dir>");
  fs.mkdirSync(outDir, { recursive: true });
  const dialogJs = fs.readdirSync(path.join(installerDir, "vendor", "esp-web-tools"))
    .find((f) => /^install-dialog-.*\.js$/.test(f));

  const live = await (await fetch(MANIFEST)).json();
  const manifest = { ...live, name: NAME, version: VERSION };

  const installer = await serve(installerDir);
  const browser = await chromium.launch({ channel: process.env.SHOTS_CHANNEL || "chrome" });
  const context = await browser.newContext({
    viewport: { width: 1100, height: 1000 },
    deviceScaleFactor: 2,
    colorScheme: "light",
    locale: "en-US",
  });
  await context.route(MANIFEST, (r) => r.fulfill({ json: manifest }));
  await context.route("https://api.github.com/**", (r) => r.fulfill({ status: 404, body: "" }));
  await context.route("https://raw.githubusercontent.com/**", (r) => r.fulfill({ status: 404, body: "" }));
  const page = await context.newPage();
  page.on("pageerror", (e) => console.error("page error:", e.message));

  // The M-1 page with Apollo Automation Pulse picked
  const base = `http://127.0.0.1:${installer.address().port}`;
  // Narrower, so the choices read at docs width
  await page.setViewportSize({ width: 900, height: 1000 });
  await page.goto(`${base}/#/m-1`);
  await page.getByRole("button", { name: `${NAME} (formerly Game Day Scoreboard, Rev6 only)` }).click();
  await page.locator(".release-notes").filter({ hasText: VERSION }).waitFor();
  const steps = page.locator("section.step");
  await shot(page, steps.nth(0), path.join(outDir, "installer-pick-firmware.png"), 12);
  // Narrower, so the button reads at docs width
  await page.setViewportSize({ width: 640, height: 1000 });
  await page.waitForTimeout(500);
  await shot(page, steps.nth(1), path.join(outDir, "installer-connect-button.png"), 12);
  await page.setViewportSize({ width: 1100, height: 1000 });
  await page.evaluate(() => window.scrollTo(0, 0));
  await page.waitForTimeout(500);

  // The real dialog, opened without a port picker
  await page.evaluate(async ({ js, manifestPath, manifest, networks }) => {
    await import(`/vendor/esp-web-tools/${js}`);
    const d = document.createElement("ewt-install-dialog");
    d._initialize = async () => {};
    d.port = { readable: {}, writable: {}, open: async () => {}, close: async () => {} };
    d.manifestPath = manifestPath;
    d._manifest = manifest;
    d._client = null;
    d._state = "DASHBOARD";
    window.__client = {
      state: 2, error: 0, nextUrl: undefined,
      scan: async () => networks,
      addEventListener() {}, removeEventListener() {}, close: async () => {},
    };
    window.__dialog = d;
    document.body.appendChild(d);
    await d.updateComplete;
  }, { js: dialogJs, manifestPath: MANIFEST, manifest, networks: NETWORKS });

  const box = page.locator("ewt-install-dialog ew-dialog dialog");
  const settle = () => page.waitForTimeout(1500);
  const set = (fn, arg) => page.evaluate(async ([f, a]) => {
    const d = window.__dialog;
    await new Function("d", "c", "a", f)(d, window.__client, a);
    await d.updateComplete;
  }, [fn, arg]);

  await settle();
  await shot(page, box, path.join(outDir, "installer-dashboard.png"), 20);

  await set(`d._state = "INSTALL";`);
  await set(`d._installErase = true;`);
  await settle();
  await shot(page, box, path.join(outDir, "installer-confirm.png"), 20);

  await set(`d._installConfirmed = true;
    d._installState = { state: "writing", chipFamily: "ESP32-S3", details: { percentage: 40, bytesWritten: 0, bytesTotal: 0 } };`);
  await settle();
  await shot(page, box, path.join(outDir, "installer-progress.png"), 20);

  await set(`d._client = c; d._installState = { state: "finished", chipFamily: "ESP32-S3", details: {} };`);
  await settle();
  await shot(page, box, path.join(outDir, "installer-complete.png"), 20);

  await set(`d._state = "PROVISION";`);
  await page.waitForFunction(() => window.__dialog._ssids && !window.__dialog._busy);
  await settle();
  await page.evaluate(() => document.activeElement && document.activeElement.blur());
  await shot(page, box, path.join(outDir, "installer-wifi.png"), 20);

  await set(`c.state = 4; c.nextUrl = "http://192.168.1.50/"; d.requestUpdate();`);
  await settle();
  await shot(page, box, path.join(outDir, "installer-connected.png"), 20);

  await browser.close();
  installer.close();
}

main().catch((e) => {
  console.error(e);
  process.exit(1);
});
