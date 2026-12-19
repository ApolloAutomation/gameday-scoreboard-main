// Which play animation: the kinds and their arguments
#pragma once

#include <cstdint>

namespace espn {

enum class AnimKind : uint8_t {
  NONE,
  TD_PASS,
  TD_RUN,
  TD_RETURN,
  FIELD_GOAL,
  HOME_RUN,
  SOCCER_GOAL,
  HOCKEY_GOAL,
  EXTRA_POINT,
  TWO_POINT,
  GOLF_LEAD,
  GOLF_BIRDIE,
  GOLF_WIN,
  RACE_PASS,
  RACE_WIN,
  RACE_START,  // F1's five red lights go out
  RACE_FLAG,   // a flag waves: dist is a RaceFlag
};
constexpr int kAnimKinds = 17;

// Golf's, NASCAR's and F1's own scenes (course_scene.cpp)
inline bool course_kind(AnimKind k) { return k >= AnimKind::GOLF_LEAD && k <= AnimKind::RACE_FLAG; }
enum RaceFlag : int16_t { kWaveGreen = 0, kWaveYellow = 1, kWaveRed = 2 };

// AnimArgs.flags bits
constexpr uint8_t kAnimMirror = 1;  // the board's right team scored
constexpr uint8_t kAnimShort = 2;
constexpr uint8_t kAnimDeep = 4;
constexpr uint8_t kAnimTwoRun = 8;  // TWO_POINT: a run, not a pass
constexpr uint8_t kAnimOpen = 64;   // racing: the open-wheel car

struct AnimArgs {
  AnimKind kind{AnimKind::NONE};
  int16_t dist{0};  // yards; 0 unknown
  uint8_t flags{0};
};

}  // namespace espn
