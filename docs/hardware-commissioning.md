# Controlled hardware commissioning plan - Round 7A

**Future procedure only. None of these stages was executed. This round authorizes no USB connection, flashing, GPIO testing, actuator power or homing.** Each stage needs its stated circuit/equipment review and a separately authorized physical session. Stop at failed prerequisites; never enable all gates together to troubleshoot. Use low-voltage DC loads only.

Before recording a pass, include date/operator, board/module photos, source commit, target, instrument/range, circuit revision and actual measured result. Expected values below are acceptance targets/design assumptions, not observations. Keep loads disconnected until their own stage. The [inventory](hardware-inventory.md), [pin map](gpio-map.md), [electrical review](electrical-safety.md) and [power modes](power-distribution.md) are prerequisites, not a tested wiring diagram.

## 1. Visual inspection

- **Components:** unpowered Nano, every received component, camera/magnifier, labels; no supply attached.
- **Prerequisites:** none; compare SKU 26752, silkscreen and manufacturer top-view pinout, not the former DevKit.
- **Checks / expected pass:** undamaged board/USB connector, sound solder joints and straight headers; identify B0/B1/VBUS/VIN/GND, SJ1, motor voltage label, relay/transistor/diode/resistor markings and switch COM/NC. Photograph both sides. Count two separate PIRs. Inventory missing parts without guessing.
- **Stop:** unknown revision/net, bridges, cracked/bulged capacitor, reversed label interpretation, damaged insulation or fewer than two PIRs for integration.
- **Record:** clear photographs, exact markings/quantity, jumper state and unresolved questions. This passes identification only.

## 2. Standalone ESP32 USB connection

- **Components:** bare Nano, known-good data USB-A/C cable, computer, suitable meter; no breadboard/peripheral/load wires.
- **Dependencies:** stage1 passed and a reviewed board-only USB power arrangement.
- **Checks / expected pass:** place on a nonconductive surface; connect only USB. Check GND/VBUS/3V3 using identified accessible points without bridging pins. Expect nominal USB5 V and regulated3.3 V within the actual specifications; observe normal board behavior without smoke, excessive heating or repeated disconnects.
- **Stop:** unexpected voltage/current limiting, rapid heating, odor, damaged connector or repeated resets. Disconnect USB; do not add external VIN/VBUS power to solve it.
- **Record:** host/port, rail voltage, observed indicators and current if measured with a correctly installed series instrument. Do not infer sensor/actuator readiness.

## 3. Bootloader and serial detection

- **Components:** stage2 board/cable/computer; Windows Device Manager; no actuators.
- **Dependencies:** board-only power checks passed.
- **Checks / expected pass:** record factory USB identity, serial/DFU interfaces and actual COM ports. If recovery is required, review the exact B1(GPIO0)/GND pad identification, then the documented ROM-entry sequence during a separately authorized procedure; remove the temporary strap afterwards. Confirm a repeatable download interface.
- **Stop:** uncertain pad, wrong device, unresolved USB driver/enumeration issue. Do not short B0,3V3,VIN or VBUS, install random drivers, erase flash or program eFuses.
- **Record:** before/after device names/VID/PID/COM and reset sequence. Factory Arduino-style DFU/double-tap is not guaranteed after our image is installed.

## 4. Diagnostic firmware upload

- **Components:** Nano-only setup, verified source checkout and actual observed upload port.
- **Dependencies:** stage3 passed; explicit upload authorization and decision about retaining a factory backup before replacing its layout.
- **Checks / expected pass:** build `python -m platformio run -e waveshare_nano_diagnostics`. In the future authorized session, upload using `python -m platformio run -e waveshare_nano_diagnostics -t upload --upload-port <observed-port>`. Use the intended target, not legacy N8R8. This USB-only image has no feature GPIO/configuration/Wi-Fi work. Open the actual post-reset port at 115200 and capture repeating diagnostic records.
- **Stop:** wrong target/port, image/capacity mismatch, failed transfer or endless reset. Diagnose before retrying; no blind erase-all or external-load connection.
- **Record:** commit, build/upload exit codes, port changes, diagnostic image hash and full serial log. A successful upload is not a physical feature pass.

## 5. Flash and PSRAM verification

- **Components:** diagnostic setup and serial log.
- **Dependencies:** stage4 passed.
- **Checks / expected pass:** require detected flash 16777216 bytes, initialized PSRAM with chip capacity8388608 bytes and plausible chip/reset diagnostics. Capture repeated free heap/PSRAM/minimum-internal-heap values. Distinguish chip capacity from allocator totals and the build's327680-byte static RAM denominator.
- **Stop:** zero/mismatched capacity, PSRAM failure, unstable readings or reset loop. Recheck board markings/SDK selection before any peripheral work.
- **Record:** actual capacities, framework/image versions, reset reason and memory figures. Diagnostic heap figures do not qualify the full application's task margins.

## 6. GPIO mapping verification

- **Components:** top-view pinout, current mapping table, meter, safe low-current probe fixture and a separately reviewed single-pin test sketch when needed.
- **Dependencies:** stages1..5 passed; no actuator connections.
- **Checks / expected pass:** unpowered continuity checks establish breadboard rows/rails and cable connections. Verify all15 printed headers against the table. The diagnostic image prints table values only; proving electrical GPIO identity requires an authorized one-pin-at-a-time probe test with a resistor-limited LED or known3.3 V input source. Confirm D5 means nativeGPIO8 and A4 meansGPIO11 under our variant. Protect USB/strap/memory/onboard pins.
- **Stop:** differing revision/header, duplicated connection, unintended signal change or pin-numbering ambiguity. Do not change the production map to match an unexplained response.
- **Record:** printed label/native GPIO/probe observation for each signal and circuit sketch. No pin-probe sketch is represented as having been executed here.

## 7. Standalone sensor testing

- **Components:** each PIR, KY-018, GY-302, reviewed supplies, meter/current-limited source and identified pinouts.
- **Dependencies:** stage6 and each sensor circuit review; motor/relay/strip disconnected.
- **Checks / expected pass:** measure supplies and signal rails before connecting Nano inputs. For both PIRs independently record warm-up, HIGH/LOW levels, retrigger setting and delay. HIGH must meet the ESP32 input criterion while staying in the3.3 V domain; do not accept5 V OUT. Supply KY-018 from verified3.3 V, measure bright/dark polarity/range and noise; raw ADC counts are not lux. For GY-302 establish regulator/DVI/pull-up rails before I2C use; sensor VCC must meet its actual2.4..3.6 V operating range.
- **Stop:** uncertain pin order, overvoltage/back-power, sensor heating, unstable supply or uncharacterized input. A series resistor does not cure unsafe voltage.
- **Record:** per-unit voltages/current, timings, noise, polarity and module photos. Do not mark calibration confirmed without actual evidence.

## 8. E2 assembly

- **Components:** dedicated PIR, one white LED and 330 ohm series resistor for initial test; reviewed five-LED driver/resistors only later.
- **Dependencies:** stage7 E2 PIR passed; reviewed3.3 V LED circuit and separately authorized E2 I/O test build.
- **Checks / expected pass:** assemble unpowered, inspect polarity and resistor placement, then verify only the reviewed E2 gate/test path. Confirm warm-up ignores events, motion lights the indicator, repeated motion refreshes timeout and inactivity turns it off. Start with one low-current LED; each LED in the later five-light circuit needs its own resistor and external default-off driver.
- **Stop:** light unexpectedly on at reset, wrong PIR, abnormal current or timer/control behavior. Do not bridge5 V onto the LED GPIO.
- **Record:** wiring photo, LED/resistor voltage drop/current, warm-up, retrigger/off timing and restart behavior.

## 9. M2 sensor assembly

- **Components:** second independent PIR, KY-018, reviewed bias/protection and Nano input wiring.
- **Dependencies:** stages7 and 8 as appropriate; relay/strip power still disconnected.
- **Checks / expected pass:** qualify the independent M2 PIR and ADC1/A0 path, ADC resolution/attenuation/saturation, dark/bright polarity and hysteresis from measured data. Verify E2 motion is not reused as the M2 signal. Automatic ON must remain inhibited with missing/invalid/uncalibrated evidence. Save confirmed settings only after characterization; modes still require deliberate selection.
- **Stop:** coupled/shared PIR readings, out-of-domain ADC voltage, unstable reference, saturation presented as calibrated lux or unsafe mode restoration.
- **Record:** separate sensor identity, representative ADC distributions, selected threshold/hysteresis and validity/disconnection cases.

## 10. Relay electrical verification

- **Components:** exact HL-52/BESTEP module, no contact loads, meter, current-limited adjustable supply, reviewed test resistors/interface devices and photos.
- **Dependencies:** exact board trace/part review and dedicated nominal 3 V test supply. Do not use Nano3V3 or 5 V. A3 V coil label alone does not establish module tolerance.
- **Checks / expected pass:** with power removed map accessible VCC/GND/IN networks, transistor/diode orientation and coil paths; in-circuit resistance may include parallel parts and is not automatically coil resistance. Establish a matching datasheet or safely characterize at nominal 3.0 V under current limit with no MCU attached. Measure idle/each/both-channel current, IN open voltage, pull-up resistance, sink current, threshold and contact state. Use a current-limiting test resistor first; never short an unidentified input to a rail. Verify flyback path and heating. Then validate an isolating default-OFF interface and each reset/unpowered/brownout sequence with no loads.
- **Stop:** unknown supply range/circuit, unexpected coil current, missing clamp, input outside reviewed interface limits, floating/reset activation or regulator heating. Do not increase to3.3/5 V to force a click; redesign the interface/supply if measurements contradict assumptions.
- **Record:** both-side photos, traced schematic, measured values and reset/contact waveform evidence. Only then consider separately reviewed low-voltage DC contact loads; mains remain excluded.

## 11. RGB strip verification

- **Components:** identified strip/HCT,100 nF bypass,1000 uF16 V bulk capacitor,330 ohm data resistor, defined input/OE bias, reviewed enable interface and scope access.
- **Dependencies:** reviewed5 V branch/fuse/current limit, power-sequencing/default-off design, stage6 pin identity and an authorized implemented transmitter. Current production strip backend remains blocked/unimplemented.
- **Checks / expected pass:** unpowered polarity/DIN-direction/bypass/ground check; verify HCT14=VCC,7=GND, active channel A/Y/OE by datasheet. Unused inputs are defined, unused OEs HIGH. Keep active OE disabled by its own5 V pullup until safe enable through an isolating interface. Never connect that5 V pullup directly to ESP32. Verify no signal drives an unpowered HCT/strip/MCU. First use all-off then a single low-brightness pixel; measure5 V/DIN waveform, reset timing and current before increasing. Actual revision dictates timing; do not assume every WS2812 uses the old50 us reset.
- **Stop:** unknown LED revision/pin order, missing bias, reversed electrolytic, overshoot, back-power, unintended reset illumination, supply droop or heating. Brightness limiting is not electrical protection.
- **Record:** revision, current at tested patterns/brightness, logic amplitudes/edge/reset captures, rail droop and shutdown/startup behavior. No strip output was sent in Round7A.

## 12. M6 sensor and switch verification

- **Components:** GY-302, two COM/NC limit switches, external10 kohm3.3 V pullups, meter and approved I2C/limit test paths.
- **Dependencies:** stages6/7; motor power physically disconnected.
- **Checks / expected pass:** use A4/GPIO11 SDA and A5/GPIO12 SCL, pullups to the verified3.3 V domain; qualify selected0x23 address, readings and disconnect/freshness behavior. With power removed verify switch contact continuity. COM-to-ground/NC sense should be LOW during normal travel and HIGH on actuation or open wire. Test bounce, both asserted, stale/disconnected and short-to-ground cases. Raw assertions must inhibit intent before qualified debounce; no automatic resume or homing.
- **Stop:** pullups to5 V, invalid limit polarity, contradictory/unreliable readings or incorrect address/reset circuit. A single open NC wire can mimic an endpoint; do not treat it as verified position.
- **Record:** switch contact/wiring photos, measured rails/polarity, debounce/freshness behavior and explicit cable-failure limitations. Leave wiringVerified false until review accepts actual observations.

## 13. Unloaded motor testing

- **Components:** labelled5 V motor/ULN2003 board, protected/current-limited branch, meter/scope, verified default-LOW inputs and physical power disconnect; no curtain attached.
- **Dependencies:** stage12 passed, matching coil/driver electrical review, real backend separately implemented/reviewed, flash/motion timing arbitration resolved and explicit motor authorization. No physical homing.
- **Checks / expected pass:** unpowered measure center-tap/winding resistances and confirm ULN COM clamp return to motor positive and emitter ground. Verify3.3 V input drive under actual load, sequence/connector order and reset all-OFF with no motor first. Begin with a very small bounded phase budget (e.g.8..32 steps), conservative timing and immediate power-removal access. Measure phase current, driver drop, coil/driver heating, actual direction and stop response; OFF before reversal. Existing logic's4096 default is not an approved physical travel budget.
- **Stop:** incorrect phase/direction, no movement, jam, excessive current/temperature, missed/stretched stepping, limit/STOP delay or power-sequence energization. Do not increase current/voltage or auto-home to diagnose.
- **Record:** winding/current/thermal values, phase order, timing captures, step count versus observed motion and reset/STOP results. Logical steps do not prove displacement.

## 14. Curtain mechanism calibration

- **Components:** lightweight mounted mechanism, safe coupler/spool, secure switches, mechanical stops, guarded wires and reachable power cut.
- **Dependencies:** unloaded motor and all safety tests passed, reviewed mechanics and explicit movement/calibration authorization.
- **Checks / expected pass:** manually inspect unobstructed travel and switch placement; allow measured stopping margin before hard stops. Begin short bounded movements with an observer at the disconnect. Establish real direction, travel/step/deadline limits, backlash/slip, switch timing and safe de-energized behavior. Homing requires a separate explicit reviewed direction/procedure; never assume boot position or restore old motion.
- **Stop:** coupling slip, pinching/snags, switch miss, unsafe release, stall, repeated faults or unexpected motion. Do not clear faults and repeat without diagnosing the cause.
- **Record:** mechanism drawing/photos, measured travel/stop margin, calibrated bounds, endpoint evidence and fault-recovery results.

## 15. Full-system integration

- **Components:** individually passed subsystems, approved fused power distribution, instruments, actual application build and test checklist.
- **Dependencies:** stages1..14 applicable passes, wiring review and separate authorization; no unresolved reset/backfeed/flash-motion blockers.
- **Checks / expected pass:** verify measured combined current/voltage/temperature and startup/inrush against the actual supply/fuse/wire ratings. Test E2 independence, M2 Manual/Automatic/schedules/sensor failures, M6 light/time/dashboard/STOP/fault behavior, network loss/reconnect, trusted-time loss/restoration, power/reset during pending storage and durable replay. Record UI logical versus physical state separately. Use the timing/memory plan below under slow clients, full schedule table and actual NVS writes.
- **Stop:** brownout, unintended activation, untrusted-time execution, stale/repeated movement, unsafe stack/heap margin, deadline/limit latency or insufficient power headroom. Fall back to the last individually accepted stage.
- **Record:** full wiring diagram, firmware/circuit revisions, measurements and logs, requirements acceptance matrix, remaining limitations and demonstration evidence. A failed stage is not a partial electrical approval.

## Full-application memory and timing measurement plan

Static build RAM is not runtime heap. On the board, capture total/free/minimum/largest-block **internal** heap separately from PSRAM before Wi-Fi, after connection, with four HTTP sockets, full16-schedule/eight-result snapshots, repeated CRUD/NVS writes, reconnect/time correction and long-running polling. Record allocation failures/fragmentation and reset causes. Do not move DMA/ISR data or task stacks into PSRAM without SDK review.

Measure loop, network worker, HTTP and storage worker stack high-water marks using actual handles. The pinned Xtensa port defines StackType_t as uint8_t; record byte units (do not blindly multiply by four from generic FreeRTOS examples). Source sizes are loop default8192 bytes, network6144, HTTP12288, storage12288; these are configured allocations, not measured margins. HTTP GET uses an8192-byte local response in a12288-byte stack, so exercise its deepest error/auth/copy paths. NVS journal workspaces are global, not another stack allocation.

Instrument loop/limit polls, logical phase requests, raw assertion handling, physical output-off and STOP delivery with monotonic timestamps and a scope/logic analyzer under controlled test loads. Establish worst observed gaps while SNTP/DNS/reconnect, slow HTTP, logging and real NVS commit/erase occur. Existing defaults are3 ms minimum logical phase interval and 10 ms limit polling; these are not guaranteed deadlines or measured physical stopping distance. Record all late/skipped phase behavior rather than issuing catch-up bursts.

**Pre-motor blocker:** a write can start while idle, then overlap a later motion request. The current motor-active handoff check alone is not complete flash/motion arbitration, and flash-cache stalls can affect both cores. Before physical motor enablement, review an interlock that excludes starts during in-flight flash operations (or another validated timing architecture), then measure it. Wire's internal waits and cooperative HTTP STOP also need measurement; no hard real-time guarantee or hardware emergency-stop claim is made. Do not enlarge stacks, disable watchdogs/brownout or weaken safety gates to hide a failure.

Framework NVS startup still occurs in diagnostic and application images. A project linker guard prevents Arduino error-triggered formatting; failed initialization requires recovery. It does not erase or migrate storage.
