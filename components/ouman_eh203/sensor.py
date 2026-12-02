import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor, uart
from esphome.const import DEVICE_CLASS_TEMPERATURE, STATE_CLASS_MEASUREMENT, UNIT_CELSIUS

DEPENDENCIES = ["uart"]

ns = cg.esphome_ns.namespace("ouman_eh203")
OumanOutdoorSensor = ns.class_("OumanOutdoorSensor", sensor.Sensor, cg.PollingComponent, uart.UARTDevice)

CONFIG_SCHEMA = (
    sensor.sensor_schema(
        OumanOutdoorSensor,
        unit_of_measurement=UNIT_CELSIUS,
        accuracy_decimals=2,
        device_class=DEVICE_CLASS_TEMPERATURE,
        state_class=STATE_CLASS_MEASUREMENT,
    )
    .extend(cv.polling_component_schema("15s"))
    .extend(uart.UART_DEVICE_SCHEMA)
)

FINAL_VALIDATE_SCHEMA = uart.final_validate_device_schema(
    "ouman_eh203", baud_rate=4800, require_rx=True, require_tx=True,
    data_bits=8, parity="NONE", stop_bits=1,
)

async def to_code(config):
    var = await sensor.new_sensor(config)
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
