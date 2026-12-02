# 2026-12-02 — ESP32 proof of concept (local Finnish time)

Reused ESP32-WROOM-32D previously running an I2C MCP9808 temperature sensor. GPIO16/17 were not configured as UART in that YAML. Initial hookup caused EH-203 LCD to blank when USB power was applied. Disconnected hardware and investigated.

Open-circuit AC between grounds: 23 V with dock, 18 V with laptop on battery, up to 25 V with previously working USB-RS232 adapter. No DC reported for the initial measurement. These are voltage observations, not leakage-current or insulation tests. MAX3232 supply 3.3 V, charge pumps approximately +/-6 V. Original adapter approximately +/-9 V. No hardware modifications needed for subsequent successful bench test.

OTA handshake rejected after API key change; serial installation selected instead. CP210x USB bridge VID 10c4 PID ea60 detected. esptool.js reported invalid packet headers and bootMode 0x13 downloadMode false. Working manual sequence: press EN, press BOOT while EN held, release EN, keep BOOT held during programming, release BOOT afterwards. Normally BOOT need only be held through entering download mode.

- 12:13:54: first ID 18 TX logged; 4800 8N1, 15 s interval.
- 12:14:54 and 12:15:09: successful RS232 loopback, identical TX/RX 02 81 02 00 12 95.
- RS232 idle output -6 V measured.
- 12:18:24: malformed RX 02 81 02 80 12 95 (expected checksum 15); origin unknown.
- 12:18:39: no reply logged.
- 12:18:54: first valid response 02 0A 04 00 12 FE 66 84; LCD normal.
- 12:19:09 through 12:22:09: 13 further valid replies. Header sequence 0A,12,1A,22,2A,32,3A,2E,06 (then 06 repeated); all data FE 66 = -4.10 C. SUM8 valid for all 14 replies. Header meanings unknown.

Hypothesis: previous firmware left GPIO17 / MAX3232 TTL transmitter input in an undefined or non-idle state, potentially causing a BREAK or spurious traffic. GPIO16 also lacked UART configuration, but its direction is different. No controlled reproduction or pre-fix waveform capture, so causality is not proven. The new firmware established normal idle and successful communication; LCD remained functional. Do not deliberately reproduce the fault. The observed ground voltages alone do not explain the behavior, and galvanic isolation remains a separate safety consideration.

Next: validate external component compilation, real sensor value in Home Assistant, timeout/recovery, startup behavior and ESP8266 compatibility.

## First external component — physical acceptance, 2026-12-02

PR #1 implementation compiled successfully with ESPHome 2026.11.2 (ESP-IDF, ESP32-WROOM-32D). Both GitHub Actions protocol test runs succeeded.

- 12:28:30: native ESPHome sensor published Outdoor temperature = -4.10 °C from ID 18.
- 12:30: Home Assistant showed -4.10 °C via ESPHome Native API.
- 12:31: EH-203 powered off; ESP32 remained powered. Home Assistant showed Unknown rather than a stale measurement.
- 12:32: EH-203 powered on; Home Assistant recovered to -4.10 °C without an ESP32 restart, per operator acceptance test.

Result: initial ESP32 read-only sensor, end-to-end integration, loss of controller communication and automatic recovery all passed. Exact recovery latency and OTA installation method were not recorded. ESP8266, extended polling, reset-time electrical behavior and permanent installation safety remain unverified. No change to component source was made for this documentation checkpoint.

## PR #2 — shared polling engine

PR #1 merged. PR #2 expands to four optional temperatures (IDs 18 outdoor, 20 L1 supply, 21 L1 room, 24 DHW supply) from the Manager's confirmed evidence. Uses one fixed-buffer UART reader, one in-flight request, a 150 ms quiet guard, and per-sensor failure publication. ESP32/ESP8266 share read_byte(); ESP8266 example switches to experimental software UART GPIO4/5 to avoid ROM logs on UART0. No hardware validation for this change yet.

### PR #2 — ESP32 physical acceptance, 2026-12-02

ESPHome 2026.11.2 / ESP-IDF build installed; all four entities displayed in Home Assistant. Three GitHub Actions protocol test runs succeeded. 12:40:13–12:42:58: 12 complete polling cycles, 48 finite sensor publications: ID 18 -4.10 °C, ID 20 41.30 °C, ID 21 25.00 °C, ID 24 25.10 °C. Publication spacing approximately 200 ms; Device Builder API client disconnected during the first cycle without interrupting polling.

Power-loss and sensor-fault test: 12:44:59.409–12:45:04.418 all four IDs timed out; each published NaN. At 12:45:13, IDs 18, 20 and 24 recovered; ID 21 reported Sensor disconnected and published NaN. The same three valid values and isolated room sensor fault repeated at 12:45:28. Home Assistant showed the room sensor as Unknown and the other three values normally. This demonstrates per-channel failure handling and automatic recovery from loss of controller communication. Room sensor restoration has not yet been observed in the supplied logs.

Next: independently configurable measurement intervals, followed by conservative startup/configuration probe (distinguish disabled, unsupported, sensor fault and communication error). Keep fixed-size buffers and a single UART owner. ESP8266 hardware validation remains pending.

## PR #3 — independent measurement intervals

PR #2 merged. Each configured temperature now has an independent interval, inheriting the existing platform-level 15 s default unless overridden. Bounds 2 s–24 h, initial poll for every configured slot, round-robin selection of due slots, no catch-up bursts, unsigned millis() subtraction across rollover. Fixed-size scheduler storage, existing parser, timeout and one UART owner retained. Example intervals: outdoor 60 s, L1 supply 15 s, L1 room 60 s, DHW 10 s. Added host scheduler tests; physical acceptance pending. Startup/configuration probing intentionally deferred to PR #4.

### PR #3 — ESPHome code-generation correction

First ESPHome 2026.11.2 build generated set_update_interval(15000) for OumanComponent, which now derives from Component instead of PollingComponent. The shared YAML update_interval is a scheduler fallback, not an ESPHome PollingComponent setting. Preserve the original config and remove that key only from the copy passed to cg.register_component. Nested sensor intervals and UART registration remain unchanged. Added a Python regression test exercising to_code with lightweight API doubles. Real ESPHome rebuild remains pending.

### PR #3 — ESP32 physical acceptance, 2026-12-02

Corrected commit 29fd43c compiled and ran on ESPHome 2026.11.2 / ESP-IDF. Both post-fix Actions runs passed (protocol, scheduler and code-generation regression). The room sensor resistor was restored; ID 21 again published 25.00 °C at 12:52:24.532. The Device Builder API client disconnected without interrupting measurements.

Independent 10/15/60 s intervals confirmed by timestamped logs. Outdoor publications at 12:52:24.002, 12:53:24.008 and 12:54:24.013; room at 12:52:24.532, 12:53:24.559 and 12:54:24.577. Simultaneously due measurements completed serially, without observed UART errors in normal operation.

Controller power-loss regression: all four IDs timed out and published NaN by 12:56:30.526. After controller power returned, valid publications recovered independently: ID 24 at 12:56:39.052 (25.10 °C), ID 20 at 12:56:40.718 (41.30 °C), ID 18 at 12:57:24.059 (-4.10 °C), ID 21 at 12:57:27.384 (25.00 °C). Fast intervals continued normally through 12:58:10.755. Exact power-switch times not recorded. No ESP32 reboot reported. PASS for the agreed ESP32 bench acceptance; ESP8266 and permanent installation remain unverified.

Operator preference: retain short intervals during testing, consider 60 s or slower for routine monitoring in production. No default changes in this checkpoint. Future probe should distinguish a real configuration disable from a sensor fault or temporary loss of communication; consider a serialized refresh of configured channels after confirmed connection recovery. No code change in this acceptance commit.

## PR #4 — automatic capability probe

PR #3 merged. Probe at startup, every 24 h by default (30 s–24 h configurable), after detected all-polled-channel outage recovery. Only canonical reads 1 and 17 added; verified 31-byte data layouts from Manager firmware 2.15 fixture and model/version decoder from backup.py. ID17 offset 3 = 02 observed configured L1 room; 0C previously observed unassigned. Suppression limited to firmware 2.15, unknown/failed probe falls back to measurement polling. No other routing offsets used for suppression. Sensor fault and rejection backoff minima 120/600 s; timeout retains configured cadence. Probe failure retries at most 60 s; no manual HA button. 37-byte fixed buffer, no serial number logged. Host tests for parser, policy, probe timing, recovery tracking and scheduler transitions; physical acceptance pending.

### PR #4 — initial bench acceptance

ESP32 ESPHome 2026.11.2 build succeeded. At 13:05:50.766 periodic probe started, 13:05:50.886 identified firmware 2.15, 13:05:51.206 recognized enabled L1 room routing, 13:05:51.211 completed (445 ms). All four temperatures published by 13:05:52.107. All Actions passed; operator merged PR #4. Disable/re-enable, fault backoff and full link recovery remain pending physical acceptance.

## PR #5 — extended temperature measurements

Operator factory-reset isolated bench controller and enabled L1/L2/LV basic regulation. Resistive sensor simulation present on T1–T5 and T7–T11; T6 vacant. Expand from four to eight optional temperature channels using Manager's monitoring.py evidence: IDs 23, 25, 26, 33. The new labels are provisional until LCD comparison and preferably individual controlled sensor changes. Keep legacy slot indices and existing probe policy; use 16-bit link mask with capacity assertion, and log selected ID17 offsets at DEBUG. No raw identity data, no speculative T6 or T10/T11 mapping. New backup not yet supplied. No controller writes.

### PR #5 — ESP32 integration acceptance, 2026-12-02

ESPHome 2026.11.2 firmware compiled 13:14:36 +0200, installed on ESP32 and connected to HA. Screenshot confirms eight finite entities: ID18 -4.10, ID20 41.30, ID21 25.00, ID24 25.10, ID23 24.20, ID25 52.50, ID26 41.50, ID33 21.40 °C. All four new values agree with earlier Manager observations. Logs show continued serialized polling, including ID26 publication intervals of 15.035 and 15.009 s. Operator reports prior physical changes were tested in Manager; independent raw captures of those changes were not supplied in this session. Both Actions runs for a496f01 passed. 

Periodic probe 13:17:05.745–13:17:06.194 (449 ms), ID1 firmware 2.15, ID17 selected offsets 3/7/8/9/10/11/12/15/16/19 = 02 04 0C 0C 09 0C 0C 0A 08 0C. These selected bytes match the earlier Manager 2.15 factory-reset fixture. L1 room routing enabled; outdoor publication resumed at 13:17:06.501. Other routing semantics remain provisional and no additional suppression is enabled. PASS for eight-channel publication and probe diagnostics. PR4 disable/re-enable, adaptive fault intervals and recovery after a complete outage with eight channels remain unverified physically. ESP8266 untested. No personal network identifiers or raw identity bytes retained in this entry.

## PR #6 — conditional T6 and targeted input diagnostics

PR #5 merged. Manager PARAMETER_MAP and monitoring.py establish ID27 as context-dependent: physical T6 route 05 at ID17 offset8 (L2 room) or offset9 (free temperature); pressure/wind or bus cannot be interpreted as temperature. Add optional generic T6 sensor, firmware 2.15 only, with validated matching routing reads bracketing each sample, no publication on ambiguous/changed/failed routing. No atomic snapshot guarantee. Keep normal polling for previous eight sensors. Optional diagnostic_probe (default false) reads only fixed two-byte candidates IDs19,22,28–32,34,41 after successful probe and logs raw hex. Both public 2.15 fixture captures show ID34 and 41 = 0D5C; earlier Starttitoiminta checkpoint removing T5/T9/T10/T11 changed ID33,34,41 to zero but cannot individually identify T10/T11. No speculative named entities. Physical acceptance and controlled input perturbation pending. No writes.

### PR #6 — firmware compatibility policy and first physical diagnostic results, 2026-12-02

Operator reports earlier ESP8266 reader working on a friend's 1.4x controller. Manager backup.py observed legacy 1.43 profile (two field captures) and modern 2.15/2.16 profile agree on ID1/17 payload length 31 and ID18–34/41 length 2; differences at IDs58/59 and 60–66 are outside current temperature polling. Remove exact 2.15 routing gate for recognized EH-203 identity; maintain strict framing, checksum, ID echo, known route values and conflict checks. Log warning on versions other than bench-tested 2.15. Structural equivalence is not semantic proof; legacy current-component/T6 physical acceptance remains pending. Tests include 1.43, 1.46, 2.16, invalid identity and pressure exclusion. No write support.

Original PR6 ESP32 build runs on ESPHome 2026.11.2. Two probes 13:24:30.795–13:24:33.014 (2.219 s) and 13:25:33.025–13:25:35.316 (2.291 s) returned identical routing bytes, T6 suspended and NaN, diagnostic IDs19,22,28–32 = 0000, ID34/41 = 0D5C. All eight existing sensors resumed valid publication after both probes. T10/T11 individual mapping remains unresolved; active T6 test and modified compatibility build remain pending. No network identifiers retained.

### PR #6 — input mapping and recovery checkpoint, 2026-12-02

Following the agreed isolated resistor-change sequence, ID34 alone changed from 0D5C (34.20 C) to 0406 (10.30 C) at 13:29:23.746; ID41 remained 0D5C. At 13:32:34.918 ID34 remained 0406, while ID41 became 09D8 (25.20 C) at 13:32:35.120. This identifies ID34 as T10 and ID41 as T11 assuming the operator followed the requested individual T10 then T11 perturbations; explicit separate confirmation of resistor identity not yet supplied. Add optional t10_temperature and t11_temperature, ordinary signed temperature decoding/sentinel, keep T6 at slot 8 and prior slots unchanged. Remove these IDs from diagnostic-only reads to avoid bypassing the decoder. Regression tests cover captured values, sentinel, 11-slot link mask and codegen.

Recovery PASS: 13:29:21.583 detected communication recovery, 13:29:23.976 completed probe, all eight active channels refreshed by 13:29:25.725 (4.142 s total). Second outage: ID1 and ID17 timed out at 13:32:30.858 and 13:32:32.529; partial probe completed at 13:32:32.535. Normal polling detected recovery at 13:32:32.735, successful probe completed at 13:32:35.137 and all eight active channels refreshed by 13:32:36.854 (4.119 s). T6 remained NaN and suspended. Exact power-switch times not recorded. Both 2407086 Actions passed before this change. New entity firmware build and active T6 test pending; no new legacy hardware evidence. No writes.

### PR #6 — eleven-input ESP32 acceptance, 2026-12-02

Both host Actions runs for 00a63b5 passed. With diagnostics disabled, a power interruption caused ID17 and ordinary temperature reads to time out, including IDs34/41. Recovery detected at 13:37:42.343, successful probe completed at 13:37:43.003, all ten active channels refreshed by 13:37:45.151 (2.808 s). T10 published 10.30 C and T11 25.20 C, matching prior perturbation values. T6 was still suspended. At 13:38:43.436 the next periodic probe observed ID17 offset8 change 0C to 05, recognized L2 room route, completed at 13:38:43.443; ID27 published 30.50 C at 13:38:44.316 (873 ms later). All eleven temperature channels published finite values by 13:38:46.319. No ESP32 restart reported. PASS for T6 activation, T10/T11 entity publication and ten-channel recovery. Physical T6 free-temperature/pressure/wind transitions, L1 disable/re-enable, adaptive sensor-fault backoff and legacy hardware remain unverified. One ESPHome component operation warning (59 ms vs 50 ms threshold) at batch recovery reset, likely logging overhead but root cause not measured. Consolidate per-channel UNKNOWN reset DEBUG logs into one batch summary, preserving scheduler/state behavior; timing regression not yet physically measured. No writes or personal network identifiers.

### PR #6 — T6 role-change acceptance, 2026-12-02

ESP32 running the 13:34:58 build (before the recovery-log-only optimization). HA screenshots show T6 at 30.50 C and Unknown while all other ten channels retain valid values. At 13:41:44.307 probe started; ID17 at 13:41:44.788 showed offset8 05 -> 0C and offset11 0C -> 05, consistent with switching T6 from L2 room temperature to wind compensation. At 13:41:44.795 ID27 state DISABLED, interval 0 ms; probe complete (488 ms). NaN published at 13:41:44.893 (98 ms later). All ten remaining temperatures published by 13:41:47.293; polling continued through the supplied log. PASS for temperature-to-wind transition and HA state isolation without reflashing. Screenshots have matching firmware compile timestamps; neither raw screenshots nor network identifiers committed. Both Actions runs for 13f9837 passed. No new code changes in this checkpoint. The log-only optimization has not yet been measured on hardware; free-temperature and pressure transitions, L1 disable/re-enable, adaptive sensor-fault backoff and current ESP8266/legacy firmware testing remain outstanding. PR6 core ESP32 temperature acceptance complete.

## PR #7 — control-process monitoring

PR #6 merged. Manager monitoring.py and PARAMETER_MAP.md establish ID15[14] L1 calculated final target, ID16[1:3] DHW setpoint BE/10, ID51[0] DHW valve command 0–100%, ID45[1] bits 3/4 commanded relay states. ID15[26] is a strong L2 target candidate but lacks independent LCD confirmation; expose only as explicitly named opt-in candidate. ID49/50 not verified as percentages, do not expose. Add six optional numeric sensors, relays 0/1 with NaN on unavailable response. Keep all eleven previous indices, T6 policy and one UART owner. Reuse shared block replies for sibling slots due at transaction start, independent intervals otherwise; expand link bit mask to 32 bits. Exact expected data lengths 31 (15/16), 1 (51), 2 (45), buffer unchanged. Host regression tests based on existing Manager fixture and LCD sweep; ESP32 hardware acceptance pending. Manager alpha release deferred per operator preference; update shared protocol documentation only for newly established findings. No writes or physical feedback claims.

### PR #7 — initial ESP32 acceptance, 2026-12-02

ESP32 user log 13:52:20–13:53:00 confirms finite L1 final target 28 C, L2 candidate 46 C, DHW command 100%, R1/R2 command 0/0 and continued temperature publication. Both ID15 values published at 13:52:41.605; relay pairs at 13:52:27.228/229, 13:52:42.236 and 13:52:57.251, consistent with shared-block reuse. DHW valve publication intervals 10.013 and 10.002 s. ID16 setpoint not visible in excerpt; L2 target LCD comparison and relay transitions remain pending. Initial CI failed compiling test-only checksum expressions (0xfe+8 and 0xfe+16 parsed as invalid numeric literals); add whitespace. No component behavior change. No new firmware gates or writes.

### PR #7 — L2 target LCD comparison, 2026-12-02

Operator reports LCD L2 Menovesi: “Käyrän muk. 46C”, matching ID15[26] published 46.00 C at 13:52:41.605. This is a baseline LCD curve-value match, not independent proof of final corrected target semantics: earlier Manager experiments distinguished offset15 base from offset26 changes under shift, autumn and shutdown. Rename pre-merge YAML key to l2_target_temperature, retain qualification in docs and code. Next compare LCD corrected/final target under nonzero correction, preferably one controlled change. Both Actions runs for 523464c passed. No decoder or timing changes.

### PR #7 — L2 corrected target acceptance, 2026-12-02

Following +5 °C L2 parallel shift, operator reported LCD Yhteisvaikutus = 51 °C. At 14:00:45.209 ESPHome published L2 ID15[26] = 51.00 °C (baseline 46.00 °C) and L1 ID15[14] = 27.00 °C. PASS for L2 corrected target mapping on bench firmware 2.15, consistent with earlier Manager compensation experiments. ID15[15] base mapping remains supported by earlier raw captures; current log does not independently show that offset. Regression uses reconstructed payload, not a new raw capture. No change to decoder or scheduling. DHW setpoint and relay transition acceptance still pending. No new writes.

### PR #7 — L1/L2 valve diagnostic preparation

Both CI runs for 25f34f3 passed. Manager earlier motor-type experiments show ID49/50 have one-byte payloads; ID50 varied 0/2/11/20 under motor configuration changes, not sufficient to establish percentage semantics. Extend existing opt-in diagnostic_probe to IDs49 and 50; exact one-byte frame validation, log hex plus decimal, no HA entity or scaling. Tests cover 0,50,100,255 raw and wrong payload length. Isolated bench comparison of electrical manual LCD commands (one circuit at a time) pending. Set probe_interval 30s temporarily; keep loads disconnected. No new firmware gates or writes. 


### 2026-12-02 — independent L1/L2 valve command diagnostics

Bench EH-203 2.15, ESPHome PR #7. ID49 (one-byte payload) changed 0 → 3 → 45 → 88 → 100 at 14:50:03.134, 14:50:35.345, 14:51:07.566, 14:51:39.778 and 14:52:12.040, while ID50 remained 0. Operator confirmed final L1 LCD 100%. Subsequently L2 was tested with 0–10 V actuator configuration: ID50 rose 29 → 72 → 100 at 14:54:21.209, 14:54:53.423 and 14:55:25.657, while ID49 remained 100. Operator confirmed L2 LCD left at 100%; both raw values remained 0x64 at 14:55:57.703/909. Independent circuit association and upper endpoint agreement established. Intermediate samples are not paired with simultaneous LCD readings; exact 1:1 intermediate scaling, L1 actuator configuration during this test and three-state behavior remain unverified. Operator noted LCD permits 74 and 76 but not 75 in L2 voltage mode; cause unknown. Rising raw values may indicate an internal ramp/estimated position, not measured physical feedback. Retain diagnostic-only handling until intermediate plateau and return to zero are verified. ID16 DHW setpoint repeatedly published 58.00 °C in same bench logs (e.g. 14:56:05.496). No writes or release changes.


### 2026-12-02 — L2 descending command and three-state negative test

With L2 configured for 0–10 V, ID50 fell 100 → 64 → 21 → 0 at 14:57:34.610, 14:58:06.888, 14:58:39.099 and 14:59:43.615; operator confirmed LCD L2 0%. ID49 stayed 100. Both endpoints and directions are established for L2 voltage mode, but simultaneous intermediate LCD/raw comparison remains pending. Operator then restored L2 three-state actuator type and exercised electrical manual control: ID50 stayed 00 at 15:00:48.040, 15:01:20.297, 15:01:52.501 and 15:02:24.793, while ID49 remained 64. No response to tested three-state manual commands; zero must not be interpreted as physical closed position. Earlier Manager captures establish actuator type at ID12 payload offset21 (L1) and ID14 offset17 (L2), codes 0 three-state, 1 0–10 V, 2 2–10 V. Proposed future monitoring: validate actuator configuration and suppress percentage entities for three-state or unknown type, never infer physical feedback. 2–10 V and L1 three-state behavior remain unverified. Keep ID49/50 diagnostic-only for now. No new code or writes. 


### 2026-12-02 — L2 2–10 V command scaling confirmed

Operator configured L2 for 2–10 V and reported that LCD percentage matched the diagnostic values, including intermediate settings. ID50 raw U8 samples: 00 (0) at 15:05:06.048, 1C (28) at 15:05:38.322, 34 (52) at 15:06:10.520, 4A (74) at 15:06:42.735, 64 (100) at 15:07:14.939. ID49 remained 100. Operator explained earlier incomplete comparisons were caused by changing settings before the next diagnostic probe. This confirms L2 2–10 V command scaling 1:1 with LCD, not actual output voltage or valve position. Together with 0–10 V endpoints and three-state negative test, supports type-conditional monitoring; codes 1 and 2 are voltage modes, code 0 must not be interpreted as percentage feedback. L1 voltage-mode intermediate comparison and explicit actuator-type confirmation remain pending. No new decoder or writes in this documentation commit.


### 2026-12-02 — L1 2–10 V descending command scaling confirmed

Bench EH-203 2.15. Following the requested L1 2–10 V manual-control test, operator reported 100 → 0 with matching LCD values. ID49 raw U8: 64 (100) at 15:10:28.199, 48 (72) at 15:11:00.409, 24 (36) at 15:11:32.614, 00 (0) at 15:12:04.889. ID50 remained 64 (100) throughout. L1 2–10 V LCD scaling and independent circuit association confirmed, including intermediate and zero values. Together with L2 tests, supports a shared U8 0–100 voltage-mode command decoder, conditional on validated actuator type (ID12 offset21 for L1, ID14 offset17 for L2). Codes 1/2 denote voltage modes; suppress percentage publication for code 0 or unknown type. L1 0–10 V explicit type confirmation and L1 three-state behavior remain pending; L2 0–10 V intermediate LCD comparison remains pending. No measured output voltage or actual valve feedback. Documentation only; no runtime behavior changed.


### PR #8 — adaptive L1/L2 valve command sensors

Append slots 17/18 without changing prior slot indices. Only configured valves add type probes (ID12/14, 31-byte data); valid identity required. Voltage modes 1/2 allow one-byte ID49/50, range 0–100. Three-state or unknown type suspends polling and publishes NaN, reconsidered on periodic probe; failed configuration probes retry within 60 s. Each active sample is bracketed by matching type reads, not atomic. Invalid/missing replies, type change or >100 raw value never publish a finite command. Preserve diagnostic raw logging when explicitly enabled. auto_probe required. Host parser/policy and codegen regressions added; real ESPHome compile and bench acceptance pending. Manager PR #55 unchanged; no writes or release changes.


### 2026-12-02 — PR #8 physical Home Assistant acceptance

Operator confirmed ESP32 integration works and supplied four Home Assistant screenshots. Observed valve entity state pairs (L1/L2): Unknown/Unknown in three-state configuration, 0%/100% with both voltage modes enabled, 0%/Unknown after L2 returned to three-state, and Unknown/Unknown after both returned to three-state. Other visible process and temperature entities continued reporting plausible values (e.g. L1 supply 41.30 °C, L2 supply 41.50 °C, DHW command 100%, outdoor −4.10 °C); T6 remained Unknown as expected for its previous non-temperature configuration. This establishes physical build/deployment and independent activation/deactivation at the HA publication boundary; no raw serial timing or exact voltage subtype is inferred from screenshots. The operator explicitly waived repeating the controller power-cycle test for this increment, given prior recovery tests. PR #8-specific outage recovery remains untested, not marked passed. ESP8266 and legacy firmware physical acceptance remain pending. No controller writes. The existing HA display name 'L2 calculated target candidate' remains in the screenshots; this is a label, not evidence that the earlier confirmed ID15 target decoder changed.


### PR #9 — informational read-only heating curves

Reuse Manager curve decoder layout for ID65/66 (31 bytes); active three/five points, signed internal X, conventional endpoints. Optional text JSON and calculated base curve temperature share one polling slot per circuit, default 15 min. Numeric estimate requires existing raw outdoor channel and uses linear interpolation with endpoint clamping, no corrections. Legacy 1.xx explicit rejection permits provisional ID12/14 fallback, no timeout fallback. Invalid read clears curve cache and publishes unavailable JSON/NaN. Slow curve slots excluded from live outage mask when live slots exist; recovery refresh includes curves. Added host decoding/interpolation and codegen tests; physical firmware compile and LCD comparison pending. No writes or Manager changes.


### 2026-12-02 — PR #9 physical ESP32/Home Assistant acceptance

Operator supplied HA screenshots confirming firmware deployment and the following sequence on the EH-203 2.15 bench. At 15:34:26/27, L1/L2 JSON showed mode 3, provisional false, active points L1 (-20,58),(0,41),(20,18) and L2 (-20,62),(0,42),(20,20). At 15:37:00 both changed to mode 5: L1 (-20,58),(-10,49),(0,41),(10,29),(20,18); L2 (-20,62),(-10,52),(0,42),(10,31),(20,20). Following requested LCD edits, L1 JSON at 15:39:04 changed X2 -10 to -8 and Y2 49 to 45; L2 unchanged. With outdoor -4.10 C, HA showed L1/L2 estimated base curve temperatures 43.05/46.10 C, matching local linear interpolation. Return to mode 3 at 15:41:08/09 restored the active three-point JSON and calculated 44.49/46.10 C, matching expected display precision. Corrected targets stayed 25/46 C in the last two screenshots; measured supplies 41.30/41.50 C. This confirms HA publication, curve-mode transitions in both directions, independent coordinate update and numerical interpolation on this bench. Screenshots do not establish controller interpolation algorithm, legacy fallback, actual wire timing, or ESP8266 compatibility. No repeat outage test performed. No controller writes from the component; LCD changes performed by operator. Both implementation CI runs passed. Manager unchanged.
