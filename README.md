# Ouman EH-203 for ESPHome / Home Assistant

Experimental, local-first, read-only ESPHome external component for the native Ouman EH-203 RS-232 protocol (not Modbus). Four optional temperature sensors (IDs 18, 20, 21, 24), queried sequentially at configurable per-sensor intervals by one UART owner. No controller settings or operating modes can be written by this component.

The ESP32 + HW-027/MAX3232 proof of concept and initial outdoor-temperature component were bench-tested on 2026-12-02 with ESPHome 2026.11.2. Compilation, Home Assistant publication, controller power-loss handling and automatic recovery passed. The ESP8266 example is experimental and untested. Permanent installation safety remains unverified.

## Test on an existing ESPHome device

PR #2 changes the sensor YAML to one platform with nested optional temperature sensors. At least one must be configured; omit unused channels. ID 21 requires the appropriate room sensor to be installed/configured. Keep the outdoor entity name to minimize migration changes. The expanded component passed ESP32 compilation, Home Assistant publication of all four measurements, controller power-loss recovery and isolation of a disconnected room sensor on 2026-12-02. Independent 10/15/60-second intervals and automatic recovery of all four channels after controller power loss were subsequently bench-validated in PR #3 on the same ESP32. The short intervals below are test settings; 60 seconds is a reasonable starting point for ordinary monitoring, not a mandatory production default. ESP8266 remains untested.

Keep the existing device name, Wi-Fi, API and OTA credentials when updating an already registered node. Remove the earlier UART dummy receiver and periodic uart.write action. Keep the UART exclusively for this component.

```yaml
external_components:
  - source: github://ollavarma-create/ha-esphome-ouman-eh203@main
    components: [ouman_eh203]
    refresh: 0s

uart:
  id: ouman_uart
  tx_pin: GPIO17
  rx_pin: GPIO16
  baud_rate: 4800
  data_bits: 8
  parity: NONE
  stop_bits: 1

sensor:
  - platform: ouman_eh203
    uart_id: ouman_uart
    update_interval: 15s
    outdoor_temperature:
      name: Outdoor temperature
      update_interval: 60s
    l1_supply_temperature:
      name: L1 supply temperature
      update_interval: 15s
    l1_room_temperature:
      name: L1 room temperature
      update_interval: 60s
    dhw_supply_temperature:
      name: DHW supply temperature
      update_interval: 10s
```

Use the PR #3 branch during testing; main supports the per-sensor intervals after merge. Pin a reviewed release or commit for deployment. Examples use local sources for repository checkout builds. Copy examples/secrets.example.yaml to examples/secrets.yaml and fill in your own values; never commit secrets.

A valid reply is checked for length, checksum, parameter ID and known disconnected-sensor sentinel. Timeout (1.5 s), rejection or disconnected sensor publishes NaN rather than silently retaining stale data. Invalid frames are discarded; no overlapping queries or immediate retries. The platform-level update_interval (default 15s) remains the fallback for every configured sensor. Optional nested update_interval overrides it, from 2s to 24h. All configured sensors are due at startup. Intervals are measured from the start of the previous attempt (or a busy-line skip); requests are serialized with at least 150 ms quiet time. Under load deadlines can slip; missed polls are not replayed. A round-robin scan of due sensors avoids starvation. A failure only invalidates the corresponding sensor. Arbitrarily late same-ID replies cannot be distinguished by this protocol. Header flags are not interpreted. The parser accepts only the expected 6/8-byte reply sizes. Both platforms use UARTDevice::read_byte() and a fixed-size buffer.

## Hardware

See [wiring and safety](docs/wiring.md) and [development journal](docs/development-journal.md).
Protocol evidence: [Ouman EH-203 Manager](https://github.com/ollavarma-create/ouman-eh203/blob/main/docs/PROTOCOL.md).

## Host tests

```sh
g++ -std=c++11 -Wall -Wextra -Werror -pedantic tests/protocol_test.cpp -o /tmp/ouman-test
/tmp/ouman-test
g++ -std=c++11 -Wall -Wextra -Werror -pedantic tests/scheduler_test.cpp -o /tmp/ouman-scheduler-test
/tmp/ouman-scheduler-test
python3 tests/test_codegen.py
```
