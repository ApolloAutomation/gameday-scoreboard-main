"""Host-only stand-in for the gameday component behind the scoreboard page.

It answers the page's scripts (split_area, sizes, board_fields), feeds the
firmware's board_draw and area_draw with fixtures, and writes what LVGL drew.
"""

import esphome.codegen as cg
from esphome.components import display
import esphome.config_validation as cv
from esphome.const import CONF_ID, PLATFORM_HOST

DEPENDENCIES = ["lvgl"]
AUTO_LOAD = ["display"]

CONF_DISPLAY_ID = "display_id"
CONF_RUN = "run"
CONF_TESTS_DIR = "tests_dir"
CONF_GAMEDAY_DIR = "gameday_dir"

board_host_ns = cg.esphome_ns.namespace("board_host")
BoardHost = board_host_ns.class_("BoardHost", cg.Component)
MemDisplay = board_host_ns.class_("MemDisplay", display.DisplayBuffer)

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(BoardHost),
            cv.Required(CONF_DISPLAY_ID): cv.use_id(MemDisplay),
            cv.Required(CONF_RUN): cv.lambda_,
            cv.Required(CONF_TESTS_DIR): cv.string,
            cv.Required(CONF_GAMEDAY_DIR): cv.string,
        }
    ).extend(cv.COMPONENT_SCHEMA),
    cv.only_on(PLATFORM_HOST),
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_display(await cg.get_variable(config[CONF_DISPLAY_ID])))
    run = await cg.process_lambda(config[CONF_RUN], [(cg.std_string, "x")], return_type=cg.void)
    cg.add(var.set_runner(run))
    # The firmware's recolor marker (components/gameday/__init__.py)
    cg.add_build_flag('-DLV_TXT_COLOR_CMD=\\"`\\"')
    # Stub ESP-IDF headers, the view code's headers, ArduinoJson
    cg.add_build_flag(f"-I{config[CONF_TESTS_DIR]}/board_host/stub")
    cg.add_build_flag(f"-I{config[CONF_GAMEDAY_DIR]}")
    cg.add_build_flag(f"-I{config[CONF_TESTS_DIR]}")
    cg.add_define("BOARD_HOST_TESTS", config[CONF_TESTS_DIR])
