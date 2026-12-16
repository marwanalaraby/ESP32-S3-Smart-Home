# Consolidated missing components and tools - Round 7A

**Inventory check and technical specification list, not a purchase order. Nothing was purchased.** Check [received inventory](hardware-inventory.md) before obtaining duplicates. A required item whose receipt is unconfirmed is not asserted to be absent. Conditional interface selections remain subject to electrical review and measurements.

## Required for the selected feature design

| Quantity / priority | Item and minimum specification | Reason / availability |
| --- | --- | --- |
|1, before electrical commissioning | Digital multimeter: DC voltage with 0.01 V resolution near3/5 V; resistance including tens of ohms; continuity; diode test; protected probes; fused DC current ranges suitable for mA and at least2 A branch measurement (typically a separately fused10 A range with stated duty limit) | User has none. Required for polarity/rail/coil/contact/input/current checks. Borrow a suitable meter rather than buying an unsafe unfused product |
|2 units total | Independent HC-SR501 PIRs | Received type reported, physical count unresolved. Buy only if fewer than two are present; TA condition forbids sharing |
|1 supply | Regulated5 V3 A DC adapter, protected/current-limited, documented connector polarity and current rating | Not physically confirmed. Verify loaded output before connection; nominal rating is not a measurement |
|1 strip /1 buffer |15-pixel5 V WS2812B plus SN74HCT125N PDIP14 | Not physically confirmed; identify actual strip revision. HCT replacement is plausible, not bench-qualified |
|2 | Mechanical switches with accessible COM/NC contacts, mechanically suitable for low-current limit sensing | Not physically confirmed. Do not substitute unknown NO-only contacts into the NC design |
|5 full design;1 initial E2 | White LEDs with identified current/voltage data | Not physically confirmed; one resistor per LED |
|7 full design |330 ohm,1/4 W resistors, preferably1% or 5% | Five LED series resistors, strip data series resistor, hallway MOSFET gate series resistor. Not confirmed. Initial E2 needs one; a pack of10 includes optional spares |
|13 selected full design |10 kohm,1/4 W resistors | Two PIR pulldowns, four ULN input pulldowns, two NC pullups, HCT data and strip DIN pulldowns, active HCT OE pullup, two relay input pullups. Actual module biasing may change the needed count after review; do not blindly parallel onboard pulls |
|3, plus1 if GPIO-controlled OE used |100 kohm,1/4 W resistors | Two relay-interface base pulldowns and hallway gate pulldown; extra for isolated OE interface |
|2, plus1 if GPIO-controlled OE used |2.2 kohm,1/4 W resistors | Conditional2N3904 input-interface base resistors, only after measured relay IN current is within reviewed sink design |
|2 |1 kohm,1/4 W resistors | Proposed PIR signal series protection; does not make an overvoltage or unpowered-input connection safe |
|2, conditional |4.7 kohm I2C pullups to3.3 V | Only if breakout lacks suitable pullups; measure effective resistance/rail first |
|1, relay operation blocker | Independent adjustable regulated relay branch, nominal 3.0 V, initially at least0.5 A continuous design allowance, with verified5 V input compatibility/thermal behavior | Could be a current-limited lab supply for initial tests; full system needs a reviewed regulator. Final current rating must exceed measured two-relay demand with margin. No Nano3V3 or 5 V direct coil feed is approved |
|2, conditional circuit |2N3904 NPN, correct TO-92 pinout, or reviewed3.3 V-controlled isolating sink equivalent | Relay IN interfaces; no direct GPIO connection until exact board input is characterized. Base resistor/pulldown and own-rail IN pullup are part of the design |
|1, five-LED design | Logic-level N-MOSFET on a usable package/breakout, RDS(on) specified at VGS<=2.5/3.3 V, low-voltage load rating comfortably above50 mA | Five LEDs must not be powered as a group from one GPIO. Threshold voltage alone does not qualify a MOSFET; unnecessary for the initial one-LED bench circuit |
|1, conditional OE design | Isolating NPN/open-drain enable interface or reviewed hardware power/enable interlock | HCT OE pullup belongs to5 V; it must not connect directly to an ESP32 pin. GPIO-controlled OE would need a reviewed additional allocation, e.g. currently spare Nano D11/GPIO38 |
|2 additional |100 nF ceramic bypass capacitors, voltage rating>=10 V | Existing one is reserved for HCT14-to7. Additional motor/relay branch entry bypassing in the proposed wiring; regulator-specific capacitors must follow its datasheet |
|1 |100..470 uF electrolytic,>=10 V, correct polarity | Proposed local motor branch reservoir; existing1000 uF16 V belongs at strip entry |
|1 set |DC-rated fuse holders and selected fuses for main/strip/motor/relay branches | Protect distribution conductors. Candidate ratings and limits are in power-distribution.md; final choices depend on measured inrush/steady current and connector/wire ratings |
|1 |Accessible DC-rated actuator-supply disconnect, suitable for actual current/inrush | Local physical power removal; web STOP is not an independent hardware stop |
|Distribution capacity>=7 terminals per rail |Two additional WAGO221-415 plus short links, or an equivalently suitable protected DC distribution block | Two received five-way blocks do not automatically accommodate source plus all independent load returns; never mix positive/ground in one commoned block |
|As needed for selected power mode |Rated insulated connectors, strain relief and approved USB power feed | Standalone5 V source must feed Nano through a reviewed USB path, without PC-positive/VIN/VBUS conflict. Keeping PC USB-only avoids buying that feed for initial tests |

A relay supply and input circuit are **not finalized** by this list. The exact HL-52 input current/thresholds, flyback and startup behavior still govern the choice. If measured IN current exceeds the proposed<=5 mA design condition, redesign rather than assuming2.2 kohm/2N3904 remains adequate. Final capacitor/regulator/fuse requirements must come from the chosen parts, not a generic module name.

## Assembly and mechanical items

| Item | Required when / minimum purpose |
| --- | --- |
|Wire stripper/cutter | Required for preparing the received bulk cable without cutting strands |
|Small screwdriver | Required if the actual barrel/relay/fuse terminals use screws; match the terminal size |
|Soldering equipment or access to a supervised lab | Required if strip leads, resistor networks, switches or chosen driver breakouts need soldering. Presoldered Nano headers do not make every other joint solderless |
|Heat-shrink/insulation, labels, cable ties and mounting/strain relief | Required for exposed joints and mechanically secure assembly; no loose mains-style test clips on a moving mechanism |
|Lightweight curtain fabric, support frame/rail, spool/coupler, secure motor mount and mechanical stops | Required for the selected M6 curtain demonstration. Size/travel/torque must be designed and calibrated; exact dimensions cannot be selected without the mechanism |
|Guarded wire routing and accessible stop location | Required before movement; do not depend on motor holding torque to support an unsafe load |

## Optional purchases / required access for particular acceptance tests

Spare resistors/LEDs/jumpers, a breadboard power module of verified output, USB current meter, logic analyzer and a temperature probe can help debugging but are not all mandatory purchases. **Access to an oscilloscope or suitable timing instrument is required before signing off reset/backfeed waveforms, HCT/WS2812 signal integrity and motor/limit/STOP latency.** Borrow university equipment if available; a multimeter cannot capture short reset glitches or microsecond timing. A current-limited bench supply is strongly preferred for first electrical tests and may replace temporary purchases of regulator/test accessories.

Use the meter's voltage/continuity modes correctly: resistance/continuity only with power removed and capacitors discharged. Current is measured **in series**, on the correct fused range/jack and within its duty limit; never place an ammeter directly across a supply. Do not purchase or use equipment to perform mains tests for this project.
