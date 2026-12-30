"""AXP192 power chip on the M5Stack Core2: powers the LCD, drives backlight and vibration."""

import esphome.codegen as cg
from esphome.components import i2c, output
import esphome.config_validation as cv
from esphome.const import CONF_ID

DEPENDENCIES = ["i2c"]

core2_power_ns = cg.esphome_ns.namespace("core2_power")
Core2Power = core2_power_ns.class_(
    "Core2Power", output.FloatOutput, cg.Component, i2c.I2CDevice
)

CONFIG_SCHEMA = (
    output.FLOAT_OUTPUT_SCHEMA.extend({cv.Required(CONF_ID): cv.declare_id(Core2Power)})
    .extend(cv.COMPONENT_SCHEMA)
    .extend(i2c.i2c_device_schema(0x34))
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await i2c.register_i2c_device(var, config)
    await output.register_output(var, config)
