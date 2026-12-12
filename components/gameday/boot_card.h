// The connect card's canvas on the start-up screen
#pragma once

#include "esphome/core/defines.h"

#ifdef USE_LVGL

#include <string>

#include "esphome/components/lvgl/lvgl_esphome.h"

#include "connect_card.h"

namespace esphome::gameday {

// Encodes HTTP://ip once; false means no code
bool boot_card_code(const std::string &ip);
// kind < 0: the code alone; shows it at box
bool boot_card_show(lv_obj_t *parent, const ::espn::PxBox &box, int kind, const std::string &suffix,
                    const std::string &ip);
void boot_card_hide();

}  // namespace esphome::gameday

#endif  // USE_LVGL
