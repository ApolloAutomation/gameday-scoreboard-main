// Arcade launch rules (arcade.h)
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "arcade.h"
#include "health.h"

using namespace espn;

namespace {

int checks = 0;
int failures = 0;

#define ACHECK(cond, ...)                         \
  do {                                            \
    checks++;                                     \
    if (!(cond)) {                                \
      failures++;                                 \
      printf("FAIL %s:%d: ", __FILE__, __LINE__); \
      printf(__VA_ARGS__);                        \
      printf("\n");                               \
    }                                             \
  } while (0)

// Image header, segment header, then esp_app_desc_t
const size_t kDescAt = 24 + 8;
const size_t kVersionAt = kDescAt + 16;
const size_t kVersionLen = 32;

std::vector<uint8_t> image_head(const char *version, const char *project) {
  std::vector<uint8_t> b(256, 0);
  b[0] = 0xE9;
  b[12] = 9;  // chip id 9 is the ESP32-S3
  const uint32_t magic = 0xABCD5432;
  memcpy(&b[kDescAt], &magic, 4);
  memcpy(&b[kVersionAt], version, strnlen(version, kVersionLen));
  memcpy(&b[kVersionAt + kVersionLen], project, strlen(project));
  return b;
}

bool is_arcade(const std::vector<uint8_t> &b) {
  return arcade_image(reinterpret_cast<const char *>(&b[kVersionAt]), kVersionLen);
}

void test_marker() {
  // Pulse images carry ESPHome or release versions
  ACHECK(!is_arcade(image_head("2026.10.2", "gameday")), "a Pulse image");
  ACHECK(!is_arcade(image_head("v2026.12.2-beta.328", "gameday")), "a Pulse beta");
  ACHECK(is_arcade(image_head("pulse-arcade-pad 0.2.0", "gameday")), "the game build");
  ACHECK(is_arcade(image_head("pulse-arcade-probe", "gameday")), "the probe build");
  ACHECK(is_arcade(image_head("pulse-arcade", "gameday")), "the bare marker");
  ACHECK(!is_arcade(image_head("pulse-arcad", "gameday")), "one letter short");
  ACHECK(!is_arcade(image_head("Pulse-arcade", "gameday")), "case matters");
  ACHECK(!is_arcade(image_head("", "pulse-arcade")), "project name isn't the marker");
  ACHECK(!is_arcade(image_head(" pulse-arcade", "gameday")), "prefix only");
  // All 32 bytes used, no terminator
  char full[kVersionLen];
  memset(full, 'x', sizeof(full));
  memcpy(full, "pulse-arcade", 12);
  std::vector<uint8_t> b = image_head("", "gameday");
  memcpy(&b[kVersionAt], full, sizeof(full));
  ACHECK(is_arcade(b), "unterminated version field");
  ACHECK(!arcade_image(nullptr, kVersionLen), "no field");
  ACHECK(!arcade_image("pulse-arcade", 11), "field shorter than the marker");
  // Erased flash reads 0xFF
  std::vector<uint8_t> erased(256, 0xFF);
  ACHECK(!is_arcade(erased), "an erased slot");
}

void test_head() {
  // The first bytes of a download, checked before writing
  ACHECK(arcade_head(image_head("pulse-arcade-doom 0.1.0", "x").data(), kArcadeHead), "a marked image");
  ACHECK(!arcade_head(image_head("2026.10.2", "gameday").data(), kArcadeHead), "a Pulse image");
  ACHECK(!arcade_head(image_head("pulse-arcade", "x").data(), kArcadeHead - 1), "too few bytes");
  ACHECK(!arcade_head(nullptr, kArcadeHead), "no bytes");
  std::vector<uint8_t> b = image_head("pulse-arcade", "x");
  b[0] = 0xE8;
  ACHECK(!arcade_head(b.data(), b.size()), "not an app image");
  b = image_head("pulse-arcade", "x");
  b[kDescAt] ^= 1;
  ACHECK(!arcade_head(b.data(), b.size()), "no app description");
  std::vector<uint8_t> page(256, 0);
  memcpy(page.data(), "<html>pulse-arcade", 18);
  ACHECK(!arcade_head(page.data(), page.size()), "an error page");
  ACHECK(kArcadeHead >= kVersionAt + kVersionLen, "head covers the version");
}

void test_md5_text() {
  ACHECK(md5_text("d41d8cd98f00b204e9800998ecf8427e", 32), "lower case");
  ACHECK(md5_text("D41D8CD98F00B204E9800998ECF8427E\n", 33), "upper case, newline after");
  ACHECK(!md5_text("<html><body>404 Not Found</body>", 32), "an error page");
  ACHECK(!md5_text("d41d8cd98f00b204e9800998ecf8427", 31), "one short");
  ACHECK(!md5_text("d41d8cd98f00b204e9800998ecf8427g", 32), "not hex");
  ACHECK(!md5_text(nullptr, 32), "nothing");
}

void test_refusal() {
  ACHECK(arcade_refusal(false, false, false) == ArcadeRefusal::NONE, "free to start");
  ACHECK(arcade_refusal(true, false, false) == ArcadeRefusal::UPDATING, "an update downloading");
  ACHECK(arcade_refusal(false, true, false) == ArcadeRefusal::UNCONFIRMED, "a fresh update not yet good");
  ACHECK(arcade_refusal(true, true, false) == ArcadeRefusal::UPDATING, "downloading wins over unconfirmed");
  ACHECK(arcade_refusal(true, true, true) == ArcadeRefusal::BUSY, "a launch under way");
  ACHECK(arcade_refusal(false, false, true) == ArcadeRefusal::BUSY, "a second press");
}

void test_refusal_body() {
  // POST /gameday/action?do=arcade answers 409 with these
  ACHECK(arcade_refusal_body(ArcadeRefusal::NONE) == nullptr, "free: no refusal");
  ACHECK(strcmp(arcade_refusal_body(ArcadeRefusal::BUSY), "{\"error\":\"busy\"}") == 0, "busy");
  ACHECK(strcmp(arcade_refusal_body(ArcadeRefusal::UPDATING), "{\"error\":\"updating\"}") == 0, "updating");
  ACHECK(strcmp(arcade_refusal_body(ArcadeRefusal::UNCONFIRMED), "{\"error\":\"unconfirmed\"}") == 0,
         "unconfirmed");
  // A second page press while the first runs
  ACHECK(arcade_refusal_body(arcade_refusal(false, false, true)) != nullptr, "second press refused");
}

void test_start_reason() {
  // Back from the arcade, as health.h then classifies it
  const struct {
    int reason;
    Restart back;
    Restart normal;
  } cases[] = {
      {kResetSoftware, Restart::RESTART, Restart::RESTART}, {kResetPanic, Restart::RESTART, Restart::CRASH},
      {kResetTaskWdt, Restart::RESTART, Restart::WATCHDOG}, {kResetIntWdt, Restart::RESTART, Restart::WATCHDOG},
      {kResetWdt, Restart::RESTART, Restart::WATCHDOG},     {kResetCpuLockup, Restart::RESTART, Restart::CRASH},
      {kResetPowerOn, Restart::POWER, Restart::POWER},      {kResetBrownout, Restart::BROWNOUT, Restart::BROWNOUT},
      {kResetUsb, Restart::USB, Restart::USB},
  };
  for (const auto &c : cases) {
    ACHECK(classify_restart(arcade_start_reason(c.reason, true), false, false) == c.back, "back, reason %d",
           c.reason);
    ACHECK(classify_restart(arcade_start_reason(c.reason, false), false, false) == c.normal, "normal, reason %d",
           c.reason);
  }
  // Clobbered boot log: no planned flag, still a restart
  BootLog log{};
  ACHECK(boot_log_start(log, arcade_start_reason(kResetPanic, true), 7, 0) == Restart::RESTART, "no fault kept");
  ACHECK(log.fault == 0, "fault stays empty");
  // Switched off, then the arcade: back lit
  BootLog off{};
  boot_log_start(off, kResetPowerOn, 7, 0);
  boot_log_panel(off, false);
  for (int r : {kResetSoftware, kResetPanic, kResetTaskWdt, kResetWdt}) {
    ACHECK(!arcade_panel_off(off, arcade_start_reason(r, true), true), "arcade back lit, reason %d", r);
    ACHECK(arcade_panel_off(off, arcade_start_reason(r, false), false), "kept off, reason %d", r);
  }
  ACHECK(!arcade_panel_off(off, kResetPowerOn, false), "plugged in lit");
}

}  // namespace

int run_arcade_tests(int &total_checks) {
  test_marker();
  test_head();
  test_md5_text();
  test_refusal();
  test_refusal_body();
  test_start_reason();
  total_checks += checks;
  printf("arcade: %d checks, %d failures\n", checks, failures);
  return failures;
}
