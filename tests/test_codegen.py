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
        unit = ast.Module(body=[fn], type_ignores=[])
        var = Mock()
        register_component = AsyncMock()
        cg = SimpleNamespace(new_Pvariable=Mock(return_value=var),
                             register_component=register_component, add=Mock())
        uart = SimpleNamespace(register_uart_device=AsyncMock())
        sensor = SimpleNamespace(new_sensor=AsyncMock(side_effect=["outdoor", "supply"]))
        ns = dict(cg=cg, uart=uart, sensor=sensor, CONF_ID="id",
                  CONF_UPDATE_INTERVAL="update_interval",
                  SENSORS=("outdoor_temperature", "l1_supply_temperature",
                           "l1_room_temperature", "dhw_supply_temperature"))
        exec(compile(unit, str(SOURCE), "exec"), ns)
        default = SimpleNamespace(total_milliseconds=15000)
        custom = SimpleNamespace(total_milliseconds=60000)
        config = {"id": "ouman", "uart_id": "uart", "update_interval": default,
                  "auto_probe": True, "probe_interval": SimpleNamespace(total_milliseconds=86400000),
                  "outdoor_temperature": {"name": "Outdoor", "update_interval": custom},
                  "l1_supply_temperature": {"name": "Supply"}}
        asyncio.run(ns["to_code"](config))
        passed_config = register_component.await_args.args[1]
        self.assertNotIn("update_interval", passed_config)
        self.assertEqual(passed_config["id"], "ouman")
        self.assertIs(config["update_interval"], default)
        self.assertIs(config["outdoor_temperature"]["update_interval"], custom)
        uart.register_uart_device.assert_awaited_once_with(var, config)
        var.set_probe_options.assert_called_once_with(True, 86400000)
        self.assertEqual([x.args for x in var.set_temperature_sensor.call_args_list],
                         [(0, "outdoor", 60000), (1, "supply", 15000)])


if __name__ == "__main__":
    unittest.main()
