# Bench wiring and precautions

ESP32-WROOM-32D with HW-027/MAX3232CSE, powered at 3.3 V. Verify actual module pin directions electrically, not only arrows.

| ESP32 | TTL signal |
|---|---|
| GPIO17 | MAX3232 transmitter input |
| GPIO16 | MAX3232 receiver output |
| 3.3 V | VCC |
| GND | GND |

| EH-203 | RS232 signal |
|---|---|
| A | MAX3232 receiver input |
| B | RS232 signal ground |
| C | MAX3232 transmitter output |
| D | Not connected |

Leave RS232-side VCC unconnected. The module provides level conversion, not galvanic isolation. Program and verify UART idle before attaching the controller. Make wiring changes with equipment de-energized. Bench measurements alone do not establish electrical safety for permanent installation. If display blanks or controller behavior changes, disconnect immediately and investigate. Do not use two active serial masters simultaneously.

A 10 kΩ pull-up on the MAX3232 transmitter TTL input is a proposed, untested mitigation for floating GPIO during reset; it does not establish safety or solve ground potential problems. Consider a suitably rated isolated interface for permanent installations.

ESP8266 example uses UART0, shares boot/programming signals with the USB serial bridge and is NOT hardware validated. Keep Ouman disconnected during programming and boot testing. Do not deploy until safe idle and startup behavior have been verified; alternative pins or isolated hardware may be needed.
