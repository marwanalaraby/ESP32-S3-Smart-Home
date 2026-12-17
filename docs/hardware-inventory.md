# Actual purchased inventory - S2C

The user confirms the following purchased inventory. Purchased does not mean physically inspected, electrically qualified or demonstrated. No purchases or hardware operations occurred.

| ID | Supplier | Quantity | Purchased component |
| --- | --- | --- | --- |
| B01 | BerryBase | 1 | Waveshare ESP32-S3-Nano-M SKU26752 |
| B02 | BerryBase | 2 | HC-SR501 PIR |
| B03 | BerryBase | 1 | KY-018 LDR module |
| B04 | BerryBase | 1 kit | 28BYJ-48 + ULN2003 kit |
| B05 | BerryBase | 2 | Breadboards |
| B06 | BerryBase | 1 set | 10cm Dupont jumpers |
| B07 | BerryBase | 1 | 1000uF electrolytic 16V |
| B08 | BerryBase | 1 | 100nF ceramic 50V |
| B09 | BerryBase | 1 | GY-302 BH1750 |
| B10 | BerryBase | 2 | WAGO221-415 |
| B11 | BerryBase | 10m | Red/black speaker cable 2x0.5mm2 |
| B12 | BerryBase | 1 | USB-A to USB-C cable |
| B13 | BerryBase | 1 | 5.5x2.1mm DC barrel connector |
| R01 | Reichelt | 2 | CamdenBoss CSM40510F |
| R02 | Reichelt | 10 | YAGEO METALL330 / MF0207FTE52-330R |
| R03 | Reichelt | 1 | Yingjiao regulated5V3A adapter |
| R04 | Reichelt | 5 | White5mm LEDs |
| R05 | Reichelt | 1 | 74HCT125 buffer |
| R06 | Reichelt | 1 | WS2812B RGB ring, SEVEN pixels |
| RB01 | Roboter-Bausatz | 1 | RBS16464 / HL-52 V1.0 / BESTEP JQC3F-03VDC-C |


The main relay is the owned RBS16464 with a conditional external NPN interface and independent qualified nominal3V supply. Seeed103020132/LVC2T45 is an unowned fallback only. The RGB component is a seven-pixel ring; Soldered333055 is a plausible listing match, but received PCB/chip revision remains unidentified. TI SN74HCT125N and Yingjiao YS16V-0503000 are listing matches requiring actual label confirmation.

All five white LEDs are allocated once to E2. Two relay demonstration loads must be separately borrowed/obtained; none are silently counted as owned. Ten330-ohm resistors cover five E2 branches, one MOSFET gate, one RGB data link and two future relay indicators (nine total, one spare). No IRLML2502,2N3904, relay regulator, Seeed replacement or LVC translator is claimed owned. The user owns no multimeter.

See [compatibility](actual-component-compatibility.md), [practical BOM](bom.md), [connection register](wiring-connections.md), [power](power-distribution.md) and [commissioning](hardware-commissioning.md).
