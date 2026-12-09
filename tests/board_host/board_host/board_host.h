// Host stand-in for the scoreboard page's component
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "esphome/components/display/display_buffer.h"
#include "esphome/core/component.h"

// What the page's lambdas reach through gameday.h
#include "board_layout.h"
#include "board_view.h"
#include "scroll_speed.h"
#include "split.h"
#include "update_fields.h"

namespace esphome::board_host {

// The board's pixels, RGB565, sized by BOARD_W and BOARD_H
class MemDisplay : public display::DisplayBuffer {
 public:
  MemDisplay();
  void setup() override;
  void update() override {}
  display::DisplayType get_display_type() override { return display::DISPLAY_TYPE_COLOR; }
  void draw_pixels_at(int x_start, int y_start, int w, int h, const uint8_t *ptr, display::ColorOrder order,
                      display::ColorBitness bitness, bool big_endian, int x_offset, int y_offset, int x_pad) override;
  const uint16_t *pixels() const { return this->px_.data(); }
  int width() const { return this->w_; }
  int height() const { return this->h_; }

 protected:
  void draw_absolute_pixel_internal(int x, int y, Color color) override;
  int get_width_internal() override { return this->w_; }
  int get_height_internal() override { return this->h_; }
  int w_{64}, h_{64};
  std::vector<uint16_t> px_;
};

// One picture: the board's fields, and the second area's
struct Shot {
  gameday::UpdateFields main;
  uint8_t show{0};  // ::espn::SplitShow; 0 no second area
  ::espn::AreaView view{::espn::AreaView::NONE};
  gameday::UpdateFields area;
  int frames{1};       // more than one: a GIF at kFrameMs
};

class BoardHost : public Component {
 public:
  void set_runner(std::function<void(std::string)> run) { this->run_ = std::move(run); }
  void set_display(MemDisplay *d) { this->display_ = d; }
  void setup() override;
  void loop() override;
  float get_setup_priority() const override { return setup_priority::LATE; }

  // What the page's scripts ask the gameday component
  ::espn::SplitArea split_area() const { return this->area_; }
  gameday::Sizes sizes() const { return {}; }
  const gameday::UpdateFields &board_fields() const { return this->shot_.main; }
  void redraw_area();
  void show_logos();
  bool clock_large() const { return false; }

 protected:
  void draw_();
  bool save_(const std::string &path);
  std::function<void(std::string)> run_;
  MemDisplay *display_{nullptr};
  ::espn::SplitArea area_{};
  Shot shot_;
  std::string name_, out_;
  int loops_{0};
};

}  // namespace esphome::board_host
