# Electrical interface and activation restrictions - S2B

All physical activation gates remain false; default commissioning data denies all associated I/O. No connection, port probe, upload, sampling, energization or measurement occurred. Real implemented/compiled drivers do not qualify electrical behavior. Use only low-voltage DC; no mains switching is authorized.

## Controller and power

[Actual Nano schematic](https://files.waveshare.com/wiki/ESP32-S3-Nano/ESP32-S3-Nano-Schematic.pdf) shows VUSB-to VIN through D3 with SJ1 bypass. The delivered revision/jumper needs inspection. [Waveshare](https://docs.waveshare.com/ESP32-S3-Nano) documents VIN 6-21 V; 5 V VIN is not qualified by the buck IC headline. VBUS is USB positive, not a separate protected 5 V input. PC USB powers Nano; separate external 5 V supplies protected load branches, common GND and separate high-current returns. Never join external positive to PC USB/VIN/VBUS/3V3 without an independently qualified isolation architecture. The Nano 3V3 regulator rating is not a spare coil/strip budget. Signals can back-power unpowered modules even with separated positives.

## E2 and sensors

Five white LEDs each have a330ohm1/4W resistor from+5_LED to anode; cathodes share IRLML2502 drain, source GND; GPIO5 via330ohm gate resistor, 100k gate-source pulldown. [Infineon](https://www.infineon.com/assets/row/public/documents/24/49/infineon-irlml2502-datasheet-en.pdf) specifies RDS on at2.5V; threshold alone is not qualification. Candidate KingbrightWP7113QWC/D is not identification of generic ordered LEDs. Typical calculation5V, VF3.3V gives5.15mA each; conservative VF 0,+5%supply/-5%resistor bound 16.75 mA and 87.9 mW each. Actual LED/current/thermal/reset measurements remain pending. No combined five LED GPIO load.

PIR1 and PIR2 are physically independent, nominal 5 V supply/3.3V OUT, each 1k series and 10k input pulldown. Verify both actual modules/pin order/HIGH margin/power orders, warm-up/retrigger. Series 1k is neither a voltage converter nor complete power-off isolation. KY018 uses verified 3.3 V divider and ADC1 GPIO1; measure dark/bright polarity, hysteresis/noise and maximum voltage. Default calibration is false; raw counts are not lux. GY302 must have inspected regulator/VCC/DVI/ADDR/pullups; do not assume all breakouts equal. SDA11/SCL12 pull up only to 3.3 V, 100 kHz; optional 4.7k parts depend on effective onboard pulls. Avoid unpowered injection.

## Relay Branch B

Proposed Seeed 103020132 module uses 5 V and HIGH-active SIGs. [Manufacturer schematic](https://files.seeedstudio.com/wiki/Grove-2-Channel_SPDT_Relay/img/schematic.jpg) documents input pulldown/base driver/fly back. Do not infer direct 3.3 V thresholds: use [SN74LVC2T45DCUR](https://www.ti.com/lit/ds/symlink/sn74lvc2t45.pdf), VCCA 3.3 V, VCCB 5 V, DIR 3.3 V, A1/A2=GPIO21/47, B1/B2=SIG1/2, 100nF each supply and reviewed 10k biases. Its partial power-down/VCC isolation does not qualify every intermediate rail ramp. Use soldered labelled adapter/pigtail. COM contacts feed fused 5 V, NO feeds separate 470-ohm/LED indicators, NC insulated. Loads remain DC only; verify contact minimum-load reliability and actual continuity. GPIO LOW cannot prove a welded contact opened.

The received BESTEP 3 V module is an unsupported conditional alternative. Coil marking does not establish module VCC range, input current/thresholds, fly back or reset behavior. Do not use 5 V or Nano 3V3 supply by inference. A future alternative requires exact module qualification and revised profile/diagram; current code accepts Branch B only.

## RGB/HCT

U2 HCT125N: pin14+5_STRIP, 7GND; 1/OE pulled10k toown5V and sunk by NPN; 2A=GPIO7 with 10k GND; 3Y through330ohm to DIN with 10k DIN-GND. UnusedOE4/10/13HIGH, unusedA5/9/12GND, unusedY6/8/11open.100nF14-7 close to IC; 1000uF16V correctly polarized at strip entry. GPIO38 through2.2k base, 100k B-E, emitter GND, collector/OE; controller LOW disables, HIGH enables. Never connect5V OE pullup directly to ESP32. [TI HCT datasheet](https://www.ti.com/lit/ds/symlink/sn74hct125.pdf) supplies TTL translation limits, not a blanket unpowered-input guarantee.

Only WS2812B-V6 V1.5 profile is implemented: GRB/MSB, revision-specific pulses and>280 us latch. The [current Worldsemi URL](https://www.world-semi.com/downloads/datasheets/en/ws2812b-v6-1.0.pdf) differs from older revisions; actual strip identity is unknown. A0.9A planning reserve is not measured current. HCT rail-loss/back-power behavior remains an explicit activation blocker. Initial all-zero frame, OE Hi-Z or successful transmission is not proof pixels are dark; latched state may persist. Qualify actual rails/reset/waveforms/power orders or separately approve a hardware isolation/interlock redesign.

## M6

NC switches: COM GND, NC GPIO13/14 with 10k to 3.3 V, NO unused. Raw HIGH inhibits the relevant direction immediately when sampled; debounce does not delay logical inhibition. Open wires can mimic endpoint; short GND/welded NC hides it. Verify mapping, continuity, actuation/noise, unplug behavior and mechanical overtravel before wiring Verified. This is not continuously supervised or certified safety wiring.

ULN2003 inputs8/9/10/17 each10k pulldown; driver emitter8GND, COM9+5_MOTOR for clamp return; actual module traces/IC/LED network must be inspected. [TI](https://www.ti.com/lit/ds/symlink/uln2003a.pdf) input/thermal conditions are the reference, not a clone-board guarantee. Confirm motor 5 V label and common-positive winding/phase map; wire colors do not establish direction. Reference 50 ohm+/-7% is not a received motor measurement. Supply current/drop/torque/clamp/temperature and release backdrive require tests. Local 220 uF>=10V plus100nF are candidates. No coil current through Nano breadboard/jumpers.

Application flash/motion/RGB leases prevent known concurrent application writes and movement starts; CPU separation and host tests do not establish physical STOP/cache latency. Wire/RMT workers isolate blocking calls, not all MCU-wide flash stalls. Accessible DC actuator disconnect and secured mechanics remain necessary. [Commissioning](hardware-commissioning.md) lists future acceptance; no physical approval is granted here.
