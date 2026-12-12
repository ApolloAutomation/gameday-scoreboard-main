/* LVGL's qrcodegen.c built alone: make review */
#pragma once

#include <assert.h>

#define LV_USE_QRCODE 1
#define LV_LIMITS_INCLUDE <limits.h>
#define LV_STDBOOL_INCLUDE <stdbool.h>
#define LV_STDDEF_INCLUDE <stddef.h>
#define LV_STDINT_INCLUDE <stdint.h>
#define LV_ASSERT(c) assert(c)
