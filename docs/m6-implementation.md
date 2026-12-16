# M6 smart curtains - Round 4

## Round 7A mapping update

Use the current [Nano GPIO map](gpio-map.md) and [electrical review](electrical-safety.md). Earlier carrier pin references below are historical. All physical paths remain inhibited; controller logic is unchanged.


## Round 6 integration note

The existing controller remains authoritative. [Scheduling](scheduling.md) now supplies trusted-clock, fresh, durably claimed events through its existing schedule interface; [saved settings](persistent-configuration.md) apply only after storage acknowledgement. Startup remains Manual and all physical gates stay disabled. Prior statements below deferring the shared clock/editor/persistence describe the earlier implementation round. No hardware acceptance is inferred from host/build/browser results.

Implemented and reviewed December 14, 2026. **Hardware-independent production logic is implemented and host tested; the ESP32-S3 firmware compiles. No board was flashed, sensor measured, motor energized or physical curtain position verified.** All feature hardware gates remain false. The inhibited motor backend cannot be activated by changing a Boolean.

The official PDF, page 4, requires the BH1750, 28BYJ-48/ULN2003, limit switches and light/time/dashboard control. The selected user hardware specifies two endpoint switches. The policies and numeric defaults below are engineering decisions for the uncharacterized mechanism, not additional university requirements. See [requirements](requirements.md), [electrical review](electrical-safety.md) and [validation](validation.md).

## Components and ownership

| File in `src/features/m6_curtains/` | Responsibility |
| --- | --- |
| `m6_types.h` | Typed raw frames, qualified snapshots, direction, endpoint and motor requests |
| `m6_inputs.h/.cpp` | Limit polarity/debounce/freshness, light validity/freshness, BH1750 raw decoding |
| `m6_bh1750.h/.cpp` | Pure acquisition protocol: initialization actions, conversion wait, reads, retries and completion deadlines |
| `m6_logic.h/.cpp` | Pure `CurtainLogic` FSM, modes, commands, safety, homing and schedule arbitration |
| `m6_motor.h/.cpp` | Pure `StepPlanner` and production `InhibitedMotor` boundary |
| `m6_curtains.h/.cpp` | Arduino lifecycle, gated input acquisition, planner/output integration and bounded UART reporting |

`include/m6_hardware_config.h` owns physical acquisition gates and bus/polling constants. `include/gpio_config.h` remains the unchanged 15-signal authority. M6 owns SDA8/SCL9, IN1..4 on GPIO10..13 and OPEN14/CLOSED17. It never writes E2/M2 state or output pins. `main.cpp` initializes and services E2, M2 and M6 independently, preserving the existing heartbeat and board diagnostics.

The pure components contain no Arduino calls. The wrapper serializes commands and acquisition in loop context. Future network handlers must validate payloads and transfer commands to this owner; they must not drive GPIOs or inject clock validity directly.

## State and position model

State, position evidence, movement source, motor intent and physical output status are separate. A switch-derived `Endpoint::Open/Closed` is logical evidence under the declared wiring contract, not measured physical travel. Neither contact asserted means unknown intermediate position; no step count becomes position. A restart always reconstructs the controller in Manual/UnknownPosition with no motion, trusted clock or restored schedule ledger.

| State | Meaning |
| --- | --- |
| `UnknownPosition` | No credible endpoint and no commanded motion |
| `Open` / `Closed` | Idle with fresh, valid, debounced evidence for one endpoint |
| `Opening` / `Closing` | Bounded movement request in the stated direction; position unknown |
| `Homing` | Explicit bounded Manual recovery request toward a configured endpoint |
| `Stopped` | Inhibited movement after STOP/interruption, possibly with a sticky hold; endpoint evidence is still reported separately |
| `Fault` | Latched safety failure; motor request always stopped and de-energized |

`Status` also reports mode, source, fault, current block reason, last rejected reason, STOP hold, driver/clock availability, schedule sequence and input snapshots. `MotorOutputStatus` always reports hardware disabled, driver unimplemented, no transmission and physical state unknown in Round 4. A logical zero mask does not establish electrically inactive coils.

## Transition rules and command API

Every command first evaluates freshness, limits and existing motion deadlines. Invalid enums/configuration are rejected. `Result` distinguishes Accepted, AlreadyAtTarget, RequiresSettling and Rejected; inspect status for the rejection reason. Calls use monotonic `uint32_t` elapsed milliseconds, not wall-clock time.

| Current condition / event | Result and next behavior |
| --- | --- |
| Boot or `begin()` | Manual, UnknownPosition, no motion; no automatic homing or saved-position restoration |
| Idle, credible single endpoint | Update logical position; Open/Closed unless a sticky hold keeps state Stopped |
| Idle, credible neither endpoint | UnknownPosition, or Stopped while held |
| Manual Open/Close, including unknown position | Start only with fresh valid settled limits, verified direction, available driver, no fault and completed settling; unknown Manual travel remains bounded |
| Already at requested endpoint | AlreadyAtTarget; no movement or inferred step travel |
| Repeated command in same direction | Idempotent; original movement deadline and planner budget remain unchanged; Home versus normal movement cannot be silently interchanged |
| Opposite direction while moving | Stop immediately; RequiresSettling; no queued reversal; require a new validated request after settling and applicable mode/position recovery |
| STOP in any mode, including Homing/Fault | Stop, discard intent and set sticky hold; a fault remains latched |
| Mode selection (including same mode) without a fault | Stop, clear old light evidence/dwell, explicitly rearm automatic intent; retain schedule sequence; respect settling/cooldown |
| Invalid mode/command | Reject with InvalidCommand, without silently replacing the active request; safety checks still run first |
| Raw destination contact asserted during movement | Stop immediately on the observed sample, then await stable confirmation; no debounce-delayed stepping |
| Destination later confirms | Open/Closed logical endpoint, no restart; automatic eligibility still respects cooldown and fresh dwell |
| Destination bounces/retracts before confirmation | Remain stopped/held with unknown position; no automatic retry |
| Departing source endpoint releases then reasserts | Latched UnexpectedLimit; no automatic recovery |
| Both contacts asserted, inconsistent qualified frame | Latched ContradictoryLimits or InvalidLimits; inhibit output |
| Required limits lost/stale during motion | Latched LimitsLost; idle loss blocks movement and invalidates position |
| Driver disappears during motion | Latched DriverLost; idle unavailability blocks starting |
| Motion/homing deadline or step budget reached | Latched corresponding fault; zero logical output mask |
| Light lost/stale during Light-source motion | Stop and sticky hold; Manual, Home and Schedule do not depend on ambient-light validity |
| Clock lost during Schedule-source motion | Stop and sticky hold; restoration alone cannot resume |
| Explicit `clearFault()` with resolved credible safety inputs | Clear latch, remain stopped/held; no movement is restarted |

Safety and STOP take precedence over movement. Manual Open/Close/Home are accepted only in Manual mode; STOP is global. Scheduled motion owns the active request over light changes. A schedule may take ownership of an already active same-direction automatic movement, without extending its deadline. Any opposite request follows the same stop-and-settle policy and is not retained for later execution.

The principal API is `begin`, `ingestLimits`, `ingestLight`, `tick`, `command`, `setMode`, `setDriverAvailable`, `setClockVerified`, `submitSchedule`, `clearFault` and `reportStepBudgetExceeded`. The wrapper exposes `control()` for later serialized integration and separate controller/output/acquisition status accessors. See headers for exact types.

## BH1750 acquisition and interpretation

No additional library was needed. `Bh1750Protocol` emits at most one action per call and permits only one pending operation. The Arduino owner executes it once and reports completion. Disabled acquisition produces an unavailable/invalid frame, never simulated darkness or fabricated lux.

When later authorized, the protocol begins the 100 kHz bus and sends separate STOP-terminated commands `0x01` (power on), `0x07` (data-register reset), `0x42` and `0x65` (explicit MTreg=69), then `0x20` (one-time high-resolution conversion). Data-register reset is not a full device reset. It waits at least 180 ms from conversion-command completion without a busy loop, reads exactly two MSB-first bytes and converts `raw / 1.2` to lux. Following successful reads it waits the sampling interval before another `0x20`. A genuine zero is valid darkness. `0xffff` is rejected as a conservative saturation policy; non-finite, negative or over-range lux is invalid. [ROHM BH1750FVI datasheet](https://www.sunrom.com/download/725.pdf)

Initialization, write/read failure, short read, saturation or absent/late completion publishes invalid/unavailable evidence and enters retry backoff. Recovery repeats initialization and requires a real fresh valid reading. The 25 ms protocol completion deadline bounds accepted action latency; Wire uses a 10 ms transaction timeout. This is not a universal wall-clock bound: Arduino Wire can wait indefinitely for its mutex when shared, so the proposed adapter requires exclusive serialized loop ownership of the bus. No other module currently owns Wire, and hardware acquisition remains disabled. No conversion wait blocks the loop. [Pinned Arduino Wire implementation](https://github.com/espressif/arduino-esp32/blob/2.0.17/libraries/Wire/src/Wire.cpp)

The controller and qualifiers separately enforce freshness. `publishLimits`/`publishLight` forward only new acquisitions or fresh-to-invalid transitions. Cached valid snapshots cannot renew controller timestamps. Limits are published and logical inhibition applied before possible bus work; light timestamps use actual completion time, then safety/deadlines are evaluated again with refreshed `millis()` before any planner phase. Slow future I/O therefore cannot cause the planner to use the stale pre-transaction time. Actual electrical response latency still requires hardware measurements.

## Limit qualification and fast inhibition

The proposed NC arrangement has pull-ups to 3.3 V, a contact to ground, LOW in travel and HIGH at its endpoint/open circuit. Both polarities are configurable; `wiringVerified=false` prevents treating unverified wiring as credible endpoint evidence. Gate enablement alone does not establish this verification.

Raw assertions are exposed on each new valid sample independently of debounce. The pair must remain unchanged for the debounce duration and be confirmed by a new matching acquisition; simply calling `tick()` on cached contact levels cannot establish a stable endpoint. Both raw assertions are contradictory immediately. At a destination assertion the motor request stops before debounce confirmation. Unavailable, invalid or stale data discards old candidates and endpoint evidence; a new acquisition is required to recover.

NC wiring cannot distinguish an open wire from a single asserted endpoint, or identify every short/stuck contact. Software does not claim broken-wire diagnosis, redundant safety, obstacle detection, torque/current monitoring or electrical isolation. A stuck inactive source contact can remain undetectable until a timeout/budget; these limits bound requests, not physical harm. Verify actual contact identity, polarity, travel and failure behavior before enablement.

## Motor planning and output boundary

`StepPlanner` emits logical IN1..IN4 masks using the candidate half-step sequence `1, 3, 2, 6, 4, 12, 8, 9`, reversed for the other direction. This is unverified connector/coil ordering. A run waits one configured interval before its first phase, emits at most one phase per update and never catches up with a burst after a late call. Repeated active requests preserve timing and step budget. Reversal or changing interval/budget mid-run latches an invalid request with mask zero until an explicit stopped/disabled request.

STOP or `energize=false` immediately produces mask zero. After the Nth permitted logical phase, the next call reports exhausted budget and mask zero; no further phase is emitted. The wrapper converts exhaustion into the FSM's latched StepBudgetExceeded and reapplies stopped output in the same update. Logical counts are not encoder feedback or calibrated travel distance.

`InhibitedMotor` records intent only. It has no `pinMode`, `digitalWrite`, ULN2003 transport or electrical activation implementation. `static_assert(!kMotorHardwareEnabled)` prevents a Boolean from enabling it. An eventual driver needs a reviewed implementation establishing inactive outputs before enabling, verified coil mapping/polarity, safe reset bias, power and thermal checks, stopping/holding policy and measured timing under system load.

## Homing and recovery

Homing is explicit Manual-only logic; there is no startup or automatic physical homing. Default homing direction is Stopped/unconfigured and direction verification is false. Once hardware characterization defines an authorized direction, a Home request must still pass credible limit, driver, settling and fault gates. Homing uses its own 15 s deadline plus the logical step cap; a destination is established only through stable switch evidence. STOP interrupts it with sticky hold, required input/driver loss faults it, and reset returns to unknown position.

Faults latch until explicit recovery. Mode changes, commands and clock/sensor restoration cannot clear them. `clearFault()` requires available, fresh, valid, debounced and internally consistent limits; DriverLost additionally requires restored driver availability. Clearing a timeout/budget fault acknowledges it rather than proving the mechanism repaired: commissioning must inspect the cause. The controller remains held; a new Manual command or explicit mode rearm is needed. The first fault is retained rather than overwritten by later symptoms.

## Automatic light, manual and schedule behavior

The default mapping requests Open at or above 500 lux and Close at or below 100 lux. `brightOpens=false` reverses the mapping. Values between thresholds retain an already established desired direction; a first reading in the band starts no demand. A desired condition must persist 2 s, and after movement the 5 s cooldown must complete before a new dwell starts. Stale/invalid data clears dwell; it is never interpreted as darkness. Already-at-target conditions do not generate repeated movement. Automatic/scheduled starts from unknown position are blocked with HomeRequired; explicit bounded Manual recovery is a separate operator decision.

STOP and interrupted automatic motion remain held. A new light sample, restored clock or repeated `tick()` alone cannot restart. Selecting a mode is an explicit rearm that clears old light evidence. Manual commands ignore ambient light, but share all limits, settling, direction, driver, deadline and fault rules.

`ScheduleEvent` contains Open/Close, a nonzero monotonically increasing `sequence` and `ageMs`. Trusted time must be asserted by a future time service. Events require age <= 2 s and a sequence greater than the last consumed value. A trusted valid fresh ID is consumed even when mode/fault/STOP restrictions reject motion, preventing later replay of that blocked event. Invalid action, stale/untrusted event and duplicate IDs cannot start movement. Automatic mode, known endpoint, cooldown and all safety gates still apply.

The sequence ledger is RAM-only and reset by `begin()`. It is not durable replay protection across reboot, and its finite integer range must not wrap into accepted old events. The later scheduler must provide a fresh session or persistent monotonic identities, trustworthy age, resynchronization policy and no old-event queue. Clock corrections must not fabricate a new identity for the same event. No civil-time, NTP, timezone/DST calculation, schedule editor, persistence or network service is implemented in this round.

## Defaults and validation

| Configuration | Round 4 default / significance |
| --- | --- |
| Mode / position / clock / driver | Manual / Unknown / unverified / unavailable |
| Motion / homing deadline | 30,000 / 15,000 ms |
| Reversal settling / automatic stability / cooldown | 250 / 2,000 / 5,000 ms |
| Schedule maximum age | 2,000 ms, equality accepted |
| Step interval / phase cap | 3 ms / 4,096 logical phases; uncalibrated planning limits |
| Core limit / light freshness | 250 / 3,000 ms; equality is stale |
| Light thresholds / maximum | 100 dark / 500 bright / 54,612 lux maximum |
| Limit qualifier | 30 ms debounce, 250 ms freshness, both active HIGH, wiring unverified |
| Light qualifier | 1,000 ms sampling, 3,000 ms freshness, 54,612 lux maximum |
| BH1750 protocol | 1,000 ms sampling wait, 180 ms conversion, 1,000 ms retry, 25 ms action completion |
| Hardware adapter | Address `0x23`, 100 kHz bus, 10 ms Wire timeout, 10 ms limit polling |
| Physical gates | BH1750=false, limit inputs=false, motor=false; motor compile-time inhibited |
| Direction / homing | Unverified / unconfigured |

Core durations and planner limits must be positive and <= `0x7fffffff`; lux limits must be finite and ordered `0 <= dark < bright <= max <= 54612`. The limit qualifier also permits zero debounce and requires freshness at least debounce. Unsigned subtraction handles rollover; completed waits and stale invalidations latch once observed so old evidence cannot revive after a later wrap. The cooperative owner must keep servicing the controller: no 32-bit timestamp scheme can reconstruct a completely unobserved full counter cycle. These defaults need tuning from measured mechanism and light behavior before any physical use.

## Actual test evidence and remaining validation

`python tools/run_host_tests.py` passed **182 cases, zero failures** using actual production code and strict MSVC warnings: unchanged E2 22, unchanged M2 45, M6 inputs 34, motor 24, BH1750 protocol 10 and FSM/integration 47. `--suite m6` runs all four M6 suites; individual names are `m6_inputs`, `m6_motor`, `m6_bh1750` and `m6_logic`. Generated files remain ignored under `.pio/host-tests/`.

Tests cover startup/reinit, qualified endpoint transitions, raw stop before debounce, bounce/no restart, contradictory and malformed snapshots, stale gaps/rollover invalidation, manual/auto transitions, reversed light mapping, hysteresis/dwell/cooldown, STOP/reversal, driver/limit loss, exact motion/homing deadlines, clear/recovery, schedule clock/freshness/duplicate/hold/fault policies, bounded/reversed stepping and latched budget/invalid requests. Protocol tests use the actual action machine without simulating successful electrical measurements. Integration tests exercise E2/M2/M6 together, actual qualifiers/planner/inhibited outputs, cached-acquisition freshness and a simulated bus transaction crossing a deadline before the next phase. The Arduino wrapper itself is compiled for ESP32-S3, not executed by native tests.

`python tools/check_gpio_map.py` passed all 15 unchanged unique assignments and separate PIR4/6. `python -m platformio run -e waveshare_n8r8` completed SUCCESS, exit 0, in 7.29 s after the final changes: RAM 19,140/327,680 bytes and app flash 277,025/3,342,336 bytes. These are incremental build results, not a clean-install timing or detected hardware capacity. No new dependency or board configuration change was needed.

Before physical M6 testing: confirm carrier identity and power plan; inspect GY-302 supply/pull-ups/address and measure bus levels; verify each contact/NC wiring and failure indications; identify motor/driver phase order, current, reset bias and safe holding policy; characterize unloaded travel and limits; choose direction/homing policy and measured bounds; implement/review an electrical driver with disconnected loads first; then authorize a staged hardware test and record actual observations. Final prototype, dashboard/shared-time integration, Fritzing/KiCad wiring, 5-10 page university report and live demo remain future deliverables. Host/build success completes no physical acceptance criterion.
