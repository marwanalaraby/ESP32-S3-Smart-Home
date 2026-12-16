# M2 implementation - Round 3

## Round 7A mapping update

Use the current [Nano GPIO map](gpio-map.md) and [electrical review](electrical-safety.md). Earlier carrier pin references below are historical. All physical paths remain inhibited; controller logic is unchanged.


## Round 6 integration note

The existing controller remains authoritative. [Scheduling](scheduling.md) now supplies trusted-clock, fresh, durably claimed events through its existing schedule interface; [saved settings](persistent-configuration.md) apply only after storage acknowledgement. Startup remains Manual and all physical gates stay disabled. Prior statements below deferring the shared clock/editor/persistence describe the earlier implementation round. No hardware acceptance is inferred from host/build/browser results.

December 14, 2026. **Production software logic and inhibited hardware boundaries. No M2 sensor, relay, strip or ESP32 execution has been physically tested.** This round does not implement a dashboard, Wi-Fi, NTP, a scheduling service or M6.

## Architecture and ownership

| File | Responsibility |
| --- | --- |
| `src/features/m2_lighting/m2_logic.h/.cpp` | Pure C++ configuration, sensor validity/interpretation, manual/automatic decisions and validated schedule requests |
| `src/features/m2_lighting/m2_lighting.h/.cpp` | Bounded Arduino sensor polling, core service, diagnostic messages and lifecycle integration |
| `src/features/m2_lighting/m2_outputs.h/.cpp` | Inhibited relay/RGB boundary; records computed requests and reports physical state Unknown |
| `include/m2_hardware_config.h` | Disabled sensor, relay and strip flags; compile-time prohibition on activating deferred output drivers |
| `tests/test_m2_logic.cpp` | Actual production-core and inhibited-output host tests, including independence from E2 |

`main.cpp` initializes E2 and M2 separately, then updates E2 first and M2 second using the same monotonic timestamp before servicing the original five-second heartbeat. No E2 implementation, E2 test, GPIO allocation or PlatformIO configuration is replaced. M2 owns GPIO6, not E2's GPIO4; two physical HC-SR501 units remain mandatory.

## Three distinct state planes

1. **Requested:** `requestedManual` stores explicit manual settings; `automaticScene` stores the scene permitted by automatic decisions or a validated schedule event.
2. **Computed:** `computed` is the current logical relay/strip request after mode, sensor and scheduling rules.
3. **Physical:** `OutputStatus` reports each device as `PhysicalState::Unknown`. No relay state, strip color, output transmission or electrical feedback has been observed. An OFF request is not proof of an inactive circuit.

`InhibitedOutputs::apply()` only records the computed value. It has no GPIO, buffer-enable or LED-library calls. Both driver-implemented flags, hardware-enable flags, feedback availability and output-transmission-attempted flag remain false. Compile-time assertions reject changing relay/strip enable flags until their real electrical backends are implemented and reviewed. No library was added solely to represent RGB values.

## Defaults and validation

Defaults are engineering choices, not numeric university requirements:

| Setting | Default / range |
| --- | --- |
| Mode / output requests | Manual; relay1/relay2/strip OFF |
| Stored RGB / brightness | White 255/255/255; brightness 64 on a 0..255 scale |
| Motion inactivity | 10,000 ms; valid 1..2,147,483,647 ms |
| PIR warm-up | 60,000 ms; valid 0..2,147,483,647 ms |
| Sensor polling | 100 ms; positive bounded interval |
| Sensor freshness | 1,000 ms; positive bounded interval, at least the poll interval |
| Candidate LDR threshold / margin | Center 1800, hysteresis 200 raw ADC counts |
| Candidate LDR polarity | DarkWhenHigher; **unverified** |
| LDR calibration confirmed | false |
| Sensor reads / relay hardware / strip hardware | false / false / false |
| Trusted clock verification | false |

The ADC interface uses 12-bit raw counts 0..4095. Threshold and hysteresis must keep both thresholds inside that range, with a positive margin and valid polarity enum. Signed command fields are checked before narrowing: ON/OFF accepts 0 or 1, relay channel accepts 0 or 1, RGB/brightness accept 0..255. Invalid commands/configuration do not partially change valid state. A future JSON parser must also reject integers outside the C++ field range before constructing a request.

## PIR and LDR processing

The adapter contains the GPIO6 digital read and GPIO1 ADC1 path, gated by the disabled sensor flag. It performs at most one frame acquisition per due update, without delay or catch-up loops. Disabled frames explicitly say unavailable with raw value -1; they are not fabricated LOW/dark measurements. Actual analog conversions would be bounded synchronous ADC operations, not a sensor wait loop.

The core receives a `SensorFrame` with separate PIR/LDR availability, the PIR level and signed raw LDR value. It ignores PIR motion during warm-up and requires a new eligible frame after warm-up; ticking alone cannot replay a startup HIGH. Missing, stale, out-of-range or uncalibrated data cannot establish the valid-dark-plus-motion condition. A valid HIGH refreshes activity only when a new frame is ingested. Cached HIGH does not refresh its timestamp; invalid freshness eventually forces OFF. A valid continuously HIGH indication keeps automatic lighting active while fresh samples continue.

For DarkWhenHigher, raw >=2000 classifies Dark and raw <=1600 classifies Bright using the candidate defaults. DarkWhenLower reverses those meanings. Inside the band, retain a known classification; initial Unknown remains Unknown. Invalid/stale data resets classification, so stale darkness is not silently revived by a later in-band sample. These are ADC thresholds, **not lux**.

Calibrate the actual module supply, polarity, bright/dark range, noise and thresholds before setting `calibrationConfirmed=true`. Even after readings are enabled, a plausible digital level or in-range ADC count does not prove a sensor is connected or healthy: the simple PIR/LDR modules provide no independent continuity/fault channel. Availability is an explicit software input, not an electrical self-test.

## Manual and automatic behavior

Manual requests use `setManual(LightingRequest)`, `setMaster`, `setRelay`, `setStrip`, `setColor` or `setBrightness`. Changes to color/brightness retain existing ON/OFF flags. Master ON/OFF changes all three logical device flags; individual controls change only their target. Sensor motion, brightness or invalid readings never override explicit Manual settings. RGB zero/brightness zero may request a dark color without changing the strip's logical ON flag; no physical illumination is inferred.

Automatic mode requires fresh, warm, available PIR plus a valid calibrated LDR classified Dark. A HIGH activates the configured scene; repeated HIGH frames extend its last-HIGH timestamp. With LOW, expire at the configured inactivity interval relative to the last observed HIGH. Bright/Unknown/invalid sensors force computed OFF and clear old activity. It takes new valid motion to establish a new hold after such an interruption.

Both mode transitions clear ON requests, activity and pending schedule state, with immediate computed OFF. Automatic requires a new sensor frame after entry. Automatic-to-Manual does not restore an old ON scene. Re-selecting the current mode is idempotent. Runtime automatic configuration changes validate atomically, restart sensor history/warm-up and require fresh classification; Manual requests remain protected.

Timing uses unsigned elapsed arithmetic and regular polling. No full unobserved 32-bit cycle can be reconstructed from a single `millis()` value. Freshness and activity have distinct roles: a long inactivity timeout cannot make stale sensor data valid.

## Control and schedule interface

`m2::Lighting::control()` exposes the validated core commands for a future dashboard/time service; `status()` and `outputStatus()` provide the separate state planes. Serialize all access in application-loop context. A future HTTP callback must pass validated commands to that owner rather than driving GPIOs or mutating state concurrently.

Example logical manual request, not executed by startup:

```cpp
// Accepted only in Manual; values are validated before narrowing.
roomLighting.control().setManual({1, 0, 1, 255, 128, 0, 64});
// Inspect requested/computed state separately from outputStatus().relay1/strip.
```

Schedule precedence is an engineering policy, not an additional university rule:

1. Electrical inhibition/unknown feedback always remains in force.
2. Manual mode rejects schedule requests, protecting explicit user settings.
3. Automatic normally uses its default scene and local valid sensors without civil time.
4. A trusted future time service may call `setClockVerified(true)`, then `submitSchedule(LightingRequest)`. The same request-value validator is used as for Manual. It changes the automatic scene only; it cannot bypass sensor validity, darkness or motion.
5. An all-OFF scheduled scene stays OFF; an ON scene still needs the automatic conditions.
6. If clock validity is lost after a schedule is active, suspend computed output. Restoring clock validity alone does not replay the old scene: require a new verified schedule event.
7. A mode change clears schedule state. Without any active schedule, local automatic control needs no civil clock.

Only the trusted time service may establish clock validity; a dashboard payload must not assert that fact itself. M2 contains no wall-clock calculation, timezone, recurrence storage, NTP or schedule editor. Those services and event authentication/delivery remain later work. Schedules are **not fully functional** in Round 3.

## Relay and RGB status

Relay21/47 and strip7 retain their provisional allocation. No relay GPIO is initialized, no active-low level is guessed, and no strip/data/buffer call occurs. The pure output boundary supports all requested flags, RGB and brightness values, but real relay and WS2812B electrical drivers remain **not implemented**.

RBS16464 is now identified by vendor documentation as a 3 V module with active-low intent. Supply tolerance, input pull-up/current, coil demand and reset behavior remain unverified. Do not use the former hypothetical 5 V relay-coil budget as this part's rating. See [electrical review](electrical-safety.md) for primary vendor sources and missing circuit details.

The strip still needs validated 5 V distribution, common reference, HCT125 enable/data defaults and power sequencing, 330 ohm data path, 1000 uF bulk capacitor and missing local 100 nF bypass. Its exact revision/timing/current and the carrier pinout remain unverified. A later pinned driver library can be chosen after electrical review; control logic will remain independent of it.

## Verification procedure

From the repository root:

```powershell
python tools/run_host_tests.py
python tools/check_gpio_map.py
python -m platformio run -e waveshare_n8r8
```

The host command runs the original E2 suite and a separate M2 suite against production sources, with strict warnings and no Arduino/network simulation. M2 also links the actual unchanged E2 logic for the independence case. Per-suite outputs remain under ignored `.pio/host-tests/e2/` and `/m2/`.

### Actual results, December 14, 2026

All three commands completed successfully. Host execution used existing MSVC 19.51.36263 with `/std:c++14 /permissive- /W4 /WX /EHsc`; the firmware compiled the production code under its unchanged GNU C++11 setup. No compiler dependency was installed.

| Check | Actual result |
| --- | --- |
| Original E2 suite | 22 passed, 0 failed; source/tests unchanged |
| M2 suite | 45 passed, 0 failed |
| Combined host command | Exit 0; 67 cases passed |
| GPIO consistency | Exit 0; 15 unique source/document allocations |
| Standard firmware build | Exit 0; SUCCESS, 23.29 seconds |
| Build memory | Internal RAM 18,788 bytes; application flash 271,905 bytes |

The M2 cases cover startup; manual ON/OFF/individual outputs/color/brightness; invalid commands/configuration; calibrated dark/motion combinations; timeout and repeated/continuous HIGH; both hysteresis polarities and boundaries; invalid/unavailable/uncalibrated/stale sensors; warm-up; mode transitions; rollover; validated mode-aware schedules; clock loss/recovery; independent E2/M2 production state; and physical Unknown/no-transmission behavior of inhibited ON/OFF requests. The full 45 named cases are in `tests/test_m2_logic.cpp` and the captured completion-report log.

Review regressions also verify that a short timeout does not extinguish a still-valid HIGH, a stale gap cannot reuse old in-band darkness/activity, and an observed stale frame cannot revive after a later clock wrap. Tick does not refresh the motion timestamp from cached HIGH, and old warm-up samples are not replayed. The [validation record](validation.md) retains these results and prior-round evidence.

Physical sensor, relay, RGB, reset/power and Wi-Fi/dashboard/schedule integration tests remain pending. No firmware upload or hardware energization is authorized or claimed in this round.
