# The arcade launch button (firmware/pages/arcade.yaml)
import esphome.codegen as cg
from esphome.components import button
import esphome.config_validation as cv
from esphome.const import CONF_URL, ENTITY_CATEGORY_CONFIG

from . import GamedayComponent, gameday_ns

CONF_GAMEDAY_ID = "gameday_id"

ArcadeButton = gameday_ns.class_("ArcadeButton", button.Button)


def _url(value):
    value = cv.string(value)
    if value and not value.startswith(("http://", "https://")):
        raise cv.Invalid("url must start with http:// or https://")
    return value


CONFIG_SCHEMA = button.button_schema(
    ArcadeButton, icon="mdi:gamepad-variant", entity_category=ENTITY_CATEGORY_CONFIG
).extend(
    {
        cv.Required(CONF_GAMEDAY_ID): cv.use_id(GamedayComponent),
        cv.Optional(CONF_URL, default=""): _url,
    }
)


async def to_code(config):
    cg.add_define("USE_GAMEDAY_ARCADE")
    var = await button.new_button(config)
    gd = await cg.get_variable(config[CONF_GAMEDAY_ID])
    cg.add(var.set_gameday(gd))
    cg.add(gd.set_arcade(var))
    url = config[CONF_URL]
    cg.add(var.set_url(url, url + ".md5" if url else ""))
