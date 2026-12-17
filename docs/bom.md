# Practical actual-component BOM - S2C

No purchases are authorized. Purchased inventory is listed exactly in [hardware inventory](hardware-inventory.md). Borrow tools/loads where practical. Actual markings/quantities and electrical acceptance remain separate.

## Already purchased

| Supplier | Quantity | Component |
| --- | --- | --- |
| BerryBase | 1 | Waveshare ESP32-S3-Nano-M SKU26752 |
| BerryBase | 2 | HC-SR501 PIR |
| BerryBase | 1 | KY-018 LDR module |
| BerryBase | 1 kit | 28BYJ-48 + ULN2003 kit |
| BerryBase | 2 | Breadboards |
| BerryBase | 1 set | 10cm Dupont jumpers |
| BerryBase | 1 | 1000uF electrolytic 16V |
| BerryBase | 1 | 100nF ceramic 50V |
| BerryBase | 1 | GY-302 BH1750 |
| BerryBase | 2 | WAGO221-415 |
| BerryBase | 10m | Red/black speaker cable 2x0.5mm2 |
| BerryBase | 1 | USB-A to USB-C cable |
| BerryBase | 1 | 5.5x2.1mm DC barrel connector |
| Reichelt | 2 | CamdenBoss CSM40510F |
| Reichelt | 10 | YAGEO METALL330 / MF0207FTE52-330R |
| Reichelt | 1 | Yingjiao regulated5V3A adapter |
| Reichelt | 5 | White5mm LEDs |
| Reichelt | 1 | 74HCT125 buffer |
| Reichelt | 1 | WS2812B RGB ring, SEVEN pixels |
| Roboter-Bausatz | 1 | RBS16464 / HL-52 V1.0 / BESTEP JQC3F-03VDC-C |


## Additional parts by necessity

| Refs | Quantity | Part/value | Category | Purpose/qualification |
| --- | --- | --- | --- | --- |
| QH | 1 | IRLML2502 logic-level N-MOSFET + soldered SOT23 adapter | Mandatory additional | Five E2 LEDs; gate330ohm already owned,100k gate-source needed |
| QR1/QR2/QOE | 3 | onsemi2N3904 TO92 candidate | Mandatory additional | Two relay sinks plus isolated HCT/OE sink; E1/B2/C3 only for matched manufacturer package |
| RBASE1/2/OE | 3 | 2.2k ohm,>=0.25W | Mandatory additional | Each NPN base; reviewed <=5mA relay input sink contract still requires measurement |
| RBE1/2/OE,RGP | 4 | 100k ohm,>=0.25W | Mandatory additional | Three base-emitter biases and one MOSFET gate-source default-OFF bias |
| RPIR1/2 | 2 | 1k ohm,>=0.25W | Mandatory additional | PIR series resistors; not voltage conversion or complete power-off isolation |
| R10K group | 11 | 10k ohm,>=0.25W | Mandatory additional | 2PIR pulldowns+4ULN pulldowns+2limit pullups+HCT A pulldown+DIN pulldown+OE pullup |
| REG1 | 1 | Independent qualified relay regulator,nominal3.0V design target | Mandatory additional; exact part BLOCKED | Obtain accepted RBS module VCC range/current first; no assumed5V or Nano3V3 supply |
| CREG_IN/OUT | Per REG1 | Regulator stability/decoupling capacitors per selected datasheet | Mandatory once exact regulator selected | Exact values/ESR/rating/quantity unresolved; do not invent regulator schematic |
| LED6/LED7 | 2 | Separate rated low-voltage demonstration LED loads | Mandatory additional or borrowed | Not among five owned white LEDs; two spare owned330ohm resistors allocated |
| JPOS2/JGND2 | 2 or equivalent | WAGO221-415 or rated distribution expansion | Mandatory distribution function | Two purchased blocks retained; this four-block layout needs two more; equivalent terminal/perfboard routing allowed |
| F/S/holders | 1main+5branches+1disconnect | DC-rated protection and accessible actuator disconnect | Mandatory protection function | Exact fuse parts/curves/ratings coordinated to wiring,inrush and adapter hiccup remain unresolved; no mains wiring |
| CBYP_M/CBYP_R | 2 | 100nF bypass capacitors | Mandatory unless verified onboard equivalents | Single owned100nF goes to HCT; do not double count populated module bypasses |
| CMOTOR | 1 | 220uF >=10V reservoir candidate | Conditional additional | Select after motor rail transient review; mechanical supply can be noisy |
| RIN1/2 | 0 or2 | 10k input-to-own-relay-rail pullups | Conditional additional | May be needed to establish inactive HIGH; inspect onboard network/loading and qualify thresholds |
| RI2C1/2 | 0 or2 | 4.7k to Nano3V3 | Conditional additional | Only if actual GY302 effective pullups/rise time require them; no5V bus pullups |
| Clamp/isolation | As required | Matched flyback protection / rail-loss isolation solution | Conditional additional | RBS clamp circuitry and HCT power-order remain unresolved; no undocumented diode/power-good guarantee |
| Grove/LVC fallback | Not selected | Seeed103020132 + SN74LVC2T45/adapter/biases | Alternative,NOT OWNED | Do not add to main BOM or require replacement purchase without engineering evidence |


## Owned330-ohm and LED allocation

All five owned white LEDs are LED1..LED5 for E2, each with its own330-ohm resistor. RLED1..5 consume5; RGATE consumes1; RGB data resistor consumes1; RLOAD1/2 consume2 only when two separate relay loads are borrowed/obtained. Nine330-ohm resistors are allocated, one is spare. LED6/7 are NOT owned. No LED is assigned to two features. Switching five LEDs directly from GPIO is prohibited.

## Tools and mechanical materials

Borrow a digital multimeter (none owned), current-limited DC bench supply and oscilloscope/logic analyzer for qualification. Obtain wire stripper/cutter, soldering/inspection access, suitable perfboard/adapters/connectors, insulation/heatshrink/labels and strain relief. Curtain work needs rigid motor and switch mounts, coupler/spool/guides/stops and a secured mechanism that tolerates coil release/backdrive. These are assembly necessities, not additional smart-home features.

## Reconciliation of the previous118-line candidate BOM

The S2A table contained mutually exclusive relayA/B/C, RGB HCT/translator alternatives, alternative supplies, per-reference quantities and development/standalone power arrangements. They must not be summed into one shopping cart. Purchased resistors, capacitors, adapter, seven-pixel ring, switches and five LEDs supersede earlier unconfirmed quantities. Retain the owned relay and HCT branch; move Grove/LVC/custom-relay and alternative adapter/translator entries to alternatives only. Consolidate equal-value resistors and already populated module capacitors. Do not count four motor channel ICs or seven ring bypass capacitors as external purchases when actually on the supplied modules. Tools/mechanics remain separate. The regulator and HCT power-order uncertainties cannot be removed by deleting BOM rows.

This is the selected practical assembly BOM with explicit unresolved regulator/protection specifications. It is not a request to purchase every candidate. See the [connection register](wiring-connections.md) for per-pin routing and known/unresolved portions.
