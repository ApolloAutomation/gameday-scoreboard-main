#include "boot_card.h"

#ifdef USE_LVGL

#include <cstring>

#include <esp_heap_caps.h>

namespace esphome::gameday {

namespace {

// In PSRAM, with the code it shows
struct CardMem {
  uint16_t px[kDogSize * kDogSize];
  uint8_t qr[kCodeBufLen], tmp[kCodeBufLen];
  char ip[kCardIpLen];
  bool ok;
  uint32_t painted;
};

lv_obj_t *canvas = nullptr;
CardMem *mem = nullptr;

bool card_mem() {
  if (mem == nullptr) {
    mem = static_cast<CardMem *>(heap_caps_calloc(1, sizeof(CardMem), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  }
  return mem != nullptr;
}

uint32_t card_key(const ::espn::PxBox &box, int kind, const std::string &suffix, const std::string &ip,
                  bool code) {
  uint32_t h = 2166136261u;
  auto mix = [&h](uint32_t v) { h = (h ^ v) * 16777619u; };
  mix((uint32_t) (kind + 1));
  mix((uint32_t) box.w << 16 | (uint16_t) box.h);
  mix(code);
  for (char c : suffix)
    mix((uint8_t) c);
  mix(0);
  for (char c : ip)
    mix((uint8_t) c);
  return h;
}

}  // namespace

bool boot_card_code(const std::string &ip) {
  if (!card_mem())
    return false;
  if (ip.size() < sizeof(mem->ip) && strcmp(mem->ip, ip.c_str()) == 0)
    return mem->ok;
  mem->ok = connect_qr(ip, mem->qr, mem->tmp);
  // Too long to keep: encoded again next time
  if (ip.size() < sizeof(mem->ip))
    strcpy(mem->ip, ip.c_str());
  else
    mem->ip[0] = 0;
  return mem->ok;
}

bool boot_card_show(lv_obj_t *parent, const ::espn::PxBox &box, int kind, const std::string &suffix,
                    const std::string &ip) {
  if (box.w > kDogSize || box.h > kDogSize || !card_mem())
    return false;
  // Only the code encoded for this ip
  const bool code = mem->ok && !ip.empty() && strcmp(mem->ip, ip.c_str()) == 0;
  const uint32_t key = card_key(box, kind, suffix, ip, code);
  const bool fresh = canvas == nullptr;
  if (fresh) {
    canvas = lv_canvas_create(parent);
    lv_obj_remove_flag(canvas, (lv_obj_flag_t) (LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
  }
  if (fresh || key != mem->painted) {
    ::espn::Px565 p;
    p.px = mem->px;
    p.w = p.stride = box.w;
    p.h = box.h;
    p.clip = ::espn::PxBox{0, 0, box.w, box.h};
    paint_connect(p, kind, suffix, ip, code ? mem->qr : nullptr);
    mem->painted = key;
    lv_canvas_set_buffer(canvas, mem->px, box.w, box.h, LV_COLOR_FORMAT_RGB565);
    lv_obj_invalidate(canvas);
  }
  if (lv_obj_get_x(canvas) != box.x || lv_obj_get_y(canvas) != box.y)
    lv_obj_set_pos(canvas, box.x, box.y);
  if (lv_obj_has_flag(canvas, LV_OBJ_FLAG_HIDDEN))
    lv_obj_remove_flag(canvas, LV_OBJ_FLAG_HIDDEN);
  return true;
}

void boot_card_hide() {
  if (canvas != nullptr && !lv_obj_has_flag(canvas, LV_OBJ_FLAG_HIDDEN))
    lv_obj_add_flag(canvas, LV_OBJ_FLAG_HIDDEN);
}

}  // namespace esphome::gameday

#endif  // USE_LVGL
