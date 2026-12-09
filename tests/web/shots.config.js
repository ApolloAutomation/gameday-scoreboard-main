// Docs screenshots of the device page (npm run shots)
// SHOTS_DIR sets the output folder, default shots-out
// Playwright's Chromium, else system Chrome; SHOTS_CHANNEL overrides
const fs = require("fs");
const { defineConfig } = require("@playwright/test");

const PORT = Number(process.env.MOCK_PORT) || 8792;

const channel = () => {
  if (process.env.SHOTS_CHANNEL !== undefined) return process.env.SHOTS_CHANNEL || undefined;
  try {
    const exe = require("playwright-core").chromium.executablePath();
    if (exe && fs.existsSync(exe)) return undefined;
  } catch (_) {}
  return "chrome";
};

const common = {
  baseURL: `http://127.0.0.1:${PORT}`,
  browserName: "chromium",
  channel: channel(),
  timezoneId: "America/Chicago",
  locale: "en-US",
  deviceScaleFactor: 2,
};

module.exports = defineConfig({
  testDir: ".",
  testMatch: /.*\.shots\.js/,
  workers: 1, // one mock, one shared state
  reporter: "list",
  outputDir: "test-results/shots",
  projects: [
    { name: "desktop", use: { ...common, viewport: { width: 1100, height: 900 } } },
    { name: "phone", use: { ...common, viewport: { width: 390, height: 844 }, isMobile: true, hasTouch: true } },
  ],
  webServer: {
    command: `${process.env.PYTHON || (process.platform === "win32" ? "python" : "python3")} mock_device.py ${PORT}`,
    url: `http://127.0.0.1:${PORT}/gameday/state`,
    reuseExistingServer: false,
    timeout: 20000,
  },
});
