# Ouman EH-203 for ESPHome / Home Assistant

Experimental, local-first, read-only ESPHome external component for the native Ouman EH-203 RS-232 protocol (not Modbus). Eleven optional temperature sensors (IDs 18, 20, 21, 24, 23, 25, 26, 33, conditional 27, 34, 41), queried sequentially at configurable per-sensor intervals by one UART owner. No controller settings or operating modes can be written by this component.

The ESP32 + HW-027/MAX3232 proof of concept and initial outdoor-temperature component were bench-tested on 2026-12-02 with ESPHome 2026.11.2. Compilation, Home Assistant publication, controller power-loss handling and automatic recovery passed. The ESP8266 example is experimental and untested. Permanent installation safety remains unverified.

## Project status / Projektin tila

The initial feature set is complete. The project is moving to maintenance mode: bug reports, compatibility findings and contributions are welcome via [GitHub Issues](https://github.com/ollavarma-create/ha-esphome-ouman-eh203/issues). There is no planned feature expansion. This remains an experimental, read-only integration; ESP8266 and legacy firmware compatibility are not fully validated.

Ensimmäisen version toiminnallisuus on valmis. Projekti siirtyy ylläpitotilaan: virheraportit, yhteensopivuushavainnot ja kehitysehdotukset ovat tervetulleita GitHub Issues -palveluun. Uusia ominaisuuksia ei ole suunnitteilla. Integraatio on kokeellinen ja vain lukeva; ESP8266:n ja vanhempien firmwareversioiden yhteensopivuutta ei ole kattavasti vahvistettu.

## Optional ESPHome features / Valinnaiset ESPHome-ominaisuudet

A local web interface can be added to the device's own YAML using ESPHome's standard [web_server component](https://esphome.io/components/web_server/). No Ouman component changes are needed. For example, on an ESP32:

```yaml
web_server:
  port: 80
  auth:
    username: !secret web_username
    password: !secret web_password
```

Define the two secrets in your own secrets.yaml. Keep the web server on a trusted local network; authentication does not encrypt HTTP traffic. Do not expose it directly to the Internet. The web server is optional and not enabled by the supplied measurement snippets. It adds flash and RAM overhead, particularly on ESP8266; start without it on resource-constrained devices. The combined configuration has not been validated as part of this release. Other standard ESPHome integrations, such as MQTT, can likewise be configured independently. The Ouman protocol remains read-only.

Paikallisen selainliittymän voi lisätä laitteen omaan YAML-tiedostoon yllä olevalla ESPHomen web_server-esimerkillä ilman Ouman-komponentin muutoksia. Määrittele tunnukset secrets.yaml-tiedostossa. Käytä vain luotetussa lähiverkossa: tunnistautuminen ei salaa HTTP-liikennettä. Älä avaa palvelua suoraan internetiin. Web-palvelin kuluttaa muistia ja ohjelmatilaa etenkin ESP8266-laitteissa; aloita ilman sitä. Yhdistelmää ei ole validoitu tämän julkaisun osana. Myös esimerkiksi MQTT voidaan määrittää erikseen. Ouman-protokolla pysyy vain lukevana.

## Configuration examples / YAML-esimerkit

- [Suomenkielinen mittausmääritys](examples/measurements-fi.yaml) — kaikki valinnaiset mittaukset.
- [English measurement configuration](examples/measurements-en.yaml) — all optional measurements.

Nämä ovat olemassa olevaan ESPHome-laitteeseen yhdistettäviä YAML-osioita, eivät itsenäisiä laitemäärityksiä. Mittausten nimet voi vaihtaa vapaasti (esim. L1 → Lattialämmitys, L2 → Autotalli). EH-203:n LCD:n käyttäjäkohtaisia nimiä ei lueta automaattisesti. Vain `name`-kenttä muuttuu; mittaustunnisteet pysyvät samoina. Nimen muuttaminen voi luoda uuden Home Assistant -entiteetin, joten tarkista entiteettitunnisteet, automaatiot ja historiatiedot. Poista tarpeettomat mittaukset.

These snippets are intended to be merged into an existing ESPHome device configuration. Names are customizable independently of protocol measurement IDs; custom LCD labels are not imported automatically. Renaming may create new Home Assistant entities, so check entity IDs, automations and history. Omit unused measurements. The examples retain bench-test intervals; use longer intervals as appropriate and pin a reviewed release for deployment.

Finnish names use the standard ESPHome sensor naming mechanism. Physical acceptance passed on 2026-12-03 with ESP32 and EH-203 firmware 2.15: all 23 named entities appeared in ESPHome logs, Finnish labels and curve JSON were confirmed in Home Assistant, and normal polling and probe completed. T6 was correctly suspended for unavailable temperature routing; L1/L2 valve percentages were correctly unavailable for three-state actuators. Existing Home Assistant entity ID and history migration was not verified.

## ESP8266 field testing (experimental)

Finnish [field test guide](docs/esp8266-test-fi.md) and ready-to-copy [minimal](examples/esp8266-field-minimal.yaml) / [full](examples/esp8266-field-full.yaml) configurations. Neither ESP8266 example is physically validated yet. Start with the minimal example and preserve working hardware/network settings on existing nodes.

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
    auto_probe: true
    probe_interval: 24h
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
    l1_return_temperature:
      name: L1 return temperature
      update_interval: 30s
    dhw_circulation_temperature:
      name: DHW circulation temperature
      update_interval: 30s
    l2_supply_temperature:
      name: L2 supply temperature
      update_interval: 15s
    l2_return_temperature:
      name: L2 return temperature
      update_interval: 30s
    t10_temperature:
      name: T10 district heating return LS3
      update_interval: 30s
    t11_temperature:
      name: T11 district heating return LS2
      update_interval: 30s
```

Control-process monitoring (PR #7) is merged. Pin a reviewed release or commit for deployment. Examples use local sources for repository checkout builds. Copy examples/secrets.example.yaml to examples/secrets.yaml and fill in your own values; never commit secrets.

A valid reply is checked for length, checksum, parameter ID and known disconnected-sensor sentinel. Timeout (1.5 s), rejection or disconnected sensor publishes NaN rather than silently retaining stale data. Invalid frames are discarded; no overlapping queries or immediate retries. The platform-level update_interval (default 15s) remains the fallback for every configured sensor. Optional nested update_interval overrides it, from 2s to 24h. All configured sensors are due at startup. Intervals are measured from the start of the previous attempt (or a busy-line skip); requests are serialized with at least 150 ms quiet time. Under load deadlines can slip; missed polls are not replayed. A round-robin scan of due sensors avoids starvation. A failure only invalidates the corresponding sensor. Arbitrarily late same-ID replies cannot be distinguished by this protocol. Header flags are not interpreted. The parser accepts expected 6/8-byte temperature replies and 37-byte identity/routing replies. Both platforms use UARTDevice::read_byte() and a fixed-size buffer.

## Automatic probe (ESP32 recovery tested)

Enabled by default, configurable via auto_probe (false restores PR #3 polling) and probe_interval (30s–24h, default 24h). Read IDs 1 and 17, plus ID12/14 only for configured L1/L2 valve entities, before ordinary startup polling, periodically, and after a confirmed all-polled-channel outage recovers. Failed identity/routing reads fall back to measurement polling and retry the probe after at most 60s (no immediate retries). Firmware decoding follows the Manager's ID1 model and version fields. A valid EH-203 identity and validated 31-byte ID17 payload with data offset 3 equal to 0C suppress L1 room polling; 02 indicates configured. Firmware version is diagnostic rather than an allowlist. Routing semantics are bench-tested on 2.15 and provisional on other versions (warning logged). Unrecognized identity, routing values or failed probe do not suppress the channel. Disabled entities remain registered in HA, publish NaN and are reconsidered at the next probe. If all channels are disabled, the periodic probe is the only link check.

Sensor sentinel and rejection are distinct from communication errors; when auto_probe is enabled, their intervals are at least 120s and 600s respectively, never faster than the user setting. A rejection is not proof of permanent lack of support. Timeouts use the normal interval. After all currently polled channels have timed out without an intervening valid reply, a later valid/rejected/sensor-error reply schedules a probe and serialized refresh of configured non-disabled channels. The 37-byte fixed buffer is intentionally not a general block scanner. No HA button, no writes, no dynamic entity creation.

## Extended temperature channels (PR #5, ESP32 integration tested)

| YAML option | Decimal ID | Evidence / qualification |
|---|---:|---|
| l1_return_temperature | 23 | Manager LCD comparison, provisional |
| dhw_circulation_temperature | 25 | Manager T7 perturbation and LCD comparison, independent T8 test pending |
| l2_supply_temperature | 26 | Manager LCD comparison, provisional |
| l2_return_temperature | 33 | Input 9 default label, Manager LCD comparison; may be renamed |

All eight channels published finite values to Home Assistant on 2026-12-02, with the four new values matching earlier Manager observations. The periodic probe and routing diagnostics also passed. This does not independently establish every routing field or firmware variant.

All use two-byte signed big-endian /100 and the existing 865A sentinel rule, as in Manager monitoring.py. Existing four slot indices and options are unchanged; omit any unwanted channel. No new routing-based suppression is inferred. ID17 selected routing offsets are logged at DEBUG for bench comparison; no identity bytes are logged. T6/ID27 is now optionally available with strict temperature routing checks (see below). T10 and T11 were identified by successive bench resistor changes and are now optional sensors. Configuration-disable/re-enable and fault backoff acceptance remain pending; full link recovery with eight active channels passed in PR #6.

## Conditional T6 and input diagnostics (PR #6, ESP32 activation tested)

Add the following optional entries to the existing platform YAML:

```yaml
    auto_probe: true
    probe_interval: 60s
    diagnostic_probe: true
    t6_temperature:
      name: T6 temperature
      update_interval: 60s
```

T6 uses decimal ID27 after validated EH-203 identity and routing replies when physical input 6 (routing code 05) is uniquely assigned to L2 room (ID17 offset 8) or free temperature (offset 9), with no conflicting measurement route. Unrecognized identity, unavailable routing, bus, wind, pressure and ambiguous routes do not permit temperature publication. Firmware version is not a hard gate; semantics on versions other than 2.15 remain provisional. An unassigned T6 publishes NaN and remains suspended until the next successful probe. Each active T6 sample is bracketed by matching ID17 reads; this is not an atomic snapshot and cannot exclude a transient change between reads. No T6 pressure or wind decoding. The entity has a generic T6 name because the role may change. Both T6 and diagnostics require auto_probe.

diagnostic_probe defaults to false. When enabled, each successful probe additionally logs raw two-byte payloads for decimal IDs 19, 22, 28–32 and one-byte payloads for IDs49/50 (hex and decimal); no HA entities or assumed physical mapping. IDs 34 and 41 were moved out of the diagnostic-only list after successive bench resistor perturbations isolated T10 and T11 (10.30 and 25.20 °C respectively). They now use the ordinary temperature decoder, including the 865A sentinel rule, with optional t10_temperature and t11_temperature entities. Both new entities published the expected 10.30 and 25.20 °C in the ESP32 bench test. All eleven configured temperature entities published finite values after enabling T6 as L2 room without restarting ESP32. Switching T6 from L2 room to wind compensation was also physically verified: ID27 polling was suspended, HA showed Unknown, and the other ten channels continued to publish valid values without reflashing. Free-temperature and pressure transitions, and legacy hardware, still require physical acceptance. The LS3/LS2 labels are the default input names, not dynamically decoded names. Disable diagnostics after experiments. No arbitrary scans or writes.

The Manager's observed 1.43 read profile and modern 2.15/2.16 profile agree on ID1/17 payload lengths (31 bytes) and ID18–34/41 (2 bytes). Differences elsewhere (58/59, 60–66) do not gate temperature reads. The operator reports earlier ESP8266 code works on a friend's 1.4x controller; this is not physical validation of the current component or T6 routing on legacy firmware.

Recovery with ten active channels was physically tested; all refreshed within 2.808 s of recovery detection with diagnostics disabled. One 59 ms component-operation warning occurred during the batch refresh. The recovery reset log has been consolidated to one DEBUG message to reduce logging overhead; timing improvement is not yet measured.

## Control-process monitoring (PR #7, physical acceptance pending)

Optional YAML entries in the same platform:

```yaml
    l1_target_temperature:
      name: L1 calculated target temperature
      update_interval: 30s
    l2_target_temperature:
      name: L2 calculated target temperature
      update_interval: 30s
    dhw_setpoint:
      name: DHW temperature setpoint
      update_interval: 60s
    dhw_valve_command:
      name: DHW valve command
      update_interval: 10s
    relay1_command:
      name: Relay 1 command
      update_interval: 15s
    relay2_command:
      name: Relay 2 command
      update_interval: 15s
```

| Option | Decimal ID / payload | Interpretation |
|---|---|---|
| l1_target_temperature | 15[14] | Calculated L1 final target, unsigned °C |
| l2_target_temperature | 15[26] | L2 corrected target (LCD Yhteisvaikutus), 46 → 51 °C with +5 °C shift |
| dhw_setpoint | 16[1:3] | Configured DHW setpoint, BE /10 °C |
| dhw_valve_command | 51[0] | Command percent 0–100; not measured position |
| relay1_command | 45[1] bit 3 | Command state 0/1; not physical feedback |
| relay2_command | 45[1] bit 4 | Command state 0/1; not physical feedback |

Source: Manager PARAMETER_MAP.md and monitoring.py. Relay entities are numeric (0=off, 1=on) so NaN can represent a missing response instead of false/off. All use the existing single UART owner, independent intervals and error handling; due siblings sharing ID15 or ID45 reuse one validated frame. Link mask expanded to 32 bits. ID15/16 have 31-byte data, ID51 one byte, ID45 two bytes; no larger buffer needed. ID49/50 L1/L2 valve candidates not exposed as confirmed percentages. Enable diagnostic_probe and set probe_interval: 30s for isolated bench LCD comparisons at several electrical-manual command settings. Hold each setting until the next complete probe; change one circuit at a time and restore original settings afterward. Raw command values are not physical position feedback. L2 target is opt-in. Baseline LCD curve value matched 46 °C; after +5 °C parallel shift the operator reported LCD “Yhteisvaikutus” 51 °C and ESPHome published 51 °C. Final corrected-target mapping is bench-confirmed on 2.15. Earlier test YAML key l2_target_temperature_candidate is replaced by l2_target_temperature before merge. No new firmware gates, writes or alarm interpretation.

## Adaptive L1/L2 valve commands (PR #8, ESP32 integration tested)

Optional entities; no actuator type setting in YAML:

```yaml
    auto_probe: true
    probe_interval: 30s
    l1_valve_command:
      name: L1 valve command
      update_interval: 15s
    l2_valve_command:
      name: L2 valve command
      update_interval: 15s
```

With a valid EH-203 identity, the probe reads ID12[21] for L1 and ID14[17] for L2 (31-byte validated payloads). Codes 1 (0–10 V) and 2 (2–10 V) permit ID49/50 U8 0–100 command percentages; code 0 (three-state), unknown code or unavailable configuration suspends percentage polling and publishes NaN. Only configured valve entities add these reads. Each active sample is bracketed by matching configuration reads; failed reads, a changed type or values above 100 invalidate the sample. This is not an atomic snapshot. A disabled valve is reconsidered at the next probe (default 24h; use shorter interval during bench tests); failed configuration probes retry within 60s. Active channels detect configuration changes at their next sample. Diagnostics, if explicitly enabled, still log raw ID49/50 regardless of type; disable after testing. No physical position or voltage feedback and no writes. Semantics tested on EH-203 2.15, other firmware provisional. L1 0–10 V and L1 three-state direct tests and L2 0–10 V intermediate comparison remain pending. ESP32/Home Assistant acceptance confirmed independent voltage-mode activation and three-state suppression (Unknown/Unknown → 0%/100% → 0%/Unknown → Unknown/Unknown). Repeat power-cycle testing waived by operator; PR #8-specific outage recovery and ESP8266 remain untested.

## Informational heating curves (PR #9, ESP32 integration tested)

Optional entries in the existing sensor platform (auto_probe required):

```yaml
    curve_update_interval: 15min
    l1_heating_curve:
      name: L1 heating curve
    l2_heating_curve:
      name: L2 heating curve
    l1_curve_temperature:
      name: L1 estimated base curve temperature
    l2_curve_temperature:
      name: L2 estimated base curve temperature
```

Text entities publish compact JSON, e.g. {"mode":3,"provisional":false,"points":[[-20,38],[0,25],[20,20]]}. Numeric entities require outdoor_temperature configured; update from the last raw outdoor sample and on each curve read, not extra wire reads. ID65/66 each read once per curve_update_interval (2s–24h, default 15min) via existing scheduler. Mode 0 five-point, mode 1 three-point active Y1/Y3/Y5; signed internal X values, outer -20/+20 and three-point X conventions from Manager/manual. Non-increasing active X or invalid mode rejected. Explicit rejection on identified 1.xx permits provisional three-point ID12/14 fallback; never on timeout or malformed response. Failed reads publish {"available":false} text and NaN numeric, outdoor failure publishes NaN numeric. A stored curve remains valid until next scheduled read, not guaranteed current. Linear interpolation with endpoint clamping is a local estimate, not Ouman's actual curve algorithm, delayed outdoor temperature, corrections or target. No writes. ESP32/Home Assistant acceptance passed on EH-203 2.15: three/five/three-point transitions, independent L1 X2/Y2 edits and numerical estimates at outdoor −4.10 °C (43.05/46.10 °C after five-point edit, 44.49/46.10 °C after return to three-point). Legacy fallback and ESP8266 physical acceptance remain pending.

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
g++ -std=c++11 -Wall -Wextra -Werror -pedantic tests/probe_test.cpp -o /tmp/ouman-probe-test
/tmp/ouman-probe-test
```


### 2026-12-02 — independent L1/L2 valve command diagnostics

Bench EH-203 2.15, ESPHome PR #7. ID49 (one-byte payload) changed 0 → 3 → 45 → 88 → 100 at 14:50:03.134, 14:50:35.345, 14:51:07.566, 14:51:39.778 and 14:52:12.040, while ID50 remained 0. Operator confirmed final L1 LCD 100%. Subsequently L2 was tested with 0–10 V actuator configuration: ID50 rose 29 → 72 → 100 at 14:54:21.209, 14:54:53.423 and 14:55:25.657, while ID49 remained 100. Operator confirmed L2 LCD left at 100%; both raw values remained 0x64 at 14:55:57.703/909. Independent circuit association and upper endpoint agreement established. Intermediate samples are not paired with simultaneous LCD readings; exact 1:1 intermediate scaling, L1 actuator configuration during this test and three-state behavior remain unverified. Operator noted LCD permits 74 and 76 but not 75 in L2 voltage mode; cause unknown. Rising raw values may indicate an internal ramp/estimated position, not measured physical feedback. Retain diagnostic-only handling until intermediate plateau and return to zero are verified. ID16 DHW setpoint repeatedly published 58.00 °C in same bench logs (e.g. 14:56:05.496). No writes or release changes.


### 2026-12-02 — L2 descending command and three-state negative test

With L2 configured for 0–10 V, ID50 fell 100 → 64 → 21 → 0 at 14:57:34.610, 14:58:06.888, 14:58:39.099 and 14:59:43.615; operator confirmed LCD L2 0%. ID49 stayed 100. Both endpoints and directions are established for L2 voltage mode, but simultaneous intermediate LCD/raw comparison remains pending. Operator then restored L2 three-state actuator type and exercised electrical manual control: ID50 stayed 00 at 15:00:48.040, 15:01:20.297, 15:01:52.501 and 15:02:24.793, while ID49 remained 64. No response to tested three-state manual commands; zero must not be interpreted as physical closed position. Earlier Manager captures establish actuator type at ID12 payload offset21 (L1) and ID14 offset17 (L2), codes 0 three-state, 1 0–10 V, 2 2–10 V. Proposed future monitoring: validate actuator configuration and suppress percentage entities for three-state or unknown type, never infer physical feedback. 2–10 V and L1 three-state behavior remain unverified. Keep ID49/50 diagnostic-only for now. No new code or writes. 


### 2026-12-02 — L2 2–10 V command scaling confirmed

Operator configured L2 for 2–10 V and reported that LCD percentage matched the diagnostic values, including intermediate settings. ID50 raw U8 samples: 00 (0) at 15:05:06.048, 1C (28) at 15:05:38.322, 34 (52) at 15:06:10.520, 4A (74) at 15:06:42.735, 64 (100) at 15:07:14.939. ID49 remained 100. Operator explained earlier incomplete comparisons were caused by changing settings before the next diagnostic probe. This confirms L2 2–10 V command scaling 1:1 with LCD, not actual output voltage or valve position. Together with 0–10 V endpoints and three-state negative test, supports type-conditional monitoring; codes 1 and 2 are voltage modes, code 0 must not be interpreted as percentage feedback. L1 voltage-mode intermediate comparison and explicit actuator-type confirmation remain pending. No new decoder or writes in this documentation commit.


### 2026-12-02 — L1 2–10 V descending command scaling confirmed

Bench EH-203 2.15. Following the requested L1 2–10 V manual-control test, operator reported 100 → 0 with matching LCD values. ID49 raw U8: 64 (100) at 15:10:28.199, 48 (72) at 15:11:00.409, 24 (36) at 15:11:32.614, 00 (0) at 15:12:04.889. ID50 remained 64 (100) throughout. L1 2–10 V LCD scaling and independent circuit association confirmed, including intermediate and zero values. Together with L2 tests, supports a shared U8 0–100 voltage-mode command decoder, conditional on validated actuator type (ID12 offset21 for L1, ID14 offset17 for L2). Codes 1/2 denote voltage modes; suppress percentage publication for code 0 or unknown type. L1 0–10 V explicit type confirmation and L1 three-state behavior remain pending; L2 0–10 V intermediate LCD comparison remains pending. No measured output voltage or actual valve feedback. Documentation only; no runtime behavior changed.
