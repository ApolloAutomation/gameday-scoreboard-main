// F1's and NASCAR's shared band, bars and track box
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "apps.h"
#include "track.h"

namespace espn {

// The band's look by the race's state (track.h)
struct RaceBandLook {
  uint32_t accent, fill, title, status;
};
RaceBandLook race_band_look(uint8_t state, bool race);
// Band and accent, lit by laps; titled 128 wide up
// race false: another card's plain band.
void race_band(AppFrame &out, int w, const std::string &title, const std::string &status, uint8_t state, bool race,
               int lap, int laps);

// One racing row as drawn
struct RaceLine {
  std::string pos, name, value, detail;
  uint32_t bar{0};  // the team's or maker's color, 0 none
  uint32_t name_color{0xFFFFFF}, value_color{0xA0A0A0}, detail_color{0xA0A0A0};
};
// Narrow 64 wide columns, or the 128 wide table
void race_rows(AppFrame &out, const std::vector<RaceLine> &rows, int x, int y0, int pitch, int w, bool narrow);

// Where LIVE's track and rows go at a size
struct RaceLayout {
  AppBox scene;     // w 0: none
  int16_t rows_x{0}, rows_y{8}, rows_w{64}, pitch{8};
  uint8_t rows{6};
  bool narrow{true};
  int16_t bars_x{0};  // gap bars' column (256 wide F1); 0 none
};
// scene: the track wanted; f1 kept for its callers
RaceLayout race_layout(int w, int h, bool scene, bool f1);
// Bars at L.bars_x, each against the largest value
void race_gap_bars(AppFrame &out, const RaceLayout &L, const int32_t *v, const uint32_t *colors, size_t n);
// One panel's LIVE track turn: 6 of 20 s
bool race_track_turn(int64_t now);
// Seconds until that turn changes
uint32_t race_turn_left(int64_t now);

// The track scene in box, cars by colour, leader first
void race_sky(AppSky &k, AppBox box, uint8_t track, uint8_t race, const uint32_t *colors, const uint8_t *gaps,
              int cars, uint16_t follow, const char *seed, int64_t now);
// "+13.078" or "+1:20.588" in hundredths; -1 none
int32_t race_gap_cs(const char *gap);
// NASCAR's car number badge; key the number
size_t nascar_badge_url(const char *key, uint8_t kind, uint8_t k, char *out, size_t n);
// A fetched logo; alt words show until it draws
void race_logo(AppFrame &out, int x, int y, int px, AppIconUrl url, const char *key, uint8_t kind,
               esphome::gameday::BoardFont f, uint32_t color, const std::string &alt);
// A maker's color: Chevrolet, Ford, Toyota; gray otherwise
uint32_t nascar_make_color(uint8_t make);
// "Chevrolet" is 1, "Ford" 2, "Toyota" 3, else 0
uint8_t nascar_make_of(const std::string &manufacturer);

}  // namespace espn
