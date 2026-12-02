# Ouman EH-203 for ESPHome / Home Assistant

Experimental, local-first, read-only ESPHome external component for the native Ouman EH-203 RS-232 protocol (not Modbus). Initial scope: outdoor temperature, ID 18, every 15 seconds. No controller settings or operating modes can be written by this component.

The ESP32 + HW-027/MAX3232 proof of concept and initial outdoor-temperature component were bench-tested on 2026-12-02 with ESPHome 2026.11.2. Compilation, Home Assistant publication, controller power-loss handling and automatic recovery passed. The ESP8266 example is experimental and untested. Permanent installation safety remains unverified.

## Test on an existing ESPHome device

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
    name: Outdoor temperature
    update_interval: 15s
```

The main ref above is available after PR #1 is merged; pin a reviewed release or commit for deployment. Examples use local sources for repository checkout builds. Copy examples/secrets.example.yaml to examples/secrets.yaml and fill in your own values; never commit secrets.

A valid reply is checked for length, checksum, parameter ID and known disconnected-sensor sentinel. Timeout (1.5 s), rejection or disconnected sensor publishes NaN rather than silently retaining stale data. Invalid frames are discarded; no overlapping queries or immediate retries. Header flags are not interpreted. The initial parser accepts only the expected 6/8-byte reply sizes.

## Hardware

See [wiring and safety](docs/wiring.md) and [development journal](docs/development-journal.md).
Protocol evidence: [Ouman EH-203 Manager](https://github.com/ollavarma-create/ouman-eh203/blob/main/docs/PROTOCOL.md).

## Host tests

```sh
g++ -std=c++11 -Wall -Wextra -Werror -pedantic tests/protocol_test.cpp -o /tmp/ouman-test
/tmp/ouman-test
```
