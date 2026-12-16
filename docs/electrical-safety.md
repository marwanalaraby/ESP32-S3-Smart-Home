# Electrical safety and hardware review - Round 7A

**Current actual-board design review; no physical circuit/component has been validated.** The delivered Nano-M replaces the provisional DevKit assumptions in Rounds1-6. All seven hardware gates and all existing controller safety policies remain intact. No hardware connection, upload, energization, electrical measurement or purchase occurred. Only low-voltage DC relay loads are in scope; no mains connection is approved.

Read [Nano migration](nano-board-migration.md), [complete GPIO map](gpio-map.md), [power distribution](power-distribution.md), [inventory](hardware-inventory.md) and [commissioning](hardware-commissioning.md). Older carrier-specific diagrams/budgets remain in Git history at Round6 commit e87621c; they are not current wiring instructions. This review is not the final Fritzing/KiCad wiring diagram required by the university.

## Evidence and controller domain

- **Manufacturer specification:** applies to the identified part/circuit, subject to delivered revision confirmation.
- **User-reported receipt/marking:** not our direct physical inspection and not a measurement.
- **Engineering design/reference estimate:** proposed limits, interfaces and arithmetic requiring qualification.
- **Measured/physically verified:** none in this round.

Waveshare specifies ESP32-S3R8 with 16 MB external quad flash and 8 MB octal PSRAM. All feature signals are nominal 3.3 V, not5 V tolerant. The [ESP32-S3 datasheet](https://documentation.espressif.com/esp32_s3_datasheet_en.pdf) distinguishes R8 (3.3 V VDD_SPI) from R8V/R16V (1.8 V domain affecting GPIO47/48). Check the actual chip marking; do not substitute a different variant into this map. Absolute maxima and headline GPIO drive figures are not operating targets or simultaneous-load budgets. At3.3 V the referenced HIGH/LOW criteria are0.75/0.25 times VDD (2.475/0.825 V); design with margin.

The datasheet describes typical LOW startup glitches on GPIO1..17 and a HIGH glitch on18. We avoid18, straps0/3/45/46, USB19/20, memory26..37, UART43/44, inaccessible clock/JTAG nets and onboard indicator48. GPIO21/47 are not in that listed glitch group, but absence from a table is not a reset-OFF guarantee. Biasing, brownout, ROM/vendor boot behavior, floating inputs and separate-power sequences require actual waveform tests. The Nano RGB is a discrete common-anode circuit on0/45/46, not the former DevKit GPIO38 WS2812B.

The Nano power circuit's CLOSED SJ1 can bypass D3 USB-to-VIN diode isolation. Never join external-positive VIN/VBUS/3V3 to a PC-powered board on a diode assumption. VIN 6..21 V is the published board range; applying the planned5 V supply to VIN is not approved by that specification. Keep a single reviewed controller feed and independent protected load branches/common ground as detailed in the power document. Coils/strip are never powered by GPIOs or assumed spare Nano3V3 regulator capacity.

## E2 and M2 sensor paths

Two physically independent PIRs are mandatory. E2 uses A3/GPIO4; M2 uses D3/GPIO6. Verify count, each actual sensor pin order and output levels. [HC-SR501 vendor reference](https://github.com/circuitrocks/hc-sr501) suggests nominal 5 V supply/approximately 3.3 V output and a stabilization period, but generic clone behavior is not manufacturer evidence for these units. Retain the60-second software warm-up until actual characterization supports changes. Proposed10 kohm pulldown and 1 kohm series signal resistor do not make a5 V output or back-powered MCU safe.

KY-018 uses A0/GPIO1, ADC1_CH0. The [Joy-IT reference](https://sensorkit.joy-it.net/en/sensors/ky-018) describes a divider supporting3.3 V operation; supply the verified divider from 3.3 V, not the vendor example's5 V Arduino rail. Confirm polarity and dark/bright spread before setting calibrated=true.12-bit raw counts and 11 dB attenuation are not calibrated lux; the ADC can saturate near its approximately 3.1 V measurable upper range. Review the [pinned Arduino ADC API](https://github.com/espressif/arduino-esp32/blob/2.0.17/cores/esp32/esp32-hal-adc.h). Wi-Fi does not require moving this ADC1 input.

For initial E2, a single white LED plus330 ohm series resistor can be evaluated at low current. With assumed Vf3.0 V at 3.3 V, current is approximately 0.91 mA; a hypothetical3.6 V rail/Vf2.4 V/5%-low resistor yields3.83 mA. These are reference examples, not measured LED limits. Five LEDs need five resistors and a reviewed external low-side driver, never one shared resistor or five LEDs powered from a GPIO. Proposed N-MOSFET must have on-resistance specified at the actual3.3 V gate drive (preferably<=2.5 V specification), default-low gate bias and known pinout. VGS(th) alone does not qualify switching performance.

## Exact relay investigation and conditional default-OFF design

The user's markings are BESTEP HL-52 V1.0, JQC3F-03VDC-C and VCC/IN1/IN2/GND. The coil code indicates nominal 3 V; it does not identify a traceable complete relay-module schematic. The [RBS16464 supplier page](https://www.roboter-bausatz.de/p/low-level-trigger-relais-2-channel-3.3v-3v) and [four-page information sheet](https://www.roboter-bausatz.de/datasheet/RBS16464.pdf) support a3 V two-channel context and active-LOW input intent. They do not establish this received PCB's circuit or permitted rail tolerance.

| Question | Actual finding / blocker |
| --- | --- |
|Coil voltage|Nominal3 V from reported can marking; do not substitute5 V coil data|
|Coil resistance/power/current|No authoritative matching BESTEP/can-maker specification established; measure/identify before budgeting as a rating|
|Permitted module VCC|Unknown;3.3 V and 5 V are not approved merely from listing text/form factor|
|Input polarity|Supplier says0 V activates; verify each actual channel|
|Input thresholds/current/pullup rail|Unknown; measure before Nano interface selection|
|Transistor/opto topology|Not established; do not infer optocouplers or a JD-VCC jumper from another HL-52 photograph|
|Flyback|Presence/orientation/connection not verified; require photos/trace/diode checks|
|Reset/float/unpowered behavior|Unknown; inspect unloaded contacts and waveforms under all power sequences|

Required evidence is sharp front/back photographs with readable relay, transistor/opto, diode and resistor markings; VCC/GND/IN continuity/traced nets; actual idle/one/both-channel current; IN open voltage/resistance/sink current and thresholds; coil identification/resistance where not masked by parallel circuitry; off-state, regulator ripple/thermal and reset tests. The user lacks a multimeter, so no electrical approval can be inferred now.

A **conditional design** uses a separate approved nominal 3.0 V regulator/lab source, never the Nano3V3 output. Each GPIO21(D10)/47(D12) drives an isolating NPN sink: GPIO -> candidate2.2 kohm ->2N3904 base,100 kohm base-to-emitter, emitter ground, collector to IN; IN pulled up to its own approved relay rail if needed. No relay-side voltage returns directly to an ESP32 input. GPIO LOW/unpowered should leave the transistor OFF and IN HIGH; GPIO HIGH sinks IN LOW. Thus software's future physical driver must account for the external inversion instead of assuming direct active-LOW GPIO wiring.

The [2N3904 datasheet](https://www.onsemi.com/pdf/datasheet/2n3904-d.pdf) provides saturation data at 10 mA collector/1 mA base. The2.2 kohm proposal is restricted to a reviewed measured IN sink requirement<=5 mA with GPIO/base-drive margin; it is not a universal relay driver. Inspect transistor pinout and actual VCE/logic thresholds. A startup-OFF intention is not a verified guarantee; brownout, floating/reset, MCU-unpowered and relay-first/controller-first sequencing must pass unloaded tests. Redesign if those conditions fail. Additional coil diodes/regulation/interface parts depend on what the actual module already contains.

Do not connect contact loads until coil/input behavior is accepted. Later loads remain small reviewed low-voltage DC circuits with separate current limits; no mains, household lamp wiring or use of contact AC ratings.

## RGB strip and HCT interface

The strip and SN74HCT125N remain unconfirmed inventory. [TI HCT Rev.G](https://www.ti.com/lit/ds/symlink/sn74hct125.pdf) specifies4.5..5.5 V supply, VIH>=2.0 V and VIL<=0.8 V, so qualified3.3 V GPIO signals can meet its TTL input requirement. That supports the replacement concept, not a measured waveform or an unconditional AHCT-equivalence claim. The device does not offer a stated Ioff partial-power-down guarantee in this sheet; do not drive it while unpowered or assume output isolation cures input clamp current.

Candidate one-way path: Nano D4/GPIO7 -> HCT A; HCT Y ->330 ohm series resistor -> identified strip DIN, common reference ground. Keep leads short and place the data resistor near DIN for the reviewed assembly. Supply HCT from the strip5 V branch. Put the **received100 nF** directly between pins14(VCC)/7(GND); the **received1000 uF16 V** goes near strip power entry with minus to ground. Do not reverse the electrolytic or use it instead of the ceramic bypass.

Active OE is LOW-enable. Pull it up to its own5 V rail for default-disabled operation; never connect that pullup directly to ESP32. Use a reviewed NPN/open-drain enable or hardware interlock. Unused OEs are HIGH and their A inputs tied to a defined GND/VCC; outputs are unconnected. Define active A and strip DIN LOW with appropriate bias when disconnected/high impedance. A possible future independent enable is spare Nano D11/GPIO38, but it is **not part of the current15-signal allocation or driven by this firmware**. Enabling RGB requires completing that interface/power sequence and any additional pin allocation, not flipping the current compile-time guard.

Sequence the system so no signal drives an unpowered buffer/strip/MCU; disable the path before removing either rail. Data LOW/disabled OE does not itself prove a powered pixel is off: pixel state may be retained and power-up behavior is revision-dependent. A physical supply interlock and an all-off initial frame require qualification.

Use a conservative15x60 mA=0.9 A full-white power allowance until the actual revision is known. [Worldsemi V5/W](https://www.world-semi.com/web/userfiles/productfile/WS2812B_V5WDatasheet_V6.1_EN.pdf) illustrates different thresholds and >280 us reset timing; old0.7VDD/50 us assumptions are not universal. Identify the received strip's sheet before final timing/current design. A future low initial brightness cap, bounded45-byte frame and non-blocking peripheral-driven transmitter are design choices, not implemented electrical output. Scope DIN amplitude, ringing, timing and supply droop before signing off HCT compatibility. No RGB library/transmission/backend was enabled here.

## M6 BH1750 and limit inputs

Use Nano A4/GPIO11 SDA and A5/GPIO12 SCL. The [ROHM-authored datasheet hosted by Velleman](https://cdn.velleman.eu/downloads/29/infosheets/bh1750fvi-e_datasheet.pdf) specifies sensor VCC2.4..3.6 V and DVI reference1.65 V..VCC; GY-302 regulator/pullups/DVI reset topology must be inspected. Supplying a breakout at 3.3 V is not enough if its regulator drop puts the sensor outside range or pullups go elsewhere. Never connect5 V I2C pullups to ESP32. Address0x23 assumes ADDR low; verify rather than assuming every board uses it.

The existing protocol sends PowerOn0x01, Reset0x07 and continuous high-resolution0x10, waits180 ms by monotonic scheduling, then requires a valid two-byte sample; failures invalidate freshness and retry without restoring stale lux. The gated Wire path uses 100 kHz/10 ms transaction timeout, but its mutex can wait indefinitely in the pinned implementation. One loop-context owner is mandatory; timeout alone is not a hard bound. [Pinned Wire source](https://github.com/espressif/arduino-esp32/blob/2.0.17/libraries/Wire/src/Wire.cpp)

Proposed switches: each COM to ground, NC sense to A6/GPIO13 (OPEN) or A7/GPIO14 (CLOSED), external10 kohm pullup to3.3 V. Normal travel LOW; actuation/open cable HIGH. Verify actual COM/NC/NO with power removed. Qualifier defaults remain30 ms debounce,250 ms freshness,10 ms polling, active-HIGH and wiringVerified=false. Raw assertions are forwarded before I2C and inhibit observed intent before debounce; none is a measured physical reaction-time claim.

Both HIGH is contradictory; missing/stale required evidence inhibits/faults logical motion. A single open NC cable can masquerade as an endpoint; a short to ground/welded contact can hide an endpoint. This is not continuously supervised wiring, verified physical position or certified safety. Mechanical stops and accessible power removal remain necessary. Do not enable movement/homing from a guessed switch state.

## Motor and ULN2003

Motor inputs now occupy D5..D8 (GPIO8/9/10/17), each with proposed external default-LOW bias. The received motor voltage/coil resistance and board IC/indicator/clamp paths must be confirmed. The [5 V50 ohm reference](https://robotix.ah-oui.org/user_docs/dos08/28BYJ-48.pdf) is not a measurement of this kit. Verify all five wires/center tap, winding order, mechanical direction, rated current and temperature before any load.

ULN2003 sinks current; emitter return belongs to common ground and COM clamp return to the motor-positive rail, not logic3.3 V. [TI ULN2003A](https://www.ti.com/lit/ds/symlink/uln2003a.pdf) specifies input conditions including2.4 V at 200 mA and 3.0 V at 300 mA under stated tests; saturation loss/input current/thermal loading and actual clone-board resistor/LED networks still need review.3.3 V control is plausible at these small motor currents but not qualified solely by a logic-high label. No coil current may pass through a Nano supply/ground jumper.

The existing eight-phase half-step planner, at most one due logical step per call, direction/reversal rules, step budget and deadlines remain unchanged. Actual driver startup must preload all inputs LOW, ensure physical inhibit, then configure outputs; coherent phase application must not accidentally energize extra coils. STOP/fault/invalid request must remove physical intent before any new phase, and no queued phase may resume after power/clock/network restoration. This physical backend remains unimplemented/compile-time blocked. No motor or homing was energized.

Default3 ms logical step intervals,4096-step cap,30 s movement/15 s homing timeouts and unknown-position startup are software choices, not calibrated mechanics. Hot coils, stalls, missed steps, slip and gravity/release are not automatically detected. Current flash-write handoff is not complete motion/flash arbitration: resolve the possible in-flight write/motor-start overlap and measure cache stalls before physical motor enablement. See the commissioning timing plan.

## Driver preparation and preserved boundaries

| Path | Existing production logic/interface | Before a later physical backend |
| --- | --- | --- |
|E2 PIR/LED|Hallway begin/update; warm-up/timeout; GPIO gate false|Qualify sensor/single-LED or external five-light driver; inactive latch before output mode|
|M2 PIR/LDR|Lighting gated sampling into SensorFrame; pure validated hysteresis/calibration|Qualify3.3 V ADC/polarity/freshness; do not invent samples while disabled|
|Relays|InhibitedOutputs records computed state, physical feedback Unknown|Separate rail plus measured input/interface; future driver must implement external inversion/default-OFF|
|WS2812B|InhibitedOutputs,15-pixel intent, no transport|Qualified HCT/OE/power sequence and bounded non-blocking transmitter; all-off initialization|
|BH1750|Timed Bh1750Protocol with gated Wire transport|Verify address/DVI/pullups and bus failure latency|
|Limit switches|LimitInputs/publishLimits separates raw/qualified evidence|NC/protection/wiring qualification and measured acquisition/stop delay|
|ULN2003|StepPlanner/StepStatus -> InhibitedMotor, no GPIO backend|Reviewed phase drive/inhibit/flash-motion arbitration and physical safety tests|

Hardware-independent protocol, output-boundary and planner logic is retained and regression-tested. New host transport spies execute the actual Arduino adapters and confirm zero GPIO/ADC/I2C accesses during disabled startup/polling/logical ON/reinitialization/rollover. These tests are software evidence, not electricity or motion. No compile-time guard was removed, no driver-implemented claim changed and no feature-control logic was rewritten.

## Approval blockers

The consolidated [missing-components list](missing-components.md) and [15-stage plan](hardware-commissioning.md) identify exact equipment/measurements. Critical blockers are actual board/rail identity, no current multimeter, unresolved relay circuit/supply, unconfirmed RGB/HCT/switch/power items, missing bias/protection/interfaces, real sensor calibration/limits, flash-motion timing, output backends and mechanical calibration. Do not bypass these by increasing voltage, changing one Boolean, clearing a fault repeatedly or declaring the physical state OFF without feedback.
