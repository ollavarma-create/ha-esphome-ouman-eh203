import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor, uart
from esphome.const import CONF_ID, DEVICE_CLASS_TEMPERATURE, STATE_CLASS_MEASUREMENT, UNIT_CELSIUS

DEPENDENCIES = ["uart"]

ns = cg.esphome_ns.namespace("ouman_eh203")
OumanComponent = ns.class_("OumanComponent", cg.PollingComponent, uart.UARTDevice)

# Keep the order identical to the C++ slot table.
SENSORS = (
    "outdoor_temperature",
    "l1_supply_temperature",
    "l1_room_temperature",
    "dhw_supply_temperature",
)

def temperature_schema():
    return sensor.sensor_schema(
        unit_of_measurement=UNIT_CELSIUS,
        accuracy_decimals=2,
        device_class=DEVICE_CLASS_TEMPERATURE,
        state_class=STATE_CLASS_MEASUREMENT,
    )

CONFIG_SCHEMA = cv.All(
    cv.Schema({
        cv.GenerateID(): cv.declare_id(OumanComponent),
        **{cv.Optional(key): temperature_schema() for key in SENSORS},
    })
    .extend(cv.polling_component_schema("15s"))
    .extend(uart.UART_DEVICE_SCHEMA),
    cv.has_at_least_one_key(*SENSORS),
)

FINAL_VALIDATE_SCHEMA = uart.final_validate_device_schema(
    "ouman_eh203", baud_rate=4800, require_rx=True, require_tx=True,
    data_bits=8, parity="NONE", stop_bits=1,
)

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    for index, key in enumerate(SENSORS):
        if key in config:
            sens = await sensor.new_sensor(config[key])
            cg.add(var.set_temperature_sensor(index, sens))
