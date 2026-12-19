// Rules for launching the arcade firmware.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "health.h"

namespace espn {

// The arcade build's CONFIG_APP_PROJECT_VER starts with this.
static const char kArcadeMarker[] = "pulse-arcade";

// esp_app_desc_t::version, not always NUL terminated
inline bool arcade_image(const char *version, size_t len) {
  const size_t n = sizeof(kArcadeMarker) - 1;
  return version != nullptr && len >= n && memcmp(version, kArcadeMarker, n) == 0;
}

// Image start: header, segment header, esp_app_desc_t
static const size_t kArcadeHead = 0x50;

inline bool arcade_head(const uint8_t *b, size_t len) {
  if (b == nullptr || len < kArcadeHead || b[0] != 0xE9)
    return false;
  const uint32_t magic = b[0x20] | (b[0x21] << 8) | (b[0x22] << 16) | ((uint32_t) b[0x23] << 24);
  return magic == 0xABCD5432 && arcade_image(reinterpret_cast<const char *>(b + 0x30), 32);
}

// The .md5 file: 32 hex digits
inline bool md5_text(const char *s, size_t len) {
  if (s == nullptr || len < 32)
    return false;
  for (size_t i = 0; i < 32; i++) {
    const char c = s[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
      return false;
  }
  return true;
}

enum class ArcadeRefusal : uint8_t {
  NONE,
  UPDATING,     // a Pulse install is downloading
  UNCONFIRMED,  // this Pulse is new and not yet marked good
  BUSY,         // a launch is already under way
};

inline ArcadeRefusal arcade_refusal(bool installing, bool unconfirmed, bool busy) {
  if (busy)
    return ArcadeRefusal::BUSY;
  if (installing)
    return ArcadeRefusal::UPDATING;
  if (unconfirmed)
    return ArcadeRefusal::UNCONFIRMED;
  return ArcadeRefusal::NONE;
}

// The device page's 409 body; nullptr when free
inline const char *arcade_refusal_body(ArcadeRefusal r) {
  switch (r) {
    case ArcadeRefusal::UPDATING:
      return "{\"error\":\"updating\"}";
    case ArcadeRefusal::UNCONFIRMED:
      return "{\"error\":\"unconfirmed\"}";
    case ArcadeRefusal::BUSY:
      return "{\"error\":\"busy\"}";
    default:
      return nullptr;
  }
}

// Arcade crashes and watchdogs read as a restart
inline int arcade_start_reason(int reason, bool returned) {
  if (!returned)
    return reason;
  switch (reason) {
    case kResetPanic:
    case kResetIntWdt:
    case kResetTaskWdt:
    case kResetWdt:
    case kResetCpuLockup:
      return kResetSoftware;
    default:
      return reason;
  }
}

// Back from the arcade lights the panel
inline bool arcade_panel_off(const BootLog &log, int reason, bool returned) {
  return !returned && boot_log_panel_off(log, reason);
}

}  // namespace espn
