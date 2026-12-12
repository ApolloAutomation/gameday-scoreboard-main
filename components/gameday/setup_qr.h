// Connect addresses and join ticker; no ESPHome includes.
#pragma once

#include <cstdint>
#include <string>

namespace esphome::gameday {

// What follows the last dash: 2f6a70; empty without one
inline std::string hotspot_suffix(const std::string &app_name) {
  const size_t dash = app_name.rfind('-');
  return dash == std::string::npos ? std::string() : app_name.substr(dash + 1);
}

// The setup hotspot's name, "Apollo Pulse 2f6a70"
static const char *const kHotspotName = "Apollo Pulse";
inline std::string hotspot_ssid(const std::string &app_name) {
  return std::string(kHotspotName) + " " + hotspot_suffix(app_name);
}

// ESPHome's hotspot address, if the panel can't read it
static const char *const kHotspotIp = "192.168.4.1";

// Uppercase keeps any IPv4 address in 21x21
inline std::string connect_url(const std::string &ip) {
  if (ip.empty())
    return std::string();
  return "HTTP://" + ip;
}

// Only after a join with the start-up address on.
static const uint32_t kJoinTickerMs = 30 * 1000;

// Unsigned subtraction survives the millis() wrap; 0 is none.
inline bool join_ticker_on(uint32_t since_ms, uint32_t now_ms) {
  return since_ms != 0 && (uint32_t) (now_ms - since_ms) < kJoinTickerMs;
}

// IP first: some phones can't open .local names.
inline std::string join_ticker_text(const std::string &ip, const std::string &hostname) {
  if (ip.empty())
    return std::string();
  std::string out = "Open " + ip + " | ";
  if (!hostname.empty())
    out += hostname + ".local | ";
  return out;
}

// Which board layout carries the ticker (board_view.cpp).
enum class TickerHost : uint8_t { GAME, NO_GAME, BOARD };

// card: clock or leaderboard card; board: a leaderboard.
inline TickerHost ticker_host(bool no_game_screen, bool card, bool board, bool join_line) {
  if (card || (no_game_screen && join_line))
    return TickerHost::NO_GAME;
  return board ? TickerHost::BOARD : TickerHost::GAME;
}

}  // namespace esphome::gameday
