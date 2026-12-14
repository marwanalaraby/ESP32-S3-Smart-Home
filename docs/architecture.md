# Architecture through Round 4

## Implemented boundary

Arduino owns `setup()` and `loop()`. `setup()` starts UART0, prints project/chip/framework/reset/memory diagnostics, initializes E2, M2 and M6 independently and returns without waiting for a terminal. `loop()` obtains a monotonic `millis()` value, updates E2 then M2 then M6 and emits the existing heartbeat when its interval has elapsed and UART space is available. Unsigned subtraction tolerates counter wrapping. No `delay()`, polling wait or network service is introduced. M6's default hardware path is inhibited; conditional Wire transactions have finite transaction timeouts and require exclusive bus ownership as explained below.

The expected memory constants are diagnostic expectations, not measured evidence. PSRAM size is reported after the Arduino core's initialization; a mismatch is printed as a warning. A successful build cannot determine that physical PSRAM is present or healthy. Startup text may briefly wait for UART transmission; the normal loop checks capacity before writing a bounded heartbeat.

`include/app_config.h` centralizes identity, baud rate and heartbeat settings (version `0.4.0-round4`). `include/gpio_config.h` retains the provisional 15-signal map and compile-time checks. E2's false I/O gate is unchanged. `include/m2_hardware_config.h` separately disables M2 sensor reads, relays and strip. `include/m6_hardware_config.h` disables BH1750 acquisition, limit reads and motor output. Assertions prohibit activating deferred output drivers by changing a Boolean. With these defaults no feature GPIO or I2C bus is initialized. The [electrical review](electrical-safety.md) identifies physical blockers; a disabled software backend does not establish actual electrical actuator state.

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

E2, M2 and M6 implement `begin()` and bounded `update(nowMs)` through those lifecycle points. M2's `LightingLogic` is pure C++; `Lighting` owns gated sensor polling; `InhibitedOutputs` records computed values while keeping physical feedback Unknown. M6 has the same separation of pure decision logic and an Arduino owner, with cohesive components for inputs, the BH1750 action protocol, logical steps and inhibited motor output. The future dashboard must use validated commands and read requested, computed and physical state separately. Modules coalesce bounded UART messages instead of waiting for serial space. No speculative base class, event bus or task queue is introduced.

## M6 control and acquisition boundary

`CurtainLogic` starts Manual/UnknownPosition. Fresh valid debounced switch evidence can establish a logical endpoint; neither contact or any reset leaves intermediate position unknown. Step counts never infer physical position. Open/Close/Home requests share limit validity, direction verification, driver availability, fault and settling gates. Automatic/scheduled starts require a known endpoint. Manual movement from unknown is an explicit bounded recovery decision. Homing is never automatic; its direction is unconfigured and direction verification false by default.

Raw destination assertion stops logical output on the observed sample before stable endpoint confirmation. Both asserted or malformed qualified limits latch faults. Required safety-input/driver loss during motion, deadlines, step budget and unexpected source reassertion also latch faults. STOP takes precedence and creates a sticky hold. A reversal stops first and requires a fresh command after settling; no old intent is queued. Fault recovery is explicit and cannot resume movement. NC contacts cannot distinguish every wiring failure from a valid endpoint; the status is logical evidence, not proof of position or physical safety.

Light qualification rejects unavailable, invalid, stale, non-finite and out-of-range data. Automatic light control uses configurable mapping, two thresholds, stable dwell and cooldown. Light loss stops only light-origin movement; schedules own active movement over light changes. The pure `Bh1750Protocol` emits one pending action, waits without blocking for conversion, bounds accepted completion latency and retries after failures. The gated Wire adapter sets a 10 ms transaction timeout, but Wire mutex acquisition is not universally bounded. Keep one serialized loop-context bus owner; measure total service latency before eventual hardware enablement.

Limit acquisition and immediate logical inhibition precede possible bus work. New samples retain acquisition/completion timestamps; cached snapshots cannot renew core freshness. After a transaction the wrapper refreshes `millis()` and rechecks required evidence and deadlines before a planner phase. `StepPlanner` emits at most one logical phase per update, never burst catch-up, and enforces a finite phase budget. `InhibitedMotor` implements no electrical transport and always reports physical Unknown. Full FSM/API/defaults and observed software results are in [M6 implementation](m6-implementation.md).

## Integration plan and unresolved decisions

A cooperative loop is enough for the diagnostics foundation. Arduino already runs on FreeRTOS. The PDF's common-platform table recommends FreeRTOS tasks for concurrent features; add dedicated tasks only if measured timing and library behavior require them. Maintain one owner per actuator and use explicit synchronization if concurrency is introduced.

An ESP32-hosted custom page over Wi-Fi is the provisional dashboard direction; the PDF permits this, so MQTT and an external broker are not mandatory. No network libraries are instantiated now. Later reconnect attempts must have bounded retries/backoff and must not suspend local E2 or stop servicing M6 safety checks. Define and test local behavior during Wi-Fi loss before integration.

M2 automatic control requires fresh available sensors, completed PIR warm-up, confirmed LDR calibration, darkness and current/held motion. Hysteresis stabilizes light classification; invalid data clears old classification/activity. Manual settings are protected from sensor overrides. Mode changes clear requests and require new samples. The exact implemented policy and default configuration are in [M2 implementation](m2-implementation.md).

Schedules need a later shared civil-time service, timezone/DST policy and editor. M2 accepts only validated mode-aware events: Manual rejects them; Automatic permits a scheduled scene only with trusted time and still enforces sensors. Clock loss suspends an active scheduled scene until a new verified event; clock restoration alone cannot replay it. M6 accepts fresh Open/Close events with trusted clock, increasing nonzero IDs and Automatic mode, retaining all safety gates. It consumes trusted fresh IDs even when mode/fault/STOP blocks movement. Active Schedule requests suppress light control; clock loss stops and holds them. Its ID ledger is RAM-only, so future scheduling must provide safe reboot/session identities and trustworthy event age rather than replay old queues. Neither module calculates civil time. `millis()` is used only for elapsed sensor/control durations. A dashboard payload must not assert trusted clock validity, and command/time updates must be serialized in loop context.

M2 relay/strip and M6 motor electrical drivers are not implemented: their inhibited boundaries make no GPIO/data transmissions and physical feedback stays Unknown even for an OFF/zero-mask request. A later driver must establish verified inactive states before activation. M6's software policies and tests now cover unknown startup, endpoint evidence, bounce/loss, conflicting limits, bounded planning and faults; electrical coil-disable behavior and stopping distances remain unverified.

Credential provisioning, dashboard access control, configuration persistence and reconnection behavior remain deferred. No AP, listener, MQTT connection or credential storage is created in Rounds 1-4. Use only necessary services when those decisions are reviewed.

## Scope held for later

Real M2 relay/RGB and M6 motor drivers, dashboard, full scheduling service, networking, physical motor movement, final physical pinout/wiring diagram and bonus work remain deferred. E2/M2/M6 software does not establish physical acceptance. Sensor/actuator gates stay disabled and no firmware upload is claimed. Shared services must preserve local safety checks during reconnects and other slow operations; deadlines require regular servicing, not an unobserved full 32-bit counter cycle.
