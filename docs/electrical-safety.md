# Electrical safety and hardware review

Updated Round 4, 2026-12-14; earlier review and reference calculations are retained with their assumptions. **Design review and software boundaries only: no wiring, supply, component, GPIO behavior, or actuator has been physically tested.** This document does not approve connecting loads or flashing firmware. The prototype uses low-voltage DC only: nominal 5 V distribution and component-appropriate supply branches, with 3.3 V controller logic. RBS16464 is described by its vendor as a 3 V module; its permitted supply remains unresolved. No mains wiring or mains relay loads are in scope. Round 4 adds hardware-independent M6 qualification/control/protocol/step-planning software, with every physical M6 path disabled. Actual software verification belongs in [validation](validation.md); it is not electrical acceptance.

The 15-signal allocation in [GPIO map](gpio-map.md) and `include/gpio_config.h` is provisional. It covers separate E2/M2 PIRs, hallway driver, LDR, two relays, strip data, I2C, four motor-driver inputs, and two limits. CLOSED limit is GPIO17; GPIO15/16 remain available for the optional 32 kHz crystal function. Exact carrier SKU, PCB revision, and fitted components must be identified before this map becomes a wiring plan. See [board review](hardware-and-board.md).

## Evidence labels

- **Documented specification:** a linked manufacturer's specification or published carrier circuit; it applies to the identified part/revision, not automatically to a generic module.
- **Reference calculation:** arithmetic from explicitly stated example values; not a measurement or guaranteed maximum of the ordered component.
- **Engineering decision/assumption:** a proposed design constraint, allowance, or software policy requiring validation.
- **Pending check:** an unresolved item that prevents electrical approval.

## Controller voltage, GPIO, and reset

**Documented:** the WROOM-1 module operates from 3.0-3.6 V, nominally 3.3 V. GPIO logic levels depend on their supply domain; these are not 5 V input signals. Absolute-maximum ratings describe stress limits, not operating targets, allowable load budgets, or permission to drive LEDs/motors directly. Design external signals for nominal 0/3.3 V with margin. Do not treat 3.6 V as a target GPIO drive voltage. [Espressif module datasheet](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf), [ESP32-S3 datasheet, electrical characteristics](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf)

At a 3.3 V GPIO supply, the SoC's input criteria are HIGH >=2.475 V and LOW <=0.825 V. Table 5-4 lists typical source/sink currents of 40/28 mA at PAD_DRIVER=3 under its stated output-voltage conditions; those are not guaranteed safe per-pin load maxima or a simultaneous package budget. The one-LED design deliberately targets less than about 4 mA, rather than designing to those typical drive figures. Internal pulls are typically 45 kohm and are not precision external bias components. [Espressif DC characteristics, Table 5-4](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf)

**Documented:** ESP32-S3 Table 2-2 lists typical approximately 60 us LOW output glitches on GPIO1-17, including the GPIO15/16 crystal pins; GPIO18 also has HIGH glitches. The selected relay pins GPIO21/47 are not listed there. **Not listed does not mean guaranteed safe at startup.** Reset settings, boot code, supply sequencing, external pulls, brownout, and disconnected controller behavior still matter. Firmware's eventual inactive levels are relay HIGH, hallway driver LOW, motor-driver inputs LOW, and strip data LOW; those are software intentions, not verified power-up waveforms. [ESP32-S3 datasheet, pin/reset tables](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf)

**Pending:** use external default-off interfacing appropriate to each identified actuator. Prevent loads from being energized while the controller is unpowered, resetting, inhibited, or disconnected. Inspect signals with loads disconnected before any later actuator test. Round 4 software control logic does not authorize GPIO/output enablement. E2, M2 and M6 hardware gates remain false. Relays, strip, and motor remain physically inhibited; the strip boundary has no RGB hardware backend or added RGB library. M6's unavailable motor backend cannot be enabled merely by changing its hardware Boolean.

## Grounding and power paths

**Engineering proposal:** distribute 5 V from the regulated supply through suitable connectors and protected branches, with a common reference ground. Any lower-voltage branch, including a possible relay supply, needs its own identified voltage and current requirements; do not wire RBS16464 VCC to the 5 V rail. Return strip, motor, and relay-branch current to the distribution point rather than through an ESP32 ground jumper or a sensor's return wire. Keep high-current paths short and use appropriately rated insulated wire; do not assume breadboard rails and thin Dupont leads support the full supply current. Review branch protection, connector ratings, strain relief, polarity, and voltage drop.

Use **one verified controller power path at a time**. The Waveshare carrier has USB and external supply circuitry, but USB-host backfeeding behavior has not been established for the delivered board. Do not join external 5 V and USB power on an assumption. Inspect the actual schematic/revision and choose an approved isolation or power-selection arrangement first. A shared ground does not authorize joining two positive supply outputs. [Published Waveshare schematic](https://files.waveshare.com/wiki/ESP32-S3-DEV-KIT-N8R8/ESP32-S3-DEV-KIT-N8R8-schematic.pdf)

The ordered 5 V/3 A supply is an inventory specification. Its voltage, regulation, current capability, connector polarity, and protection have not been measured. ESP32 GPIOs and the carrier's 3.3 V output must not supply motor coils, relay coils, or the LED strip.

## Approximate planning budget

The following is a **retained hypothetical planning example**, not a verified worst-case design or the current RBS16464 power plan. Assume 5.0 V, traditional 60 mA/pixel full-white strip demand, a legacy 5 V motor reference, and hypothetical **5 V** relay coils of 0.36 W each. **The 5 V coil voltage, 0.36 W power, and resulting totals are not RBS16464 ratings.** Controller/auxiliary allowances below are engineering placeholders, not manufacturer maxima. The actual relay branch and any converter losses must replace this row before approving a system budget. [Legacy motor reference](https://robotix.ah-oui.org/user_docs/dos08/28BYJ-48.pdf)

| Branch | Assumption/calculation | Current at the example 5 V rail |
| --- | --- | ---: |
| 15-pixel strip | 15 x 0.060 A | 0.900 A |
| Stepper, two coils active | 2 x 5 / (50 x 0.93), ignoring driver voltage drop | 0.215 A |
| Two hypothetical 5 V relay coils; NOT RBS16464 | 2 x assumed 0.36 W / 5 V | 0.144 A |
| Controller/carrier | Provisional reserve including wireless activity and carrier electronics | 0.500 A |
| Sensors, logic, indicators | Provisional auxiliary reserve; includes uncharacterized module overhead | 0.050 A |
| Five white LEDs and driver | Rounded allocation for a reviewed 5 V branch with one resistor per LED | 0.050 A |
| **Example subtotal** | Sum of above assumptions | **1.859 A / 9.295 W** |
| **Example with 25% margin** | 1.859 x 1.25 | **2.324 A / 11.62 W** |

The numerical result is below the supply's stated 3 A rating but **does not establish that the supply or wiring is sufficient**. Replace every placeholder with the received component's data and measured peak/continuous demand. Recalculate for rail tolerance, simultaneous operation, startup transients, driver losses, converter efficiency, heating, and usable supply margin. The 60 mA/pixel value is a planning assumption: WS2812B revisions differ, and the actual strip revision is unknown.

For the motor reference, 50 ohm +/-7% at 25 C gives 100 mA nominal per coil at 5 V, or 107.5 mA using 46.5 ohm. Two energized coils give approximately 200-215 mA before accounting for ULN2003 drop. This is not a measurement of the ordered motor; verify winding resistance, rated voltage, temperature, phase sequence, and driver dissipation. Do not energize all phases to test a guessed connection. [Kiatronics-authored legacy 28BYJ-48 reference](https://robotix.ah-oui.org/user_docs/dos08/28BYJ-48.pdf)

**Relay voltage ambiguity remains after identification:** RBS16464's vendor description provides a 3 V context, not a specified supply range or coil power. As a reference calculation only, a hypothetical 0.36 W coil requires 120 mA at 3 V or 72 mA at 5 V; two require 240 mA on the 3 V rail or 144 mA on the 5 V rail. None of those coil/current values is established for RBS16464. Neither a 3.3 V carrier supply nor the 5 V rail is approved for the received module. Do not rely on assumed spare controller-regulator capacity. If conversion is required, budget its 5 V input current using measured load and converter efficiency; do not add currents from different rails directly. See the vendor evidence below.

## E2: two-sensor invariant and hallway lighting

**Mandatory TA condition:** E2 and M2 use two physically distinct HC-SR501 units, with separate GPIOs, readings, and state. E2 uses GPIO4; M2 uses GPIO6. No shared PIR signal or substitution is permitted.

**Vendor reference, not confirmed manufacturer data:** common HC-SR501 documentation describes a nominal 5 V supply, approximately 3.3 V digital output, and about 30-60 seconds of stabilization. Clone regulators, pin order, output voltage, retrigger setting, delay potentiometers, and startup pulses vary. Check the actual seller sheet and module markings, then measure output levels before connecting. Do not infer pin order from an unrelated photograph. [Circuitrocks vendor guide](https://github.com/circuitrocks/hc-sr501)

**Engineering policy:** E2 ignores PIR events for a configurable 60,000 ms startup interval by default. This is a conservative software warm-up policy, not proof that the sensor has stabilized; adjust after characterization. It is separate from the configurable hallway-off timeout. No accepted motion event should be generated simply from boot-time pin state.

GPIO5 is a **hallway driver control**, not a power connection for five LEDs. For one low-current indicator, assume white LED Vf of 3.0 V: (3.3 - 3.0)/330 = 0.91 mA. With assumed Vf >=2.4 V, supply <=3.6 V, and a 330 ohm resistor with assumed +/-5% tolerance, the example upper current is (3.6 - 2.4)/313.5 = 3.83 mA. Thus roughly 1-4 mA is a planning range under those assumptions, not the LED's verified current. Measure Vf and choose resistor/current limits from the actual LED and GPIO specifications.

Five parallel LEDs require **one current-limiting resistor per LED** and a reviewed transistor/MOSFET or suitable driver with a default-off input. Do not use one shared resistor for parallel LEDs or source the entire group from one GPIO. A suitable additional switching device and bias parts are not established by the current inventory.

## M2: LDR, relays, and strip

**LDR:** GPIO1 is ADC1_CH0. The KY-018 reference is a resistor divider supporting 3.3-5 V; use a verified 3.3 V supply and keep its signal within the controller domain. Do not copy the vendor Arduino example's 5 V connection. Characterize signal polarity, dark/bright values, noise, and disconnected behavior. The S3 ADC's approximately 0-3.1 V measurable range at 11 dB can saturate near a 3.3 V rail; raw counts are not calibrated lux. [Joy-IT KY-018 documentation](https://sensorkit.joy-it.net/en/sensors/ky-018), [Espressif ADC documentation](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/adc.html)

**RBS16464 vendor evidence, reviewed Round 3:** the [Roboter-Bausatz product page](https://www.roboter-bausatz.de/p/low-level-trigger-relais-2-channel-3.3v-3v) identifies MakerMind, EAN 4251755803958, and a 3 V two-channel module. Its complete [four-page RBS16464 information PDF](https://www.roboter-bausatz.de/datasheet/RBS16464.pdf) describes VCC, GND, two digital inputs, and activation when an input is at 0 V. This establishes vendor identity and intended active-low behavior; it does not physically identify the delivered revision.

**Still unpublished/unchecked:** the page/PDF supply no circuit diagram, coil model/power, VCC tolerance, input pull-up rail/current, logic thresholds, or guaranteed inactive behavior with floating inputs, reset, brownout, or an unpowered controller. The 3 V description and 3.3 V product title do not qualify a 3.3 V supply tolerance or a 5 V supply. Do not infer an optocoupler, JD-VCC jumper, pull-up, or isolation arrangement from a different relay board.

GPIO21/47 remain provisional logic controls only. Confirm the received markings and resolve the supply/input circuit before designing an external isolating/default-off interface. Pulling an active-low input HIGH in software does not establish a safe off state. Direct GPIO wiring and output enablement remain blocked pending review and later unloaded-contact tests of reset and power-sequence behavior. Relay contacts remain restricted to reviewed low-voltage prototype loads; no mains use is approved.

**Strip level shifting:** the SN74HCT125N is a plausible one-way 3.3-to-5 V buffer because its 4.5-5.5 V supply and TTL input thresholds accept valid 3.3 V logic. It is slower and has different drive/protection characteristics from AHCT; the substitution is not physically validated. Keep the 5 V output away from ESP32 inputs, provide a common reference, define data/OE and unused inputs, and prevent signals driving an unpowered buffer. [TI HCT datasheet](https://www.ti.com/lit/ds/symlink/sn74hct125.pdf), [TI AHCT datasheet](https://www.ti.com/lit/ds/symlink/sn74ahct125.pdf)

Add a **100 nF ceramic bypass capacitor** adjacent to the HCT supply pins; this part is absent from the stated inventory. The 1000 uF electrolytic does not replace it. A proposed 330 ohm series resistor belongs in the buffered data path near the strip's DIN; its placement and waveform must be checked. Place the 1000 uF bulk capacitor close to the strip supply entry, verify polarity, and choose a voltage rating comfortably above the highest verified rail/transient (for example 10 V or higher for nominal 5 V). Confirm the received capacitor's rating. [TI supply/layout guidance](https://www.ti.com/lit/ds/symlink/sn74hct125.pdf)

Confirm strip DIN direction, exact revision, logic threshold, reset timing, current, and supply wiring. A legacy Worldsemi sheet uses a high threshold of 0.7 x VDD, illustrating why direct 3.3 V drive at 5 V cannot be assumed. Later revisions differ. No library setting or compilation verifies these electrical conditions. [Worldsemi-authored legacy datasheet, distributor mirror](https://cdn-shop.adafruit.com/datasheets/WS2812B.pdf)

## M6: light sensor, motor, and limits

### BH1750/GY-302 protocol and electrical boundary

**Documented:** the bare BH1750 requires 2.4-3.6 V and an I2C reference no higher than VCC. Its DVI power-up reset needs a LOW interval of at least 1 us; the software data-reset command does not replace that circuit behavior. The GY-302 regulator, supply drop and pull-up rails remain unidentified. Verify the actual chip supply and 3.3 V bus levels before using GPIO8/9. A module advertised for 5 V input is not proof of safe I2C signals. [ROHM-authored datasheet, distributor mirror](https://www.sunrom.com/download/725.pdf)

**Implemented protocol, physically disabled:** initialization sends separate STOP-ended opcodes `0x01` (power on), `0x07` (data reset), `0x42`/`0x65` (MTreg 69), then `0x20` (one-time high resolution). Conversion waits at least 180 ms without a delay loop. Read two bytes MSB first; at this setting lux is raw/1.2. One-time measurement returns to power-down. The provisional address is `0x23`; `0x5C` requires the appropriate verified ADDR connection. [ROHM instruction/conversion reference](https://www.sunrom.com/download/725.pdf)

The protocol emits at most one bus action per service call, uses a 25 ms completion deadline and 1000 ms retry backoff by default, and publishes invalid data on failed initialization/write/read or saturation. These are engineering timing policies. A genuine zero result is valid darkness; missing data is never substituted with zero. Rejecting raw `0xffff` as saturation and limiting usable lux to 54612 are conservative software policies, not electrical failure detection. Light freshness defaults to 3000 ms. Invalid/stale qualification stays invalid until a new valid frame; no stale sample is restored by timer wrap.

The future Wire path uses 100 kHz and an explicit **10 ms transaction timeout**, but Arduino-ESP32 2.0.17 also takes internal mutexes with `portMAX_DELAY`. That timeout is not a global hard upper bound on blocking. The bus must have one serialized application-loop owner; future shared users require a reviewed bounded ownership design. The acquisition adapter has no physical Wire calls while its gate is false. No extra BH1750 library is needed for this small protocol. [Pinned Wire API](https://raw.githubusercontent.com/espressif/arduino-esp32/2.0.17/libraries/Wire/src/Wire.h), [pinned Wire implementation](https://raw.githubusercontent.com/espressif/arduino-esp32/2.0.17/libraries/Wire/src/Wire.cpp)

New limit evidence is forwarded before a possible bus operation. A completed light read is stamped at completion; subsequent control uses a refreshed monotonic time. Cached valid snapshots are not re-ingested as new acquisitions, so core freshness is not extended by repeated status polling. Explicit invalidation still propagates. These source-level mechanisms do not measure sensor continuity, bus reliability, execution latency or physical stop distance.

### Motor interface and logical movement

**Motor/ULN2003:** GPIO10-13 are driver inputs only. The driver sinks coil current; its emitter return goes to the common ground and the clamp COM connection is required for inductive loads. Verify the actual module's wiring, IC marking, input LEDs/resistors, motor supply, and flyback path. TI's ULN2003A input requirements depend on load: its 25 C reference limits include 2.4 V at 200 mA, 2.7 V at 250 mA, and 3.0 V at 300 mA under the specified test conditions. That does not automatically qualify every clone/board at 3.3 V. Check GPIO output margin, input current, saturation loss, thermal limits, and simultaneous channel load. [TI ULN2003A datasheet](https://www.ti.com/lit/ds/symlink/uln2003a.pdf)

Round 4 implements a logical half-step planner and an inhibited output boundary. Logical masks/step counts are requests, never observations of energized coils or physical displacement. No motor pin is initialized; the backend reports hardware disabled, driver not implemented, no transmission attempted and physical state unknown. A compile-time guard rejects enabling that missing backend. Direction verification is false and the homing direction is Stopped/unconfigured; no automatic physical homing occurs.

The FSM has finite motion/homing deadlines, a maximum logical step budget, STOP priority, reversal settling and latched faults requiring explicit recovery. Its initial position is Unknown, including after a reset during movement. Default planning values such as 30 s travel, 15 s homing and 4096 steps are not measured travel limits or calibration. Before physical drive, validate excitation/connector order, direction, current, mechanical travel, endpoint placement, stop distance and an accessible power-removal method. Software cannot detect every jam, missed step, broken coupling or failed transistor. Removing an output request does not prove a physical stop or that coils are de-energized.

### Limit inputs, NC assumption and failure limits

**Proposed interface only:** if the received switches expose a usable normally-closed contact, connect each COM to ground and NC to its sense input, with an external 10 kohm pull-up to 3.3 V. Normal travel reads LOW; actuation or an open wire reads HIGH. Verify NO/NC/COM and wiring continuity before applying power. No 5 V switch pull-up is allowed. This is not a validated wiring diagram.

OPEN is GPIO14; CLOSED is GPIO17. The qualifier defaults to active-HIGH interpretation, 30 ms pair debounce, 250 ms freshness and **wiringVerified=false**. Physical polling defaults to 10 ms but remains disabled. Raw assertions and contradictory signals are reported immediately when observed; the FSM inhibits the relevant logical movement before waiting for debounce. Stable endpoint/release confirmation requires a new matching valid frame after the debounce interval. Bounce, invalid/unavailable frames and observed staleness remove qualified evidence; no automatic movement resume follows a transient release.

Both asserted inputs are contradictory and cause a latched safe fault. Loss of required limit validity during motion also stops/faults the logical controller. "Immediate" refers to processing an observed frame, not zero physical reaction time: acquisition cadence, cooperative-loop work, bus contention and mechanics have not been measured. End-stop placement must allow a verified stopping margin before any real motor use.

**NC wiring cannot distinguish an endpoint from an open wire.** A stable single HIGH can therefore become a logical endpoint indication while actual position is uncertain. `wiringVerified` records an external review decision; it is not continuous cable supervision or an independent position sensor. A short to ground, welded contact, stuck sensor or an incorrectly placed switch may hide the true endpoint. Neither debounce, two switches nor step counting proves physical position or full fault coverage. Future commissioning must establish credible endpoint behavior, and a suspicious signal requires investigation rather than treating it as calibrated position. [Detailed logical policies and remaining commissioning work](m6-implementation.md)

## Checks required before a later physical test

1. Identify delivered controller revision and every module/coil/sensor marking; reconcile the provisional map with that carrier.
2. Resolve relay supply/input ambiguity, hallway driver parts, missing buffer bypass, external biasing, switch contact type, BH1750 supply/DVI/pull-up arrangement, and protective wiring.
3. Review a complete low-voltage wiring diagram and measured power-path arrangement; establish a revised worst-case budget and branch protection.
4. With loads disconnected, verify rail voltage/polarity, ground continuity, sensor/I2C signal levels, and reset/default-off waveforms, including separate-power cases.
5. Before any physical motor/homing session, identify travel direction, mechanical stops, switch placement, current and safe removal of power. Confirm finite motion/step limits against the actual mechanism; retain all gates disabled until a separately authorized, reviewed test procedure exists.
6. In that later hardware session, test one subsystem at a time using controlled current limits and bounded procedures; record evidence before claiming any component works.

Until these checks are complete, the electrical design remains provisional and hardware actuation remains inhibited. Build success, host tests, and source review are software evidence only.
