# Hardware inventory and proposed production circuit - S2B

Ownership below is user-reported, not electrical verification. No purchases, connections or measurements occurred in S2B. The actual board is reported Waveshare ESP32-S3-Nano-M SKU26752 with16 MB flash/8 MB PSRAM; verify revision, R8 marking and SJ1 before any physical work.

|Item|Ownership / acceptance status|
|---|---|
|Nano-M, USB-A/C cable|Reported received; memory/power/native USB untested|
|HC-SR501, KY018, GY302|Reported sensor families received; count two PIRs and identify each pin order/output/regulator/pullups|
|28BYJ48+ULN2003 kit|Reported received; 5V label, winding/phase/COM/clamp/direction unverified|
|BESTEP HL52V1.0/JQC3F-03VDC-C, RBS16464 expected|Received nominal 3 V module; unsupported physical alternative until exact supply/input/reset qualification|
|100nF50V +/-10%, 1000uF16V capacitors|Reported received; quantity, polarity/condition untested|
|Two830contact breadboards, jumper set, barrel adapter, two WAGO221-415, 10m2x0.5mm2 copper|Reported received; adapter/current ratings and terminations unqualified; breadboard/Dupont not for aggregate actuator current|
|15-pixel WS2812B, HCT125N, two NC switches, five white LEDs, 330 ohm parts, regulated 5 V / 3 A source|Ordered/planned; actual receipt/model/revision/quantity not confirmed|
|Seeed 103020132, SN74LVC2T45DCUR+adapter/pigtail|Selected proposed Branch B, not claimed purchased/owned/instructor accepted|
|Two additional relay indicator LEDs/470 ohm resistors|Proposed low-voltage DC loads, separate from five E2 LEDs; not confirmed|
|IRLML2502+SOT23adapter, bias/series parts, fuses/holders, DC disconnect, distribution expansion|Required design parts; availability/qualification pending|
|Multimeter|User owns none; borrow laboratory instrument before physical qualification|

The software has no supported BESTEP activation profile. Branch B uses3.3V controller and5V relay-side translation, HIGH energize/LOW deactivate. GPIO16-signal map and code do not prove wiring. See [missing items](missing-components.md), [safety](electrical-safety.md), [power](power-distribution.md) and [commissioning](hardware-commissioning.md). S2A's detailed candidate BOM remains a design reference; S3 must freeze exact received components, connector/fuse ratings and physical evidence before final KiCad release.
