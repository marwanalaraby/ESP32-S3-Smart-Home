# S2B production contracts and qualification

Engineering input: S2A-DESIGN-01, software direction explicitly approved in the S2B request. The chosen design is Branch B Seeed 103020132 with SN74LVC2T45DCUR, HCT125N RGB with NPN-isolated OE GPIO38, and five E2 LEDs through a MOSFET. Parts are proposed, not purchased/received by inference. The old 3 V BESTEP module has no supported activation profile.

## Identity and evidence states

|Field|Implemented profile ID / rule|
|---|---|
|Board|`Board::NanoM`;`Unknown` denies activation|
|Relay|`RelayInterface::Grove103020132Lvc2t45`; HIGH-active outputs GPIO21/47|
|Strip|`StripTiming::Ws2812bV6V15`; unknown or other revisions rejected; no universal WS2812 timing guess|
|Shifter|`LevelShifter::Hct125NpnOe`; GPIO38 HIGH sinks/OE LOW, LOW disables buffer|
|Motor|`MotorInterface::Uln2003FourPhase`; GPIO8/9/10/17 HIGH-active|
|Qualification|Schema 1, nonzero revision/record, actual board ID, revocation flag and subsystem acceptance fields; default record 0/unknown identifiers/false acceptance|

Implemented means real sequencer/adapter code exists. Compiled means actual SDK code has build/link evidence. Hardware-enabled is a gate/configuration condition. Electrically qualified means documented physical acceptance. Commissioned adds measured mechanical/sensor operating configuration. Physical state is measured feedback. The first two do not establish the remaining four. API capability fields preserve these differences and retain Unknown physical feedback.

`include/commissioned_profile.h` returns an immutable default-denied record. There is no HTTP or NVS mutation path for it. Numeric motor travel/time/stopping data default 0; no plausible measurements are supplied. Native tests use explicitly fictional profiles only with spies. Compile-time activation contracts reject wrong boards, missing reviewed records and invalid schema; all existing seven gates remain false and existing strong output guards remain in place. Later activation requires an independently reviewed change, not one Boolean or a dashboard command.

## Relay

`RelayDriver` owns configuration validation, LOW preload before mode, independent channel/pair writes, idempotence, OFF, disable/revocation and partial-failure LOW attempts. Only Branch B with native 21/47 is accepted. `Outputs` is the production facade used by M2, not an inhibited placeholder. Requested/computed scenes, last successful GPIO levels, attempted transport, transport status and physical contacts are separate. Last GPIO is null before any attempted physical setup; physical contacts remain Unknown even after successful LOW. No contact-feedback hardware exists.

## RGB

`encodeFrame` validates signed 0..255 components and brightness, cap 0..255, exactly 15 pixels / 45 bytes and known timing before conversion. Uniform GRB/MSB-first output uses `(channel*min(brightness,cap)+127)/255`; OFF/zero brightness produces zeros. There is no gamma/effect/current-feedback abstraction. V6 V1.5 at 40 MHz uses 0 = (12 HIGH, 38 LOW), 1=(26 HIGH, 24 LOW), then 300 us LOW. These numbers come from the identified manufacturer revision, not qualification of the received strip. No other revision is silently accepted.

`RgbDriver` keeps OE LOW while configuring inactive data and starting the worker, polls worker readiness, acquires a waveform lease and sends a zero frame before normal scenes. A bounded latest desired scene may replace pending intent, never the in-flight worker buffer. Normal updates are limited to 20 frames/s; OFF/shutdown are priority. Shutdown during an ON transfer completes that transfer then sends/latches zero before disabling OE. Qualification loss disables OE and aborts instead of driving an unsafe rail. OE Hi-Z does not erase latched pixels; failure may leave illumination retained and physical state stays Unknown.

`EspRmt` exclusively owns IDF4.4.7 `driver/rmt.h`, TX channel 0, APB 80 MHz divider 2, one memory block, idle LOW, no carrier/loop. It uses fixed internal-DRAM 361-item storage and ISR refill. The final low-only latch uses nonzero RMT duration fields, not a zero-duration terminator. `rmt_write_items(...,false)` can wait on an internal semaphore, so only the dedicated worker calls it after zero-wait completion checks. No controller wait/uninstall/free occurs. An uncertain abort retains buffers for process lifetime and quarantines the lease. A 10 ms diagnostic deadline is policy, not a measured hard-real-time bound.

HCT125N translation remains physically blocked until strip identity, electrical behavior and independent-rail loss/back-power sequencing are qualified. No software power-good sensor is invented. Never wire a 5 V OE pullup directly to ESP32.

## Motor

`MotorDriver` validates actual-board qualification, permutation, legal 0/1/3/2/6/4/12/8/9 masks, adjacency/direction, lease, step sequence/budget/deadline and minimum interval. All four latches preload LOW before modes. Outgoing bits clear before incoming bits set through write-one-to-clear/set registers; unowned GPIO bits are preserved. No catch-up/skipped phases are accepted. Zero/STOP/endpoints release; fault/invalid phase/permission loss clear outputs and latch fault. Core FSM/planner still implement raw-limit inhibition, debounce, freshness, reversal settling, timeout and no replay. Transport LOW is not proof of coil current decay or rotation.

Motor qualification includes wiring, phase order, direction, limit verification, mechanical/thermal/electrical acceptance, measured travel steps/time both ways, stopping margin/latency, safe/max step budget and interval/deadline. Defaults deny all motion. Idle release can permit backdrive; mechanics must be secured. Explicit core homing capability uses the same permission gate; the production profile leaves homing direction unconfigured and no boot/dashboard homing route is added.

## Timestamp and worker rules

Wire SDK calls occur only in `EspI2c`, not M6 owner/STOP/limit path. `AsyncBh1750` owns one token/generation/action, validates terminal timestamps, invalidates stale/failed data and waits for quiescence/backoff before retry. Unknown/hung workers are not forcibly deleted/unlocked. `CurtainLogic::ingestLight(now,acquiredAt,snapshot)` evaluates safety at current control time while retaining evidence age. A past completion cannot rewind a newer limit timestamp or become fresh on dequeue.

The retained BH1750 protocol is **01, 07, 42, 65, 20** (Power On, Reset, MTreg 69, one-time high-resolution), 180 ms conversion. Earlier S2A prose claiming continuous 0x10 was inaccurate; the tested protocol is preserved.100 kHz/10 ms Wire timeout does not bound mutex waits or IDF error paths. A 25 ms owner deadline invalidates evidence without proving the worker stopped. Workers use depth-1 request/reply queues and 4096-byte stacks only when qualified physical gates permit startup; default-disabled startup creates neither worker.
