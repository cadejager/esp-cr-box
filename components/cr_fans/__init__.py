import esphome.codegen as cg
from esphome.components import output, sensor
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_OUTPUT, ENTITY_CATEGORY_DIAGNOSTIC

DEPENDENCIES = ["output", "sensor"]

CONF_FANS = "fans"
CONF_RPM_SENSOR = "rpm_sensor"
CONF_RANK = "rank"
CONF_FANS_DETECTED = "fans_detected"
CONF_DUTY = "duty"
CONF_FAN_RPM = "fan_rpm"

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
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        # PWM duty actually sent to the fan, in percent.
        cv.Optional(CONF_DUTY): sensor.sensor_schema(
            unit_of_measurement="%",
            icon="mdi:square-wave",
            accuracy_decimals=1,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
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
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        # RPM of the fastest fan right now.
        cv.Optional(CONF_FAN_RPM): sensor.sensor_schema(
            unit_of_measurement="RPM",
            icon="mdi:fan",
            accuracy_decimals=0,
            state_class="measurement",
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
        duty = cg.nullptr
        if CONF_DUTY in fan:
            duty = await sensor.new_sensor(fan[CONF_DUTY])
        cg.add(var.add_fan(out, rpm, rank, duty))

    if CONF_FANS_DETECTED in config:
        sens = await sensor.new_sensor(config[CONF_FANS_DETECTED])
        cg.add(var.set_fans_detected_sensor(sens))

    if CONF_FAN_RPM in config:
        sens = await sensor.new_sensor(config[CONF_FAN_RPM])
        cg.add(var.set_fan_rpm_sensor(sens))
