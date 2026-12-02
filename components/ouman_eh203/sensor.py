import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor, text_sensor, uart
from esphome.const import CONF_ID, CONF_UPDATE_INTERVAL, DEVICE_CLASS_TEMPERATURE, STATE_CLASS_MEASUREMENT, UNIT_CELSIUS

DEPENDENCIES = ["uart"]
AUTO_LOAD = ["text_sensor"]

ns = cg.esphome_ns.namespace("ouman_eh203")
OumanComponent = ns.class_("OumanComponent", cg.Component, uart.UARTDevice)

# Keep the order identical to the C++ slot table.
SENSORS = (
    "outdoor_temperature",
    "l1_supply_temperature",
    "l1_room_temperature",
    "dhw_supply_temperature",
    "l1_return_temperature",
    "dhw_circulation_temperature",
    "l2_supply_temperature",
    "l2_return_temperature",
    "t6_temperature",
    "t10_temperature",
    "t11_temperature",
    "l1_target_temperature",
    "l2_target_temperature",
    "dhw_setpoint",
    "dhw_valve_command",
    "relay1_command",
    "relay2_command",
    "l1_valve_command",
    "l2_valve_command",
)

CURVE_TEXT = ("l1_heating_curve", "l2_heating_curve")
CURVE_TEMP = ("l1_curve_temperature", "l2_curve_temperature")
CURVE_KEYS = CURVE_TEXT + CURVE_TEMP

# Bound intervals for predictable traffic and rollover-safe scheduling.
POLL_INTERVAL = cv.All(
    cv.positive_time_period_milliseconds,
    cv.Range(min=cv.TimePeriod(seconds=2), max=cv.TimePeriod(hours=24)),
)

def temperature_schema():
    return sensor.sensor_schema(
        unit_of_measurement=UNIT_CELSIUS,
        accuracy_decimals=2,
        device_class=DEVICE_CLASS_TEMPERATURE,
        state_class=STATE_CLASS_MEASUREMENT,
    ).extend({cv.Optional(CONF_UPDATE_INTERVAL): POLL_INTERVAL})

def measurement_schema(key):
    if key in ("dhw_valve_command", "l1_valve_command", "l2_valve_command"):
        return sensor.sensor_schema(unit_of_measurement="%", accuracy_decimals=0,
                                    state_class=STATE_CLASS_MEASUREMENT).extend(
            {cv.Optional(CONF_UPDATE_INTERVAL): POLL_INTERVAL})
    if key in ("relay1_command", "relay2_command"):
        # Numeric 0/1 allows NaN on communication failure, unlike false/off.
        return sensor.sensor_schema(accuracy_decimals=0,
                                    state_class=STATE_CLASS_MEASUREMENT).extend(
            {cv.Optional(CONF_UPDATE_INTERVAL): POLL_INTERVAL})
    return temperature_schema()


def validate_probe_options(config):
    if not config["auto_probe"] and (config["diagnostic_probe"] or any(
            key in config for key in ("t6_temperature", "l1_valve_command", "l2_valve_command"))):
        raise cv.Invalid("t6_temperature, L1/L2 valve commands and diagnostic_probe require auto_probe")
    if any(key in config for key in CURVE_KEYS) and not config["auto_probe"]:
        raise cv.Invalid("Heating curves require auto_probe")
    if any(key in config for key in CURVE_TEMP) and "outdoor_temperature" not in config:
        raise cv.Invalid("Curve temperature requires outdoor_temperature")
    return config

CONFIG_SCHEMA = cv.All(
    cv.Schema({
        cv.GenerateID(): cv.declare_id(OumanComponent),
        cv.Optional(CONF_UPDATE_INTERVAL, default="15s"): POLL_INTERVAL,
        cv.Optional("auto_probe", default=True): cv.boolean,
        cv.Optional("diagnostic_probe", default=False): cv.boolean,
        cv.Optional("probe_interval", default="24h"): cv.All(
            POLL_INTERVAL, cv.Range(min=cv.TimePeriod(seconds=30))),
        **{cv.Optional(key): measurement_schema(key) for key in SENSORS},
        **{cv.Optional(key): text_sensor.text_sensor_schema() for key in CURVE_TEXT},
        **{cv.Optional(key): sensor.sensor_schema(unit_of_measurement=UNIT_CELSIUS,
            accuracy_decimals=2, device_class=DEVICE_CLASS_TEMPERATURE,
            state_class=STATE_CLASS_MEASUREMENT) for key in CURVE_TEMP},
        cv.Optional("curve_update_interval", default="15min"): POLL_INTERVAL,
    })
    .extend(cv.COMPONENT_SCHEMA)
    .extend(uart.UART_DEVICE_SCHEMA),
    cv.has_at_least_one_key(*(SENSORS + CURVE_KEYS)),
    validate_probe_options,
)

FINAL_VALIDATE_SCHEMA = uart.final_validate_device_schema(
    "ouman_eh203", baud_rate=4800, require_rx=True, require_tx=True,
    data_bits=8, parity="NONE", stop_bits=1,
)

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    # register_component treats update_interval as PollingComponent's setter.
    # Our Component owns its scheduler; preserve YAML compatibility without
    # forwarding that reserved key to ESPHome's component registration.
    component_config = config.copy()
    component_config.pop(CONF_UPDATE_INTERVAL, None)
    await cg.register_component(var, component_config)
    await uart.register_uart_device(var, config)
    cg.add(var.set_probe_options(config["auto_probe"], config["probe_interval"].total_milliseconds))
    cg.add(var.set_diagnostic_probe(config["diagnostic_probe"]))
    for index, key in enumerate(SENSORS):
        if key in config:
            sens = await sensor.new_sensor(config[key])
            interval = config[key].get(CONF_UPDATE_INTERVAL, config[CONF_UPDATE_INTERVAL])
            cg.add(var.set_temperature_sensor(index, sens, interval.total_milliseconds))

    for index, (text_key, temp_key) in enumerate(zip(CURVE_TEXT, CURVE_TEMP)):
        if text_key not in config and temp_key not in config:
            continue
        text = await text_sensor.new_text_sensor(config[text_key]) if text_key in config else cg.RawExpression("nullptr")
        temp = await sensor.new_sensor(config[temp_key]) if temp_key in config else cg.RawExpression("nullptr")
        cg.add(var.set_curve_entities(index, text, temp, config["curve_update_interval"].total_milliseconds))
