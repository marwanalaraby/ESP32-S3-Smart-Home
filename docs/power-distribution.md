# Proposed power distribution - S2B

This is an unmeasured design, not wiring approval. Retain separated PC USB-positive development power for Nano and an independent regulated 5 V / 3 A load source with common ground. Do not connect external positive to Nano VIN/VBUS/3V3. Actual SJ1/USB reverse path, signal back-power and connector ratings require qualification. Standalone later uses one approved 5 V source through Nano USB cable plus fused branches, no PC-positive source. VIN 5 V is not selected.

PS1 -> polarity-verified barrel -> main DC fuse -> accessible DC disconnect ->5 V distribution. Branches: strip/HCT, motor/ULN, relay/translator, PIRs, LEDs/contact loads; standalone-only separate USB feed. Ground star has separate heavy load returns and low-current Nano/sensor reference; no aggregate load current on breadboards/Dupont. Four WAGO221-415 blocks total (two received, two proposed) provide separate linked positive/ground rails; every port on one block is common. Label/strain-relieve all connectors and use short qualified0.5mm2 copper branches.

|Simultaneous 5 V-equivalent load|Reserve A|
|---|---:|
|15-pixel strip|0.900|
|Legal two-coil motor phases|0.250|
|Branch B relay plus overhead|0.220|
|Five E2 LEDs, conservative resistor bound|0.085|
|Two relay indicators|0.025|
|Sensors|0.050|
|Interface logic|0.020|
|Nano standalone input allowance|0.500|
|Subtotal|2.050|
|Subtotal plus 25% reserve|2.563|

These are engineering reserves, not manufacturer maxima or measured consumption. A 3 A adapter has only~0.437A remaining under this model; inrush, clone tolerances, ripple, wire/contact loss and thermal derating can consume it. Development load rail excludes Nano 0.5 A but PC port capacity must separately qualify. Existing relay A alternative uses3V0.3A/(5V*0.8)=0.225A input allowance instead of0.220A; do not add both alternatives. It is not supported by production qualification.

1000uF at5V stores5mC/12.5mJ; peak inrush depends on ESR/adapter/current limit, not steady 3 A rating. With rho0.0175 ohm mm2/m, 0.5mm2 copper pair R=0.07*one-way metres; 0.5m at3A drops0.105V and dissipates0.315W before connectors. Do not use the full 10 m wire as a 3 A extension. Measure far-end rail/ripple/heat under simultaneous loads.

Candidate fuse review targets: main<=3A, strip1.25A, motor0.5A, relay0.5A, PIRsensor0.1A, LED0.25A; standaloneUSB0.75A. Exact parts/curves/holders, DC interrupt ratings, inrushI2t/ambient derating and weakest connector/wire coordination remain unselected. Current-limited sources may not clear a fuse promptly. Use a documented DC disconnect/holders, not loose fuse leads. Received generic barrel current rating is unknown.

Local caps: HCT100nF, strip1000uF16V, motor220uF>=10V plus100nF, relay100nF with conditional100uF reservoir, translator100nF each supply; inspect actual sensor/per-pixel bypass. Exact assembly/caps/rails and fuse approvals belong to S3 before final KiCad. [Electrical safety](electrical-safety.md) and[commissioning](hardware-commissioning.md) retain physical blockers.
