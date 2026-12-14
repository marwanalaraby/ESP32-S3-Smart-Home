# Architecture through Round 3

## Implemented boundary

Arduino owns `setup()` and `loop()`. `setup()` starts UART0, prints project/chip/framework/reset/memory diagnostics, initializes E2 and M2 independently and returns without waiting for a terminal. `loop()` obtains a monotonic `millis()` value, updates E2 then M2 and emits the existing heartbeat when its interval has elapsed and UART space is available. Unsigned subtraction tolerates counter wrapping. No `delay()`, polling wait or network service is introduced.

The expected memory constants are diagnostic expectations, not measured evidence. PSRAM size is reported after the Arduino core's initialization; a mismatch is printed as a warning. A successful build cannot determine that physical PSRAM is present or healthy. Startup text may briefly wait for UART transmission; the normal loop checks capacity before writing a bounded heartbeat.

`include/app_config.h` centralizes identity, baud rate and heartbeat settings. `include/gpio_config.h` retains the provisional 15-signal map and compile-time checks. E2's false I/O gate is unchanged. `include/m2_hardware_config.h` separately disables M2 sensor reads, relays and strip; assertions prohibit activating deferred output drivers. With these defaults no feature GPIO is read/configured. M6 outputs remain untouched. The [electrical review](electrical-safety.md) identifies physical blockers; a disabled software backend does not establish a relay's actual electrical state.

E2 uses `e2::HallwayLogic` for pure timing and `e2::Hallway` for Arduino I/O. The core owns a small status value (phase, accepted motion and light state); the adapter exposes it along with I/O enable state for later reporting. Default/uninitialized and warm-up states are OFF. A HIGH after warm-up refreshes the last-activity timestamp on every sample; LOW switches OFF at the configured inactivity deadline. Details and actual host results are in [E2 testing](e2-testing.md). No dynamic allocation, virtual interface, interrupt handler or generic feature framework is required.

## Module boundaries

| Owner | Inputs | Outputs / responsibilities |
| --- | --- | --- |
| E2 hallway | E2 PIR only; monotonic time; reviewed timeout configuration | Hallway light state; local motion/timeout behavior |
| M2 lighting | Independent M2 PIR, LDR; mode; validated commands and schedule events | Relay/strip state; arbitration between manual and automatic sources |
| M6 curtains | BH1750, both limit switches; commands and schedule events | Stepper state machine, endpoint stop, bounded travel and faults |
| Connectivity/dashboard, later | Wi-Fi state and validated user requests | Connection recovery, current status and requests passed to module owners |
| Time/schedules, later | Synchronized wall clock plus validity and timezone | Schedule events only when clock policy allows; no actuator GPIO ownership |

Each feature owns its inputs and output decisions. E2 and M2 must keep separate physical PIRs, GPIO assignments and state even if common utility code is later useful. Share sensor status with the dashboard only after the owner has read it; the web UI must not reach directly into GPIOs.

E2 and M2 implement `begin()` and bounded `update(nowMs)` through those lifecycle points. M6 remains a planned contract. M2's `LightingLogic` is pure C++; `Lighting` owns gated sensor polling; `InhibitedOutputs` records computed values while keeping physical feedback Unknown. The future dashboard must use validated commands and read requested, computed and physical state separately. Both modules coalesce bounded UART messages instead of waiting for serial space. No speculative base class, event bus or task queue is introduced.

## Integration plan and unresolved decisions

A cooperative loop is enough for the diagnostics foundation. Arduino already runs on FreeRTOS. The PDF's common-platform table recommends FreeRTOS tasks for concurrent features; add dedicated tasks only if measured timing and library behavior require them. Maintain one owner per actuator and use explicit synchronization if concurrency is introduced.

An ESP32-hosted custom page over Wi-Fi is the provisional dashboard direction; the PDF permits this, so MQTT and an external broker are not mandatory. No network libraries are instantiated now. Later reconnect attempts must have bounded retries/backoff and must not suspend local E2 or stop servicing M6 safety checks. Define and test local behavior during Wi-Fi loss before integration.

M2 automatic control requires fresh available sensors, completed PIR warm-up, confirmed LDR calibration, darkness and current/held motion. Hysteresis stabilizes light classification; invalid data clears old classification/activity. Manual settings are protected from sensor overrides. Mode changes clear requests and require new samples. The exact implemented policy and default configuration are in [M2 implementation](m2-implementation.md).

Schedules need a later shared civil-time service, timezone/DST policy and editor. M2 accepts only validated mode-aware events: Manual rejects them; Automatic permits a scheduled scene only with trusted time and still enforces sensors. Clock loss suspends an active scheduled scene until a new verified event; clock restoration alone cannot replay it. M2 contains no civil-time calculation. `millis()` is used only for elapsed sensor/control durations. A dashboard payload must not assert trusted clock validity, and command/time updates must be serialized in loop context.

M2 relay/strip electrical drivers are not implemented: their inhibited boundary has no GPIO/strip-library calls, and all physical feedback stays Unknown even for an OFF request. A later driver must establish verified inactive states before activation. For M6, unknown position after boot, endpoint detection, switch bounce/failure, conflicting limits, motion deadlines and coil-disable behavior must be defined and tested before movement.

Credential provisioning, dashboard access control, configuration persistence and reconnection behavior remain deferred. No AP, listener, MQTT connection or credential storage is created in Rounds 1-3. Use only necessary services when those decisions are reviewed.

## Scope held for later

M6, real M2 relay/RGB drivers, dashboard, full scheduling service, networking, motor movement, final physical pinout/wiring diagram and bonus work remain deferred. E2 and M2 control software do not establish physical acceptance. Sensor/actuator gates stay disabled and no firmware upload is claimed.
