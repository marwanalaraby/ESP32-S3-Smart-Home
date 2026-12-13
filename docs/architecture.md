# Architecture through Round 2

## Implemented boundary

Arduino owns `setup()` and `loop()`. `setup()` starts UART0, prints project/chip/framework/reset/memory diagnostics, initializes the E2 module and returns without waiting for a terminal. `loop()` obtains a monotonic `millis()` value, updates E2 and emits the existing heartbeat when its interval has elapsed and UART space is available. Unsigned subtraction tolerates counter wrapping. No `delay()`, polling wait or network service is introduced.

The expected memory constants are diagnostic expectations, not measured evidence. PSRAM size is reported after the Arduino core's initialization; a mismatch is printed as a warning. A successful build cannot determine that physical PSRAM is present or healthy. Startup text may briefly wait for UART transmission; the normal loop checks capacity before writing a bounded heartbeat.

`include/app_config.h` centralizes identity, baud rate and heartbeat settings. `include/gpio_config.h` now contains the complete provisional 15-signal map with compile-time conflict checks; the physical carrier remains unverified. `include/e2_config.h` centralizes timeout, warm-up and the default false hardware-enable flag. With this default, no feature GPIO is read or configured. Enabling E2 later permits only its PIR read and one LED output. M2/M6 outputs remain untouched. Reset-default pins do not prove a relay will stay off; the [electrical review](electrical-safety.md) identifies the required hardware checks.

E2 uses `e2::HallwayLogic` for pure timing and `e2::Hallway` for Arduino I/O. The core owns a small status value (phase, accepted motion and light state); the adapter exposes it along with I/O enable state for later reporting. Default/uninitialized and warm-up states are OFF. A HIGH after warm-up refreshes the last-activity timestamp on every sample; LOW switches OFF at the configured inactivity deadline. Details and actual host results are in [E2 testing](e2-testing.md). No dynamic allocation, virtual interface, interrupt handler or generic feature framework is required.

## Future module boundaries

| Owner | Inputs | Outputs / responsibilities |
| --- | --- | --- |
| E2 hallway | E2 PIR only; monotonic time; reviewed timeout configuration | Hallway light state; local motion/timeout behavior |
| M2 lighting | Independent M2 PIR, LDR; mode; validated commands and schedule events | Relay/strip state; arbitration between manual and automatic sources |
| M6 curtains | BH1750, both limit switches; commands and schedule events | Stepper state machine, endpoint stop, bounded travel and faults |
| Connectivity/dashboard, later | Wi-Fi state and validated user requests | Connection recovery, current status and requests passed to module owners |
| Time/schedules, later | Synchronized wall clock plus validity and timezone | Schedule events only when clock policy allows; no actuator GPIO ownership |

Each feature owns its inputs and output decisions. E2 and M2 must keep separate physical PIRs, GPIO assignments and state even if common utility code is later useful. Share sensor status with the dashboard only after the owner has read it; the web UI must not reach directly into GPIOs.

E2 now implements `begin()` and bounded `update(nowMs)` through the existing lifecycle integration points. M2 and M6 READMEs remain planned contracts. Add their functions once their reviewed requirements are known; do not create speculative base classes, event buses or task queues. E2 logs phase/light changes only, checks transmit capacity and coalesces messages if the UART is busy.

## Integration plan and unresolved decisions

A cooperative loop is enough for the diagnostics foundation. Arduino already runs on FreeRTOS. The PDF's common-platform table recommends FreeRTOS tasks for concurrent features; add dedicated tasks only if measured timing and library behavior require them. Maintain one owner per actuator and use explicit synchronization if concurrency is introduced.

An ESP32-hosted custom page over Wi-Fi is the provisional dashboard direction; the PDF permits this, so MQTT and an external broker are not mandatory. No network libraries are instantiated now. Later reconnect attempts must have bounded retries/backoff and must not suspend local E2 or stop servicing M6 safety checks. Define and test local behavior during Wi-Fi loss before integration.

Automatic control uses sensor data only when valid. Wall-clock schedules need a chosen clock source, timezone/DST policy, validity flag and policy for startup before synchronization. `millis()` is for elapsed durations, never civil time. Manual commands, schedules and automatic sensor decisions need documented precedence; no precedence is implied by today's code.

M2 must initialize outputs to electrically verified inactive states before enabling the relay/strip path. For M6, unknown position after boot, endpoint detection, switch bounce/failure, conflicting limits, motion deadlines and coil-disable behavior must be defined and tested before any movement. A web command must go through these checks.

Credential provisioning, dashboard access control, configuration persistence and reconnection behavior are deferred engineering decisions. No AP, listener, MQTT connection or credential storage is created in Rounds 1-2. Use only necessary services when those decisions are reviewed.

## Scope held for later

M2/M6 feature implementation, dashboard, scheduling, motor movement, relay switching, final physical pinout/wiring diagram and bonus work remain deferred. E2 is implemented and tested as software; its GPIO adapter is inhibited pending board/wiring approval. No physical feature acceptance or firmware upload is claimed.
