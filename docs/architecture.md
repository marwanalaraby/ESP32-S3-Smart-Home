# Current architecture - S2C

The actual deployment target remains Waveshare Nano-M, custom native-GPIO variant, 16 MB QIO 80 MHz flash/8 MB OPI PSRAM, native USB. There are 16 assigned signals, including D11/GPIO38 RGB enable. Legacy is compile-only. Seven physical gates and the commissioning record default to denial. No hardware was exercised.

## Ownership

The Arduino loop exclusively owns E2/M2/M6 controllers, sensor qualification, shared service core, output sequencers and resource grants. HTTP tasks only queue typed requests and copy bounded snapshots. The command queue preserves four ordinary slots and a separate priority STOP slot, TTL/epoch/session/auth/origin/host policies. The loop extracts reserved STOP before ordinary feature/service work, then samples/controllers and at most one ordinary command, followed by schedule delivery and snapshots. No controller thread waits for Wire, RMT, NVS/socket operations or worker joins.

E2 retains its local nonblocking warm-up/retrigger/timeout logic. M2 retains Manual/Automatic/PIR/LDR/hysteresis/scene logic;`Outputs` integrates real relay/RGB backends. M6 retains FSM/qualified endpoints/step planner;`MotorOutputs` uses the real phase backend. Physical feedback remains Unknown. `src/hardware/` supplies the minimal injected transports, sequences, qualification, resource handoff and async acquisition. Native tests execute these production classes with spies, not a second simplified implementation.

## Workers and bounds

|Worker|Ownership|Stack / bounded queues|
|---|---|---|
|Existing service worker, CPU0 priority 1|SNTP lifecycle and NVS journal|12288 bytes; one storage job/reply/sync packet; 20 ms idle delay|
|I2C worker, CPU0 priority 1|All Wire setup/transactions/read/recovery|4096 bytes; one request/reply; one protocol action outstanding; not created with false gate|
|RMT worker, CPU0 priority 1|Legacy SDK channel/configuration/frame/poll/abort|4096 bytes; one job/reply; one frame in flight; fixed internal DRAM buffers; not created with false gate|

Existing network/HTTP tasks, queues and bounds remain. Worker stack sizes are requested allocations, not measured watermarks. Snapshot workspaces are static/bounded and HTTP sends copied data outside the loop. A hung peripheral worker can withhold input/resource readiness but cannot directly block controller limit polling or logical STOP. Flash-cache stalls and actual scheduling latency still require device measurements.

## Resource lifecycle

`ResourceArbiter` is loop-owned. Boot Blocked waits for terminal storage initialization/load. Idle grants one Motion, Flash or Rgb lease with epoch/token. A new motion run obtains permission in the common `CurtainLogic::requestMovement` before Opening/Closing/Homing or deadlines. Repeated active commands do not reacquire; new runs cannot inherit an unreleased lease. Every Manual, Light, Schedule and future Home path uses this gate. Automatic light dwell resets while resources are unavailable.

`StorageHandoff` reserves Flash before enqueue; failed definitive enqueue can cancel, while delivered jobs require exact terminal job/lease acknowledgment after commit/readback. Motion excludes storage, including first-step delay and release. A logical STOP does not alone release a motion lease: the owner must obtain bounded all-off transport success. RGB frame/latch excludes flash and motor starts. Timeout/uncertain completion enters persistent Quarantined state, never fabricates worker quiescence; recovery requires controlled whole-system restart into default-denied boot state.

Durable schedule claims still precede delivery. After flash acknowledgment, revalidate trusted clock, configuration, mode, age, fault, STOP, limits, direction and common resource permission. Busy/expired/superseded occurrences remain consumed; no retry/replay. Existing Berlin DST, weekly recurrence, startup/current-minute skips and global sequence ledger are unchanged. `WiFi.persistent(false)` remains; application NVS leases do not prove opaque SDK operations never stall flash.

## Evidence time and restart

The loop owns the BH1750 protocol. Worker completions carry token, generation, raw result and acquisition/completion time. Late/foreign/future packets cannot refresh lux. Sensor evidence time is distinct from current control time, so an older light sample cannot invalidate newer limit timestamps by clock reversal. Raw limit assertions still inhibit before debounced endpoint confirmation. Startup restores safe preferences, never physical movement, position, Automatic permission, qualification or trusted time. No automatic homing or activation endpoint exists.

See [production contracts](production-drivers.md), [persistence](persistent-configuration.md), [security](security.md), [validation](validation.md) and [commissioning](hardware-commissioning.md). Earlier implementation-round reports are historical records; this page describes current code.


## S2C actual-component correction

Production RGB uses 7 pixels / 21 bytes / 169 symbols, with a pixel-count qualification field. Bounded 15-pixel codec coverage remains explicit alternative testing. Owned RBS16464 uses the selected conditional NPN sink interface: GPIO HIGH, module input LOW. Direct active-LOW input and unpurchased Grove/LVC are separate contracts rather than silent polarity changes. Seven false gates and denied commissioning remain.

The audit corrected RMT completion timestamp validation, truthful quiescence reporting on SDK readiness errors and per-channel last-successful relay latch reporting. Main controller/resource/worker ownership is preserved. See [actual components](actual-component-compatibility.md), [BOM](bom.md) and [register](wiring-connections.md).
