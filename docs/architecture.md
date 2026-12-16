# Architecture through Round 6

## Round 7A actual-board boundary

The default target is waveshare_nano_m, with a custom alias-only native-GPIO variant and USB Serial/JTAG CDC. The legacy environment remains compilation-only. No controller, scheduling, dashboard or journal policy was rewritten; hardware gates remain false. A separate diagnostic image prints capacity/table records without feature I/O. See [migration](nano-board-migration.md) and [commissioning](hardware-commissioning.md).

Review found that pinned Arduino initArduino can erase NVS on NO_FREE_PAGES/NEW_VERSION_FOUND before the application journal runs. A small --wrap=nvs_flash_init guard preserves the original diagnostic error but returns a non-formatting failure to Arduino. The service adapter refuses storage after failed startup initialization, yielding read-only recovery. Normal journal commit/garbage collection is unchanged. This protects both Nano and legacy startup without patching installed dependencies. Device power-loss/runtime behavior remains untested.


## Round 6 ownership and services

`src/services/` adds pure time/calendar, recurrence, schema/journal, mutation/queue, coordinator and snapshot components plus one Arduino adapter. The application loop remains the only feature owner. Its order is local E2/M2/M6 polling, consume storage/time/service-request evidence, priority legacy command dispatch (including STOP cancellation), then apply committed settings and fresh claimed events through existing feature interfaces. HTTP callbacks never call those owners or NVS.

The CPU0 service I/O task (priority 1, 12288-byte stack, 20 ms delay) owns SNTP lifecycle and NVS. A sync callback only publishes timestamp evidence. One-entry job/reply/sync mailboxes and a two-entry typed settings queue bound work; no unbounded schedule allocation exists. Snapshot generation stays loop-owned, with fixed workspaces and a separate eight-KiB service cache installed under a zero-wait lock. HTTP sends copy outside the loop. Each owner rechecks current network epoch and freshness.

Settings are installed only after durable commit/readback. Occurrences are durably claimed before logical delivery and revalidated afterwards. Existing Manual startup, unknown position, STOP/fault/limit rules and all hardware gates remain intact. The small M6 `setAutomaticConfig` extension preserves runtime safety state. See [time](time-synchronization.md), [scheduling](scheduling.md), [storage](persistent-configuration.md) and [validation](validation.md). Moving flash calls to CPU0 does not prove bounded interrupt/cache stalls: measure latency before enabling physical outputs.

## Implemented boundary

Arduino owns `setup()` and `loop()`. `setup()` starts UART0, prints project/chip/framework/reset/memory diagnostics, initializes E2, M2 and M6 independently, then configures the network service without waiting for a connection. `loop()` updates E2 then M2 then M6, takes at most one eligible remote command using a refreshed timestamp, dispatches through the existing controllers and services their owners again after a command. It attempts status publication every 250 ms and preserves the five-second UART-capacity-checked heartbeat. Unsigned subtraction tolerates counter wrapping. No connection wait or socket operation is introduced into the feature-control owner. M6's default hardware path remains inhibited; its conditional Wire transactions retain the limits below.

The expected memory constants are diagnostic expectations, not measured evidence. PSRAM size is reported after the Arduino core's initialization; a mismatch is printed as a warning. A successful build cannot determine that physical PSRAM is present or healthy. Startup text may briefly wait for UART transmission; the normal loop checks capacity before writing a bounded heartbeat.

`include/app_config.h` centralizes identity, baud rate and heartbeat settings (version `0.6.0-round6`). `include/gpio_config.h` retains the provisional 15-signal map and compile-time checks. E2's false I/O gate is unchanged. `include/m2_hardware_config.h` separately disables M2 sensor reads, relays and strip. `include/m6_hardware_config.h` disables BH1750 acquisition, limit reads and motor output. Assertions prohibit activating deferred output drivers by changing a Boolean. With these defaults no feature GPIO or I2C bus is initialized. The [electrical review](electrical-safety.md) identifies physical blockers; a disabled software backend does not establish actual electrical actuator state. Empty tracked network credentials independently disable the radio/AP/HTTP path.

E2 uses `e2::HallwayLogic` for pure timing and `e2::Hallway` for Arduino I/O. The core owns a small status value (phase, accepted motion and light state); the adapter exposes it along with I/O enable state for later reporting. Default/uninitialized and warm-up states are OFF. A HIGH after warm-up refreshes the last-activity timestamp on every sample; LOW switches OFF at the configured inactivity deadline. Details and actual host results are in [E2 testing](e2-testing.md). No dynamic allocation, virtual interface, interrupt handler or generic feature framework is required.

## Module boundaries

| Owner | Inputs | Outputs / responsibilities |
| --- | --- | --- |
| E2 hallway | E2 PIR only; monotonic time; reviewed timeout configuration | Hallway light state; local motion/timeout behavior |
| M2 lighting | Independent M2 PIR, LDR; mode; validated commands and schedule events | Relay/strip state; arbitration between manual and automatic sources |
| M6 curtains | BH1750, both limit switches; commands and schedule events | Stepper state machine, endpoint stop, bounded travel and faults |
| Connectivity/dashboard | Wi-Fi events, authenticated HTTP and validated user requests | Bounded retry, epoch/session policy, broker and copied status; no controller/GPIO ownership |
| Time/schedules, later | Synchronized wall clock plus validity and timezone | Schedule events only when clock policy allows; no actuator GPIO ownership |

Each feature owns its inputs and output decisions. E2 and M2 must keep separate physical PIRs, GPIO assignments and state even if common utility code is later useful. Share sensor status with the dashboard only after the owner has read it; the web UI must not reach directly into GPIOs.

E2, M2 and M6 implement `begin()` and bounded `update(nowMs)` through those lifecycle points. M2's `LightingLogic` is pure C++; `Lighting` owns gated sensor polling; `InhibitedOutputs` records computed values while keeping physical feedback Unknown. M6 has the same separation of pure decision logic and an Arduino owner, with cohesive components for inputs, the BH1750 action protocol, logical steps and inhibited motor output. Round 5's dashboard uses their validated APIs and reports requested, computed and physical state separately. Modules coalesce bounded UART messages instead of waiting for serial space. A small bounded remote-command queue is introduced for actual cross-task delivery, without a generic feature framework, event bus or extra controller tasks.

## M6 control and acquisition boundary

`CurtainLogic` starts Manual/UnknownPosition. Fresh valid debounced switch evidence can establish a logical endpoint; neither contact or any reset leaves intermediate position unknown. Step counts never infer physical position. Open/Close/Home requests share limit validity, direction verification, driver availability, fault and settling gates. Automatic/scheduled starts require a known endpoint. Manual movement from unknown is an explicit bounded recovery decision. Homing is never automatic; its direction is unconfigured and direction verification false by default.

Raw destination assertion stops logical output on the observed sample before stable endpoint confirmation. Both asserted or malformed qualified limits latch faults. Required safety-input/driver loss during motion, deadlines, step budget and unexpected source reassertion also latch faults. STOP takes precedence and creates a sticky hold. A reversal stops first and requires a fresh command after settling; no old intent is queued. Fault recovery is explicit and cannot resume movement. NC contacts cannot distinguish every wiring failure from a valid endpoint; the status is logical evidence, not proof of position or physical safety.

Light qualification rejects unavailable, invalid, stale, non-finite and out-of-range data. Automatic light control uses configurable mapping, two thresholds, stable dwell and cooldown. Light loss stops only light-origin movement; schedules own active movement over light changes. The pure `Bh1750Protocol` emits one pending action, waits without blocking for conversion, bounds accepted completion latency and retries after failures. The gated Wire adapter sets a 10 ms transaction timeout, but Wire mutex acquisition is not universally bounded. Keep one serialized loop-context bus owner; measure total service latency before eventual hardware enablement.

Limit acquisition and immediate logical inhibition precede possible bus work. New samples retain acquisition/completion timestamps; cached snapshots cannot renew core freshness. After a transaction the wrapper refreshes `millis()` and rechecks required evidence and deadlines before a planner phase. `StepPlanner` emits at most one logical phase per update, never burst catch-up, and enforces a finite phase budget. `InhibitedMotor` implements no electrical transport and always reports physical Unknown. Full FSM/API/defaults and observed software results are in [M6 implementation](m6-implementation.md).

## Network and controller concurrency

```mermaid
flowchart LR
    B[Browser] --> H[HTTP server task - CPU0]
    H --> V[Authentication and validated commands]
    V --> Q[Bounded broker and epoch checks]
    W[Wi-Fi I/O worker - CPU0] --> Q
    Q --> L[Arduino loop - sole controller owner]
    L --> F[E2 / M2 / M6 and gated adapters]
    L --> S[Copied status cache]
    S --> H
```

The dedicated low-priority I/O worker owns Wi-Fi driver and HTTP lifecycle calls that can block internally. The built-in HTTP server has a separate CPU0 task. Neither owns feature state. The loop's mutex acquisitions have zero wait, so contention skips remote delivery/publication rather than delaying local safety polling. Network tasks receive bodies and send responses outside the short shared lock. Snapshot serialization uses a loop-owned buffer outside the lock and is installed only for the current network revision.

The broker holds four normal requests plus a reserved STOP slot and eight recent outcomes. Commands expire at age >=1000 ms, are bound to their authenticated epoch at enqueue and are checked again before dispatch. HTTP headers are authenticated before bounded body reception; actual parsed M6 STOP classification is established before applying its rate exemption. STOP is taken ahead of normal requests and cancels pending M6 intent. This priority does not preempt executing code or guarantee that a remote request reaches a busy/disconnected HTTP service. There is no automatic command replay after an outage or uncertain response.

Network events atomically invalidate revisions even when the I/O worker misses a brief outage between polls. Connected sessions use an externally generated 32-hex nonce, expire after eight hours and rotate with revision/queue/cache invalidation. An older authenticated request cannot be enqueued under a replacement session just because that new session is valid. Controllers retain their own modes, local automation and fault latches; network recovery never initializes or restarts them.

The loop attempts status every 250 ms. HTTP requires a current-revision copied snapshot younger than 1500 ms and otherwise reports temporary unavailability. Unknown/invalid readings are null and unqualified endpoint/position evidence is Unknown. Queue acceptance and controller outcome are not physical-output feedback. See [networking](networking.md), [security](security.md), [API reference](api-reference.md) and [dashboard](dashboard.md) for limits, threat assumptions and client behavior.

## Integration plan and unresolved decisions

A cooperative loop continues to own the features. Arduino already runs on FreeRTOS. The PDF's common-platform table recommends concurrent tasks; Round 5 adds only the necessary network I/O worker and built-in HTTP task to isolate known blocking library/socket operations. This is not a per-feature task rewrite. Measured system latency, task/heap use and network exhaustion behavior still need device tests. Maintain one owner per actuator and do not bypass the broker for future callbacks.

The ESP32-hosted custom page and station Wi-Fi path are now implemented using built-in networking and pinned ArduinoJson 6.21.5; the PDF permits this, so MQTT and an external broker remain unnecessary. Editable web assets are embedded automatically, with no external CDN or filesystem upload. The pure reconnect planner uses a 15-second attempt timeout and 1..30-second backoff. The pinned Arduino Wi-Fi core has a special initial internal retry even when general auto-reconnect is disabled, so application planner actions are not an exact radio-attempt count. No actual on-device association/HTTP behavior is inferred from host/build/browser results.

M2 automatic control requires fresh available sensors, completed PIR warm-up, confirmed LDR calibration, darkness and current/held motion. Hysteresis stabilizes light classification; invalid data clears old classification/activity. Manual settings are protected from sensor overrides. Mode changes clear requests and require new samples. The exact implemented policy and default configuration are in [M2 implementation](m2-implementation.md).

Round 6 supplies the shared civil-time service, timezone/DST policy and editor described above. M2 accepts only validated mode-aware events: Manual rejects them; Automatic permits a scheduled scene only with trusted time and still enforces sensors. Clock loss suspends an active scheduled scene until a new verified event; clock restoration alone cannot replay it. M6 accepts fresh Open/Close events with trusted clock, increasing nonzero IDs and Automatic mode, retaining all safety gates. It consumes trusted fresh IDs even when mode/fault/STOP blocks movement. Active Schedule requests suppress light control; clock loss stops and holds them. Its ID ledger is RAM-only, so Round 6 adds durable date claims and sequences for reboot/session identities and trustworthy event age rather than replay old queues. Neither module calculates civil time. `millis()` is used only for elapsed sensor/control durations. A dashboard payload must not assert trusted clock validity, and command/time updates must be serialized in loop context.

M2 relay/strip and M6 motor electrical drivers are not implemented: their inhibited boundaries make no GPIO/data transmissions and physical feedback stays Unknown even for an OFF/zero-mask request. A later driver must establish verified inactive states before activation. M6's software policies and tests now cover unknown startup, endpoint evidence, bounce/loss, conflicting limits, bounded planning and faults; electrical coil-disable behavior and stopping distances remain unverified.

Historically, Rounds 1-4 created no AP, HTTP listener, MQTT connection or credential store. Round 5 implements compile-time local credentials in ignored `secrets.h`, bearer/session access control, strict numeric Host/Origin checks, constrained request processing and reconnect policy. Empty examples still disable networking, and there is no AP fallback or MQTT service. Plain HTTP is limited to a trusted local network; it is not TLS or internet-safe deployment. Secure persistent provisioning, configuration persistence, durable session/history management and shared civil-time services remain deferred.

## Scope held for later

Real M2 relay/RGB and M6 motor drivers, full scheduling/shared-time services, persistent secure provisioning, physical commissioning, final wiring diagram and bonus work remain deferred. Dashboard/networking source exists; final host/build/browser verification is recorded in [validation](validation.md), while device networking remains untested. Sensor/actuator gates stay disabled and no firmware upload is claimed. Shared services preserve local safety checks during reconnects and slow I/O; no completely unobserved 32-bit counter cycle can be reconstructed. Source isolation and bounded work are not a measured physical safety or hard real-time guarantee.
