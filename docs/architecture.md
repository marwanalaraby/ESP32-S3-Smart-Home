# Round 1 architecture

## Implemented boundary

Arduino owns `setup()` and `loop()`. `setup()` starts UART0, prints project/chip/framework/reset/memory diagnostics and returns without waiting for a terminal. `loop()` obtains a monotonic `millis()` value and emits a heartbeat when its interval has elapsed and the UART has enough space. Unsigned subtraction tolerates the millisecond counter wrapping. No `delay()`, polling wait, network service or feature I/O appears in the application.

The expected memory constants are diagnostic expectations, not measured evidence. PSRAM size is reported after the Arduino core's initialization; a mismatch is printed as a warning. A successful build cannot determine that physical PSRAM is present or healthy. Startup text may briefly wait for UART transmission; the normal loop checks capacity before writing a bounded heartbeat.

`include/app_config.h` centralizes identity, baud rate and heartbeat settings. There is deliberately no GPIO map before the exact carrier and wiring are reviewed. No source calls `pinMode`, `digitalWrite`, `analogWrite`, sensor initialization, relay or motor APIs. Reset-default pins do not by themselves prove an attached active-low relay will stay off; electrical startup protection must be validated before loads are connected.

## Future module boundaries

| Owner | Inputs | Outputs / responsibilities |
| --- | --- | --- |
| E2 hallway | E2 PIR only; monotonic time; reviewed timeout configuration | Hallway light state; local motion/timeout behavior |
| M2 lighting | Independent M2 PIR, LDR; mode; validated commands and schedule events | Relay/strip state; arbitration between manual and automatic sources |
| M6 curtains | BH1750, both limit switches; commands and schedule events | Stepper state machine, endpoint stop, bounded travel and faults |
| Connectivity/dashboard, later | Wi-Fi state and validated user requests | Connection recovery, current status and requests passed to module owners |
| Time/schedules, later | Synchronized wall clock plus validity and timezone | Schedule events only when clock policy allows; no actuator GPIO ownership |

Each feature owns its inputs and output decisions. E2 and M2 must keep separate physical PIRs, GPIO assignments and state even if common utility code is later useful. Share sensor status with the dashboard only after the owner has read it; the web UI must not reach directly into GPIOs.

The feature READMEs describe planned contracts. Add small `begin()` and bounded update functions when their configuration/state requirements are known. `src/main.cpp` contains the future call sites. Do not create speculative base classes, event buses, task queues or unused interfaces in this round.

## Integration plan and unresolved decisions

A cooperative loop is enough for the diagnostics foundation. Arduino already runs on FreeRTOS. The PDF's common-platform table recommends FreeRTOS tasks for concurrent features; add dedicated tasks only if measured timing and library behavior require them. Maintain one owner per actuator and use explicit synchronization if concurrency is introduced.

An ESP32-hosted custom page over Wi-Fi is the provisional dashboard direction; the PDF permits this, so MQTT and an external broker are not mandatory. No network libraries are instantiated now. Later reconnect attempts must have bounded retries/backoff and must not suspend local E2 or stop servicing M6 safety checks. Define and test local behavior during Wi-Fi loss before integration.

Automatic control uses sensor data only when valid. Wall-clock schedules need a chosen clock source, timezone/DST policy, validity flag and policy for startup before synchronization. `millis()` is for elapsed durations, never civil time. Manual commands, schedules and automatic sensor decisions need documented precedence; no precedence is implied by today's code.

M2 must initialize outputs to electrically verified inactive states before enabling the relay/strip path. For M6, unknown position after boot, endpoint detection, switch bounce/failure, conflicting limits, motion deadlines and coil-disable behavior must be defined and tested before any movement. A web command must go through these checks.

Credential provisioning, dashboard access control, configuration persistence and reconnection behavior are deferred engineering decisions. No AP, listener, MQTT connection or credential storage is created in Round 1. Use only necessary services when those decisions are reviewed.

## Scope held for later

No feature implementation, full dashboard, scheduling engine, motor movement, relay switching, GPIO assignment, physical wiring diagram or bonus feature is included. This architecture is a foundation for the selected requirements, not evidence that they work.
