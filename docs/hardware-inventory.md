# Hardware inventory - Round 7A

Status is based on the user's received-component/photo report, not our bench inspection. **Nothing is electrically tested.** Do not silently convert ordered/unconfirmed parts into received parts. The separate-PIR TA condition remains mandatory.

## Reported received

| Quantity | Component / identification | Remaining verification |
| --- | --- | --- |
| 1 | Waveshare ESP32-S3-Nano-M, SKU 26752, soldered headers, USB-C | PCB revision, damage/soldering; actual16 MB/8 MB capacities and power paths |
| 1 | BESTEP HL-52 V1.0, two JQC3F-03VDC-C relay cans; VCC/IN1/IN2/GND; expected RBS16464 | Coil label denotes nominal 3 V; module supply tolerance/input circuit/current/reset behavior remain unknown |
| 2 reported; count pending | HC-SR501 PIR sensor type | Physically count two independent units; read each pin order/regulator/output level/retrigger settings |
| 1 | KY-018 LDR module | Divider/pin order/3.3 V operation/polarity/calibration |
| 1 | GY-302 BH1750 breakout | Regulator, sensor/DVI voltage, address strap and pull-up rail |
| 1 kit | 28BYJ-48 motor plus ULN2003 board | Motor voltage label/winding resistance; IC/diodes/COM/connector order and input circuitry |
| 1 | 100 nF ceramic,50 V,+/-10% | Identify marking; reserve for HCT local bypass |
| 1 | 1000 uF electrolytic,16 V | Polarity/condition; reserve for strip supply entry |
| 1 | Female barrel adapter,5.5x2.1 mm | Center polarity, contact type/current rating and strain relief |
| 2 | WAGO221-415 five-way connectors | Authenticity, conductor preparation and expansion needs |
| 10 m | Red/black copper cable,2x0.5 mm2 | Actual conductor/insulation; use short branch lengths |
| 2 | 830-contact breadboards | Rail breaks, contact integrity; signal/light-current use only |
| 1 set | BerryBase DUPK-SET-10 jumper wires | Contact genders, retention and available lengths |
| 1 | USB-A to USB-C2.0 cable | Data capability/condition; not a power-isolation cable |

## Planned, not physically confirmed

| Planned quantity | Component | Consequence if unavailable |
| --- | --- | --- |
| 1 strip,15 pixels | WS2812B5 V | No RGB feature commissioning; exact LED revision/current remains unknown |
| 1 | SN74HCT125N | No reviewed3.3-to-5 V data buffer; replacement analysis is documentary only |
| 2 | Mechanical limit switches with usable COM/NC contacts | No credible M6 endpoint commissioning or motor/homing test |
| 5 | White LEDs | No five-light hallway assembly; one LED suffices for initial E2 bench stage |
| At least7 for selected full design | 330 ohm resistors | Five LED branches, strip data, MOSFET gate series; initial one-LED stage needs one |
| See consolidated list | Pull-up/down and interface resistors | Reset/OFF and NC input behavior not established |
| 1 | Regulated5 V3 A adapter | No external actuator power; output/polarity/protection still require measurements after receipt |

## Not currently owned / additional design items

The user reports **no multimeter**. Relay3 V regulation, reviewed relay/LED interface devices, branch protection, distribution expansion, local motor decoupling and a physical actuator-supply disconnect are not established by the inventory. See [missing components](missing-components.md) for conditional quantities/specifications rather than buying duplicates. No purchase was made or authorized here.

Photograph both sides of the actual Nano and modules, capacitor polarity/ratings, resistor markings, motor label and switch terminals. Include a clear overview showing two PIR units separately. These records establish identification only; the commissioning record must separately contain measured values and test results.
