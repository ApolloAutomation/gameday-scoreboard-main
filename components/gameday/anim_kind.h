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
};
constexpr int kAnimKinds = 15;

// Golf's and NASCAR's own scenes (course_scene.cpp)
inline bool course_kind(AnimKind k) { return k >= AnimKind::GOLF_LEAD && k <= AnimKind::RACE_WIN; }

// AnimArgs.flags bits
constexpr uint8_t kAnimMirror = 1;  // the board's right team scored
constexpr uint8_t kAnimShort = 2;
constexpr uint8_t kAnimDeep = 4;
constexpr uint8_t kAnimTwoRun = 8;  // TWO_POINT: a run, not a pass

struct AnimArgs {
  AnimKind kind{AnimKind::NONE};
  int16_t dist{0};  // yards; 0 unknown
  uint8_t flags{0};
};

}  // namespace espn
