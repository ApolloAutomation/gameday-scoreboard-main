// Golf's and NASCAR's celebrations; pure, for tests
#pragma once

#include <cstdint>

#include "scene.h"

namespace espn {

uint32_t course_ms(AnimKind k);
// RACE_START's lights out; its caption waits for it
uint32_t course_out_ms();
// What moves at t; at most kSceneBoxes
int course_boxes(const Scene &sc, uint32_t t, PxBox *out);
// Background then art, inside p.clip only
void course_draw(Px565 &p, const Scene &sc, uint32_t t);

// For tests: the ball, car or cup at t
struct CoursePose {
  int16_t x{-1}, y{-1};  // ball or leading car, top left
  int16_t x2{-1};        // the other car
  int16_t deg{0};        // NASCAR's donuts: degrees turned
  bool shown{false};
};
CoursePose course_pose(const Scene &sc, uint32_t t);

}  // namespace espn
