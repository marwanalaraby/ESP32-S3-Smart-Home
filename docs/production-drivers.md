# Actual-component production contracts - S2C

The owned output components are RBS16464/HL-52 V1.0/BESTEP03VDC, a SEVEN-pixel WS2812B ring and the28BYJ48/ULN2003 kit. No physical qualification is inferred from purchase or compilation. Seven activation gates remain false; the immutable schema1 profile has record/revision0, unknown identities and false acceptance.

## Relay interface contracts

The selected Rbs16464NpnSink contract uses GPIO21/47 HIGH to activate an external NPN, which sinks the module input LOW. ControllerLOW leaves the transistor off and the qualified module input HIGH. It requires a separate qualified nominal3V relay supply, common ground,2.2k base/100k base-emitter biases and input pullups to the relay's OWN rail if required. Supply/input/flyback/reset/both-channel current remain unresolved. Never assume5V or Nano3V3 can power the module.

Rbs16464DirectLow is a distinct conditional contract: controller HIGH is inactive, LOW requests activation. It requires an additional relayDirectLogicSafe acceptance flag for voltage/current/power-domain behavior. It is not selected wiring. Grove103020132Lvc2t45 remains an unowned fallback, not main inventory. Unknown IDs, mismatched interface or missing RBS supply/input/protection acceptance deny all GPIO operations.

RelayDriver preloads BOTH inactive latches before either output mode. It maps logical commands through the exact interface, preserves independent channels/idempotence, and requests inactive levels on partial failures/disable/revoke. Last successful GPIO levels are tracked individually; an unsuccessful setup cannot fabricate a written LOW. Module input status is a COMMANDED derived level, not measured voltage. Contacts always remain Unknown without feedback.

## RGB dimensions, timing and transport

rgb_contract.h is the single configuration source:7 pixels,21color bytes,168data symbols plus one reset/latch symbol. RgbJob bytes[21] and the actual RMT/Pulse arrays[169] are physically sized to the submission ring. Encoder functions additionally test reviewed15pixel/45byte/361symbol codec alternatives; those cannot enter the seven-pixel production worker. Invalid counts and mismatched length are rejected before writes/narrowing. Profile rgbPixels must match deployment, default0 denies.

GRB/MSB-first encoding and `(channel*min(brightness,cap)+127)/255` rounding remain. Zero/OFF produces exactly21zero bytes. The known Ws2812bV6V15 profile means V6 datasheet revision1.5, NOT fifteen pixels. The purchased ring's silicon revision is unidentified. Matching Soldered BOMs say only WS2812B, so V6 is NOT assigned by inference. No new guessed timing profile was added. Unknown timing/identity/HCT power acceptance denies activation.

Conditional V6 ticks at 40MHz remain0=(12HIGH,38LOW),1=(26HIGH,24LOW), reset300usLOW. Seven pixels have nominal210us data+300us latch=510us; the SDK adds25ns low tail to avoid a zero-duration terminator. Diagnostic timeout is ceiling(frame+latch milliseconds)+9ms scheduling allowance=10ms for7 pixels. This is policy, not measured responsiveness. The arbiter uses the same bound.

GPIO7/D4 is RMT data and GPIO38/D11 drives NPN-isolated HCT/OE. Initial zero/latch precedes scenes, one in-flight copied job and one latest desired scene preserve ownership, normal scenes are limited to 20fps and OFF/shutdown are prioritized. Terminal replies must match job/lease and carry completion time within the live operation window; old/future timestamps fault/quarantine. Failure never proves pixels dark. OE disable cannot erase latched LEDs.

Real EspRmt exclusively owns pinned IDF4.4.7 channel0/config/install/write/poll/abort in its worker. SDK locks never run in the controller loop. Buffers remain fixed internalDRAM and are never reused/freed under uncertain abort. The readiness-error path now polls actual quiescence rather than asserting it. HCT power-order/back-power remains an explicit electrical blocker; no software power-good sensor was invented.

## Motor, I2C and resource ownership

The real ULN backend/FSM/planner, ordered owned-bit phases, STOP/endpoints/fault release, deadlines/budget/no catch-up and measured-profile denial remain. No physical homing from assumed direction. Exclusive async Wire retains the existing01/07/42/65/20 BH1750 protocol with completion timestamps, freshness/backoff and no unsafe hung-worker deletion. Current control time remains distinct from sensor evidence time.

The loop owns Boot/Idle/Motion/Flash/Rgb/Quarantined grants. All manual/light/schedule/future-home paths use common permission before movement; storage reserves before enqueue; only exact terminal acknowledgment releases; expiry quarantines. ReservedSTOP stays first, durable schedules revalidate and never replay rejected occurrences. Existing network/authentication/Host/Origin/queue and safe restart behavior remain.

See [compatibility](actual-component-compatibility.md), [architecture](architecture.md), [validation](validation.md), [register](wiring-connections.md) and [commissioning](hardware-commissioning.md). Implemented/compiled/enabled/qualified/commissioned/physically confirmed remain separate states.
