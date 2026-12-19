// The button that starts the arcade firmware.
#pragma once

#include "esphome/core/defines.h"

#ifdef USE_GAMEDAY_ARCADE

#include "esphome/components/button/button.h"

#include "arcade.h"

namespace esphome::gameday {

class GamedayComponent;

class ArcadeButton : public button::Button {
 public:
  void set_gameday(GamedayComponent *gd) { this->gd_ = gd; }
  // Empty: only an image already in the spare slot
  void set_url(const char *url, const char *md5_url) {
    this->url_ = url;
    this->md5_url_ = md5_url;
  }
  // Why a press now would do nothing
  ::espn::ArcadeRefusal refusal() const;

 protected:
  void press_action() override;
  void download_();
  bool fetch_();

  GamedayComponent *gd_{nullptr};
  const char *url_{""};
  const char *md5_url_{""};
};

// A press is downloading or restarting
bool arcade_starting();

// This start follows a launch; read once, then cleared
bool arcade_returned();

// The slot marked invalid holds the arcade
bool arcade_last_invalid();

}  // namespace esphome::gameday

#endif
