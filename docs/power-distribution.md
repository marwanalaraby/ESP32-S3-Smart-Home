# Actual-component power proposal - S2C

No hardware was connected or measured. Nano is powered by the laptop USB data cable during development; the Yingjiao5V3A supply powers protected actuator/sensor branches. Common ground is required, with separate heavy load returns. Never join external positive to laptopUSB-positive, NanoVIN/VBUS/3V3, and never connect5V to NanoVIN. Standalone USB power is a mutually exclusive later arrangement, not a simultaneous second positive source. Inspect actual SJ1/reverse paths.

If the adapter label matches YS16V-0503000, the manufacturer sheet specifies5V3A/15W,5.5x2.1mm centerpositive and temperature derating. This is a plausible listing match, not actual label/polarity verification. Inspect and measure before use; do not open or modify mains equipment.

| Simultaneous5V-equivalent load | Planning reserve A |
| --- | ---: |
| Seven-pixel ring,7x60mA traditional allowance |0.420|
| Two-coil motor phases |0.250|
| Independent relay supply/module allowance |0.350|
| Five E2 LEDs/resistor bound |0.085|
| Two additional relay LED loads,not owned |0.035|
| Sensors |0.050|
| Interface logic |0.020|
| Nano standalone input allowance |0.500|
| Subtotal |1.710|
| Subtotal plus25% reserve |2.138|

These are engineering reserves, not manufacturer maximums or measured currents. The relay0.350A5V-input allowance is provisional; module VCC/current and regulator topology/efficiency remain unknown. It is not permission to power the module at 5V. A matching Soldered ring listing says18mA per LED (126mA for7), without establishing received-chip revision or worst-case measured white current. The420mA reserve deliberately uses the traditional60mA comparison. The3A supply has nominal planning headroom, not demonstrated adequacy; measure inrush, ripple, drop, thermal behavior and simultaneous loads.

PS1 barrel -> DC main protection -> accessible actuator disconnect -> separate protected ring, motor, LED, relay-regulator and sensor branches. Four WAGO221-415 blocks are proposed (two owned, two additional or equivalent rated expansion); all five terminals in one block are electrically common. Keep +5V and GND on different blocks. Route motor/ring/relay/E2 returns separately from Nano/sensor signal returns. Breadboard/Dupont carry low-current signals, not aggregate actuator supply.

REG1 is a separate nominal3.0V design target for the owned RBS relay. Exact output limits, current, part and stability capacitors remain blocked on module supply acceptance. Candidate capability>=0.5A is a planning requirement pending measured two-channel demand; neither5V nor Nano3V3 is an accepted shortcut.

Owned1000uF/16V goes to ring entry; owned100nF/50V goes directly across HCT14/7. Motor bypass/reservoir and relay/regulator capacitors are additional unless verified onboard. The Soldered board BOM lists seven 100nF and a100-ohm resistor internally, but actual board identity must be checked before counting them.

At5V,1000uF stores5mC/12.5mJ; inrush is not limited by steady3A rating. For0.5mm2 copper, approximate loop resistance is0.07ohm per one-way metre; a0.5m pair at 3A drops0.105V and dissipates0.315W before connectors. Do not use the full10m cable as a3A extension.

Fuse DC ratings, curves/holders, I2t/inrush and weakest-wire coordination remain unresolved. Main protection cannot exceed the qualified wiring/source limit; candidate branch targets require actual current/inrush evidence. Adapter hiccup can prevent prompt fuse clearing, so include an accessible physical disconnect. HCT data/OE rail-loss/back-power behavior remains blocked even with separated positives. No GPIO/OE state proves physical darkness.

References: [adapter sheet](https://cdn-reichelt.de/documents/datenblatt/D400/YS16V-XXX_DB-EN.pdf), [ring listing](https://www.reichelt.de/de/de/shop/produkt/entwicklerboards_-_led-ring_rgb_7_leds_ws2812-376769), [Nano schematic](https://files.waveshare.com/wiki/ESP32-S3-Nano/ESP32-S3-Nano-Schematic.pdf), [BOM](bom.md), [register](wiring-connections.md).
