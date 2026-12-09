"""Host stand-in for lvgl_canvas_fx: its fireworks need ESP-IDF.

Same configuration as the real component; pause and resume do nothing,
so the fireworks canvas stays blank.
"""

import esphome.codegen as cg
from esphome.components import lvgl
import esphome.config_validation as cv
from esphome.const import CONF_ID

DEPENDENCIES = ["lvgl"]

ns = cg.esphome_ns.namespace("lvgl_canvas_fx")
LvglCanvasFx = ns.class_("LvglCanvasFx", cg.Component)

CONFIG_SCHEMA = cv.ensure_list(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(LvglCanvasFx),
            cv.Required("effect"): cv.string,
            cv.Required("canvas"): cv.use_id(lvgl.Widget),
            cv.Optional("fps", default=30.0): cv.float_range(min=1.0, max=240.0),
            cv.Optional("x", default=0): cv.int_range(min=0),
            cv.Optional("y", default=0): cv.int_range(min=0),
            cv.Optional("width", default=0): cv.int_range(min=0),
            cv.Optional("height", default=0): cv.int_range(min=0),
            cv.Optional("start_paused", default=False): cv.boolean,
        }
    )
)


async def to_code(config):
    for item in config:
        var = cg.new_Pvariable(item[CONF_ID])
        await cg.register_component(var, {})
