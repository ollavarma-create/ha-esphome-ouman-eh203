"""Exercise the actual to_code function with lightweight ESPHome API doubles.

This tests the registration boundary without an ESPHome installation. It is not
a substitute for generating or compiling a real ESPHome firmware.
"""
import ast
import asyncio
from pathlib import Path
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock

SOURCE = Path(__file__).resolve().parents[1] / "components/ouman_eh203/sensor.py"


class CodegenTest(unittest.TestCase):
    def test_reserved_interval_not_forwarded_to_component_registration(self):
        tree = ast.parse(SOURCE.read_text())
        fn = next(node for node in tree.body
                  if isinstance(node, ast.AsyncFunctionDef) and node.name == "to_code")
        sensors = next(node for node in tree.body if isinstance(node, ast.Assign)
                       and any(isinstance(t, ast.Name) and t.id == "SENSORS" for t in node.targets))
        sensor_keys = ast.literal_eval(sensors.value)
        self.assertEqual(sensor_keys, ("outdoor_temperature", "l1_supply_temperature",
                                      "l1_room_temperature", "dhw_supply_temperature",
                                      "l1_return_temperature", "dhw_circulation_temperature",
                                      "l2_supply_temperature", "l2_return_temperature", "t6_temperature",
                                      "t10_temperature", "t11_temperature", "l1_target_temperature",
                                      "l2_target_temperature", "dhw_setpoint", "dhw_valve_command",
                                      "relay1_command", "relay2_command", "l1_valve_command", "l2_valve_command"))
        unit = ast.Module(body=[fn], type_ignores=[])
        var = Mock()
        register_component = AsyncMock()
        cg = SimpleNamespace(new_Pvariable=Mock(return_value=var),
                             register_component=register_component, add=Mock(), RawExpression=lambda s: s)
        uart = SimpleNamespace(register_uart_device=AsyncMock())
        sensor = SimpleNamespace(new_sensor=AsyncMock(side_effect=["outdoor", "supply", "l1return", "circulation", "l2supply", "l2return", "t6", "t10", "t11", "l1target", "l2target", "setpoint", "valve", "r1", "r2", "l1valve", "l2valve", "curve_temp"]))
        ns = dict(cg=cg, uart=uart, sensor=sensor, CONF_ID="id",
                  CONF_UPDATE_INTERVAL="update_interval",
                  SENSORS=sensor_keys, CURVE_TEXT=("l1_heating_curve", "l2_heating_curve"),
                  CURVE_TEMP=("l1_curve_temperature", "l2_curve_temperature"),
                  text_sensor=SimpleNamespace(new_text_sensor=AsyncMock(return_value="curve_text")))
        exec(compile(unit, str(SOURCE), "exec"), ns)
        default = SimpleNamespace(total_milliseconds=15000)
        custom = SimpleNamespace(total_milliseconds=60000)
        config = {"id": "ouman", "uart_id": "uart", "update_interval": default,
                  "auto_probe": True, "diagnostic_probe": True, "probe_interval": SimpleNamespace(total_milliseconds=86400000),
                  "outdoor_temperature": {"name": "Outdoor", "update_interval": custom},
                  "l1_supply_temperature": {"name": "Supply"},
                  "l1_return_temperature": {"name": "L1 return"},
                  "dhw_circulation_temperature": {"name": "Circulation"},
                  "l2_supply_temperature": {"name": "L2 supply"},
                  "l2_return_temperature": {"name": "L2 return", "update_interval": custom},
                  "t6_temperature": {"name": "T6", "update_interval": custom},
                  "t10_temperature": {"name": "T10"},
                  "t11_temperature": {"name": "T11", "update_interval": custom},
                  "l1_target_temperature": {"name": "L1 target"},
                  "l2_target_temperature": {"name": "L2 target"},
                  "dhw_setpoint": {"name": "DHW setpoint", "update_interval": custom},
                  "dhw_valve_command": {"name": "DHW valve"},
                  "relay1_command": {"name": "R1"},
                  "relay2_command": {"name": "R2", "update_interval": custom},
                  "l1_valve_command": {"name": "L1 valve"},
                  "l2_valve_command": {"name": "L2 valve", "update_interval": custom},
                  "l1_heating_curve": {"name": "Curve"}, "l2_curve_temperature": {"name": "Curve temperature"},
                  "curve_update_interval": SimpleNamespace(total_milliseconds=900000)}
        asyncio.run(ns["to_code"](config))
        passed_config = register_component.await_args.args[1]
        self.assertNotIn("update_interval", passed_config)
        self.assertEqual(passed_config["id"], "ouman")
        self.assertIs(config["update_interval"], default)
        self.assertIs(config["outdoor_temperature"]["update_interval"], custom)
        uart.register_uart_device.assert_awaited_once_with(var, config)
        var.set_probe_options.assert_called_once_with(True, 86400000)
        var.set_diagnostic_probe.assert_called_once_with(True)
        self.assertEqual([x.args for x in var.set_temperature_sensor.call_args_list],
                         [(0, "outdoor", 60000), (1, "supply", 15000),
                          (4, "l1return", 15000), (5, "circulation", 15000),
                          (6, "l2supply", 15000), (7, "l2return", 60000), (8, "t6", 60000), (9, "t10", 15000), (10, "t11", 60000),
                          (11, "l1target", 15000), (12, "l2target", 15000),
                          (13, "setpoint", 60000), (14, "valve", 15000), (15, "r1", 15000), (16, "r2", 60000), (17, "l1valve", 15000), (18, "l2valve", 60000)])
        self.assertEqual([x.args for x in var.set_curve_entities.call_args_list],
                         [(0, "curve_text", "nullptr", 900000), (1, "nullptr", "curve_temp", 900000)])


if __name__ == "__main__":
    unittest.main()
