// The racing track scene: venue shapes, cars by position
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "apps.h"
#include "circuits.h"
#include "px565.h"

namespace espn {

// A NASCAR venue's shape: a stylized class, not surveyed
enum class TrackShape : uint8_t { PAPERCLIP, OVAL, TRI, QUAD, D, EGG, TRIANGLE, BOX, SUPER, GLEN, SONOMA, STREET };
struct TrackVenue {
  const char *keys;  // words of ESPN's location, '|' between
  TrackShape shape;
  uint8_t aspect;    // width over height, in sixteenths
  const char *circuit;  // an F1 layout's key instead; "" none
};
extern const TrackVenue kTrackVenues[];
extern const size_t kTrackVenueCount;

// AppSky::track: 0 none, then F1 layouts, then venues
constexpr uint8_t kTrackF1 = 1, kTrackVenue = 64, kTrackGenericOval = 255;
uint8_t track_of_circuit(const CircuitInfo *c);
// ESPN's location ("Martinsville Speedway"); a plain oval when unknown.
uint8_t track_of_venue(const std::string &location);
// An F1 layout's outline runs clockwise on screen
bool track_clockwise(uint8_t track);
// A road or street course: drawn as a circuit
bool track_is_road(uint8_t track);

// AppSky::race: the state, then flags
enum : uint8_t {
  kTrackGreen = 0,
  kTrackYellow = 1,
  kTrackRed = 2,
  kTrackDone = 3,
  kTrackState = 3,
  kTrackPace = 4,    // one pace marker, no cars
  kTrackRev = 8,     // laps run against the outline's order
  kTrackByPos = 16,  // spaced by position, not by gap
};
// Cars a scene draws at most
constexpr int kTrackCars = (int) sizeof(AppSky::car) / sizeof(AppSky::car[0]);

// Car i's distance behind the leader, in track pixels.
int track_car_back(const AppSky &s, int i, int length);
// Cars drawn: the queue never rings the track
int track_cars_shown(const AppSky &s, int length);
// A lap's time at a track's length in pixels.
uint32_t track_lap_ms(const AppSky &s, int length);

// The still track between frames, from the heap.
struct TrackCache;
size_t track_cache_size();
// The scene at t ms; true when rebuilt
bool track_paint(Px565 &out, const AppSky &s, uint32_t t, TrackCache *cache);

}  // namespace espn
