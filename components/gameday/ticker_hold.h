// A live ticker keeps its line until the pass ends
#pragma once

#include <cstdint>
#include <string>

namespace espn {

// The ticker label's scroll, measured by the board view
struct TickerPass {
  uint32_t pass_ms{0};   // one loop; 0 when the line fits
  uint32_t early_ms{0};  // still near the start: rewrite freely
};

struct TickerHold {
  std::string text;    // the line up now
  std::string narrow;  // its narrow area version
  std::string event;
  uint32_t since{0};  // millis() it went up
  bool live{false};

  // True: next is the old line for wait ms
  bool take(bool live_next, const std::string &event_next, std::string &next, uint32_t now, const TickerPass &p,
            uint32_t &wait) {
    wait = 0;
    if (next == this->text) {
      this->live = live_next;
      return false;
    }
    const uint32_t up = now - this->since;
    const bool same_game = live_next && this->live && event_next == this->event;
    if (same_game && p.pass_ms > 0 && up >= p.early_ms && up < p.pass_ms) {
      wait = p.pass_ms - up;
      next = this->text;
      return true;
    }
    this->text = next;
    this->event = event_next;
    this->live = live_next;
    this->since = now;
    return false;
  }
};

}  // namespace espn
