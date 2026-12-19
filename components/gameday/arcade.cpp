#include "esphome/core/defines.h"

#ifdef USE_GAMEDAY_ARCADE

#include "arcade_button.h"

#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <strings.h>

#include <algorithm>

#include "esphome/components/http_request/http_request.h"
#include "esphome/components/md5/md5.h"
#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include "esphome/core/preferences.h"

#ifdef USE_UPDATE
#include "esphome/components/update/update_entity.h"
#endif

#include "arcade.h"
#include "gameday.h"
#include "psram_tasks.h"

namespace esphome::gameday {

static const char *const TAG = "gameday.arcade";

namespace {

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
int8_t s_returned = -1;
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
bool s_launching = false;

ESPPreferenceObject flag_pref() {
  return global_preferences->make_preference<uint8_t>(fnv1_hash("gameday_arcade_v1"));
}

void save_flag(uint8_t v) {
  flag_pref().save(&v);
  global_preferences->sync();
}

bool arcade_in(const esp_partition_t *p) {
  esp_app_desc_t d;
  return p != nullptr && esp_ota_get_partition_description(p, &d) == ESP_OK &&
         ::espn::arcade_image(d.version, sizeof(d.version));
}

// Boot already points at a checked arcade image
void start(const esp_partition_t *p) {
  ESP_LOGI(TAG, "Starting the arcade in %s", p->label);
  save_flag(1);
  App.safe_reboot();
}

}  // namespace

bool arcade_returned() {
  if (s_returned < 0) {
    uint8_t v = 0;
    s_returned = flag_pref().load(&v) && v == 1;
    if (s_returned)
      save_flag(0);
  }
  return s_returned == 1;
}

bool arcade_last_invalid() { return arcade_in(esp_ota_get_last_invalid_partition()); }

bool arcade_starting() { return s_launching; }

::espn::ArcadeRefusal ArcadeButton::refusal() const {
  bool installing = false;
#ifdef USE_UPDATE
  for (auto *u : App.get_updates())
    installing |= u->state == update::UPDATE_STATE_INSTALLING;
#endif
  esp_ota_img_states_t st;
  const bool unconfirmed =
      esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY;
  return ::espn::arcade_refusal(installing, unconfirmed, s_launching);
}

void ArcadeButton::press_action() {
  switch (this->refusal()) {
    case ::espn::ArcadeRefusal::NONE:
      break;
    case ::espn::ArcadeRefusal::UPDATING:
      ESP_LOGW(TAG, "Not starting: a Pulse update is installing");
      return;
    case ::espn::ArcadeRefusal::UNCONFIRMED:
      ESP_LOGW(TAG, "Not starting: Pulse update unconfirmed");
      return;
    case ::espn::ArcadeRefusal::BUSY:
      return;
  }
  const esp_partition_t *running = esp_ota_get_running_partition();
  const esp_partition_t *spare = esp_ota_get_next_update_partition(nullptr);
  if (spare == nullptr || spare == running) {
    ESP_LOGW(TAG, "No spare app slot");
    return;
  }
  // set_boot_partition checks the whole image first
  if (arcade_in(spare)) {
    if (esp_ota_set_boot_partition(spare) == ESP_OK) {
      s_launching = true;
      start(spare);
      return;
    }
    ESP_LOGW(TAG, "Arcade in %s damaged", spare->label);
  }
  if (this->url_[0] == '\0') {
    ESP_LOGW(TAG, "No arcade image or address");
    return;
  }
  s_launching = true;
  // Out of the API handler, as update installs do
  App.scheduler.set_timeout(this, 0, [this]() { this->download_(); });
}

// As an install's quiet wait (update_state_changed_)
void GamedayComponent::arcade_hold(bool on) {
  if (!on) {
    this->install_hold_end_();
    return;
  }
  this->install_hold_ = true;
  this->logos_.pause(true);
  const uint32_t t0 = millis();
  while (((this->busy_ && !this->job_done_) || this->logos_.busy() ||
          (this->worker_gave_up_ms_ != 0 && PsramTasks::running(this->worker_id_))) &&
         millis() - t0 < 25 * 1000) {
    App.feed_wdt();
    delay(20);
  }
}

void ArcadeButton::download_() {
  ESP_LOGI(TAG, "Downloading %s", this->url_);
  this->gd_->arcade_hold(true);
  if (this->fetch_())
    return;
  // Still here: nothing boots it, Pulse runs on
  this->gd_->arcade_hold(false);
  s_launching = false;
  ESP_LOGW(TAG, "Arcade download failed");
}

// Exactly n bytes, or false
static bool read_n(http_request::HttpContainer *c, uint8_t *b, size_t n, uint32_t timeout) {
  const size_t before = c->get_bytes_read();
  return http_request::http_read_fully(c, b, n, n, timeout).status == http_request::HttpReadStatus::OK &&
         c->get_bytes_read() - before == n;
}

// True once restarting into the arcade
bool ArcadeButton::fetch_() {
  http_request::HttpRequestComponent *http = this->gd_->arcade_http();
  const uint32_t timeout = http->get_timeout();
  char want[32];
  auto c = http->get(this->md5_url_);
  if (c == nullptr)
    return false;
  const bool md5_ok = c->status_code == http_request::HTTP_STATUS_OK && read_n(c.get(), (uint8_t *) want, 32, timeout);
  c->end();
  if (!md5_ok || !::espn::md5_text(want, 32))
    return false;
  const esp_partition_t *spare = esp_ota_get_next_update_partition(nullptr);
  if (spare == nullptr)
    return false;
  c = http->get(this->url_);
  if (c == nullptr)
    return false;
  size_t left = c->content_length;
  uint8_t buf[256];
  // Checked before anything is written
  if (c->status_code != http_request::HTTP_STATUS_OK || left <= ::espn::kArcadeHead || left > spare->size ||
      !read_n(c.get(), buf, ::espn::kArcadeHead, timeout) || !::espn::arcade_head(buf, ::espn::kArcadeHead)) {
    ESP_LOGW(TAG, "Not an arcade image");
    c->end();
    return false;
  }
  esp_ota_handle_t h = 0;
  esp_err_t err = esp_ota_begin(spare, OTA_WITH_SEQUENTIAL_WRITES, &h);
  if (err != ESP_OK) {
    c->end();
    return false;
  }
  md5::MD5Digest md5;
  md5.init();
  size_t k = ::espn::kArcadeHead;
  for (;;) {
    md5.add(buf, k);
    err = esp_ota_write(h, buf, k);
    left -= k;
    if (err != ESP_OK || left == 0)
      break;
    k = std::min(left, sizeof(buf));
    if (!read_n(c.get(), buf, k, timeout)) {
      err = ESP_FAIL;
      break;
    }
  }
  c->end();
  char got[33];
  md5.calculate();
  md5.get_hex(got);
  if (err != ESP_OK || strncasecmp(got, want, 32) != 0) {
    esp_ota_abort(h);
    return false;
  }
  // Full image check, then the marker again
  if (esp_ota_end(h) != ESP_OK || !arcade_in(spare) || esp_ota_set_boot_partition(spare) != ESP_OK)
    return false;
  start(spare);
  return true;
}

}  // namespace esphome::gameday

#endif
