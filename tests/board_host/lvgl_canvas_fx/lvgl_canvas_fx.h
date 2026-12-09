// Host stand-in: no fireworks
#pragma once

#include "esphome/core/component.h"

namespace esphome::lvgl_canvas_fx {

class LvglCanvasFx : public Component {
 public:
  void pause() {}
  void resume() {}
};

}  // namespace esphome::lvgl_canvas_fx
