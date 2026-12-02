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

ESP8266 example uses software UART TX GPIO4 and RX GPIO5 (NodeMCU D2 and D1 respectively), leaving UART0 for USB logging/programming. This is experimental and NOT hardware validated. Verify the actual board pinout, program with Ouman disconnected, measure idle and run loopback before connecting. Reset-time idle and long-term reliability remain unverified. Do not deploy until safe startup and installation have been verified.
