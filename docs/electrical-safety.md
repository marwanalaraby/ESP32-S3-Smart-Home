# Actual electrical interfaces and restrictions - S2C

All seven physical gates remain false and commissioning defaults deny I/O. No connection, upload, port probe, sensor sampling, actuator power or electrical measurement occurred. Use low-voltage DC loads only. Software success does not establish physical acceptance.

## Nano and power

Nano-M has a documented USB/VIN path and SJ1 jumper that require actual inspection. During development, laptop USB powers Nano and a separate Yingjiao supply powers external loads; grounds are common with separate heavy returns. Never tie external positive to laptop USB positive, VBUS or Nano3V3. Do not feed5V to NanoVIN (manufacturer documents VIN6-21V). Do not use the Nano regulator as a relay-coil/strip supply. Signals can inject current even when positive supplies are separate. Protect and label DC distribution; do not route aggregate actuator current through breadboards/Dupont. Include an accessible physical actuator disconnect.

## Five owned LEDs and sensors

Each white LED has a separate owned330-ohm0.6W1% resistor from+5_LED to anode; cathodes join QH drain. Candidate IRLML2502 G1/S2/D3 uses GPIO5 through330ohm and100k G-S pulldown; source goes to ground. It is an additional part/adapter, not owned inventory. Do not drive five LEDs directly from GPIO. Typical VF3.3V gives5.15mA; conservative5.25V/326.7ohm/VF0 gives16.07mA and84.37mW, which does not establish the unknown LED's current rating. All five owned LEDs are E2; relay demonstration loads are separate additions.

PIR1/PIR2 are separate modules, supplied through the protected sensor rail; each has1k series/10k pulldown. Verify actual pin order, output voltage, warm-up/retrigger and rail orders. KY-018 is a qualified3.3V divider to ADC1 GPIO1, never a5V analog output; polarity/calibration remain unknown. GY-302 needs actual regulator/DVI/address/pullup inspection; SDA11/SCL12 pull up only to 3.3V. Optional4.7k parts depend on existing pulls. Raw LDR counts are not lux.

## Owned RBS16464 relay

The main component is RBS16464/HL-52 V1.0/BESTEP03VDC, not the unpurchased Seeed/LVC replacement. Supplier documentation states nominal3V context and low-level triggering, without establishing VCC tolerance, input thresholds/current, driver/flyback network or startup/two-channel consumption. A coil marking does not supply those missing specifications. Neither5V nor Nano3V3 powering is accepted.

Proposed REG1 independently supplies a qualified relay rail, nominal3.0V design target. Exact part/current/output limits/stability capacitors remain unresolved. GPIO21/47 drive two matched2N3904 candidates through2.2k base resistors, with 100k B-E biases; emitters ground, collectors IN1/2. Optional10k input pullups go to the relay's OWN rail only. Controller HIGH activates NPN and requests module LOW. Qualification must establish input sink demand<=5mA and actual LOW/HIGH margins. NPN sinks are not galvanic isolation or universal power-off protection; qualify both rail orders and possible junction injection. A distinct direct-low firmware profile is conditional on additional voltage/current/power acceptance and is NOT selected wiring.

Trace/verify flyback and release behavior, both-coil current, reset/brownout/float behavior and contact continuity. COM feeds fused low-voltage5V; NO feeds separate330-ohm/additional LED loads, NC insulated. Contacts remain Unknown without feedback; LOW GPIO does not prove a welded contact opened. Seeed103020132/LVC2T45 remains an unowned fallback only.

## Seven-pixel ring and HCT

The actual ring has seven pixels; matched Reichelt/Soldered333055 documents list generic WS2812B rather than a proven V6 revision. Unknown silicon timing denies activation. U2 DIP14:14=+5_RGB,7=GND;1/OE pulled10k to its own5V and sunk by NPN;2A=GPIO7 with 10k GND;3Y through330ohm to DIN with 10k DIN-GND. GPIO38 uses2.2k base/100k B-E, emitterGND/collectorOE. Unused OE4/10/13HIGH, A5/9/12GND, Y6/8/11open. Owned100nF goes at 14/7; owned1000uF/16V at ring entry with correct polarity. Confirm actual manufacturer/pinout; a matching Reichelt listing identifies TI SN74HCT125N, TTL VIH2V/VIL0.8V at 4.5-5.5V. Do not substitute HC or assume Ioff protection.

HCT rail-loss/back-power behavior remains an explicit blocker. Initial zero/latch, successful transport and OE disable do not prove pixels dark. Identify the ring revision and qualify power orders, timing/GRB/reset, current/inrush and first/last-pixel waveform before activation. No power-good sensor or isolation guarantee is invented.

## CamdenBoss limits and motor

CSM40510F is SPDT short lever with PCB terminals. COM goes to GND; NC to GPIO13/14 with external10k to 3.3V; NO unused. Manufacturer function labels are used, not guessed numerical terminal IDs. PCB pad mapping/continuity and low-current AgNi10 contact reliability remain unverified. RawHIGH inhibits the relevant direction before debounce. Open wire can resemble endpoint; GND short/weldedNC hides actuation. This is not certified safety wiring.

ULN inputs8/9/10/17 have external10k pulldowns. Confirm actual module traces: emitter8GND, COM9+5_MOTOR for clamps, and motor common-positive/phase map; colors do not prove direction. Confirm motor5V label, coil/input current, supply drop, torque, clamps, temperature and mechanical release/backdrive. No invented measured travel or boot homing. Motor bypass/reservoir are additional unless verified onboard.

Application leases exclude conflicting flash/motion/RGB operations. Wire/RMT workers isolate blocking calls, not MCU-wide cache stalls. Host tests and CPU isolation do not prove physical STOP latency or current decay. See [compatibility](actual-component-compatibility.md), [power](power-distribution.md), [BOM](bom.md), [register](wiring-connections.md) and [commissioning](hardware-commissioning.md). Reference links are in the compatibility matrix.
