import esphome.codegen as cg
from esphome.components import output, sensor
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_OUTPUT

DEPENDENCIES = ["output", "sensor"]

CONF_FANS = "fans"
CONF_RPM_SENSOR = "rpm_sensor"
CONF_RANK = "rank"
CONF_FANS_DETECTED = "fans_detected"

MAX_FANS = 4

# Fully qualified: generated main.cpp has `using namespace esphome;`, so a bare
# `cr_fans::` would be ambiguous with the hardware-free `::cr_fans::logic` core.
cr_fans_ns = cg.global_ns.namespace("esphome").namespace("cr_fans")
CrFans = cr_fans_ns.class_("CrFans", cg.Component)

FAN_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_OUTPUT): cv.use_id(output.FloatOutput),
        cv.Required(CONF_RPM_SENSOR): cv.use_id(sensor.Sensor),
        cv.Optional(CONF_RANK): sensor.sensor_schema(
            icon="mdi:sort-numeric-ascending",
            accuracy_decimals=0,
        ),
    }
)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(CrFans),
        cv.Required(CONF_FANS): cv.All(
            cv.ensure_list(FAN_SCHEMA), cv.Length(min=1, max=MAX_FANS)
        ),
        cv.Optional(CONF_FANS_DETECTED): sensor.sensor_schema(
            icon="mdi:fan",
            accuracy_decimals=0,
        ),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)

    for fan in config[CONF_FANS]:
        out = await cg.get_variable(fan[CONF_OUTPUT])
        rpm = await cg.get_variable(fan[CONF_RPM_SENSOR])
        rank = cg.nullptr
        if CONF_RANK in fan:
            rank = await sensor.new_sensor(fan[CONF_RANK])
        cg.add(var.add_fan(out, rpm, rank))

    if CONF_FANS_DETECTED in config:
        sens = await sensor.new_sensor(config[CONF_FANS_DETECTED])
        cg.add(var.set_fans_detected_sensor(sens))
