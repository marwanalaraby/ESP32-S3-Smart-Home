# Provisional GPIO map - Round 2

Allocation reviewed December 13 and preserved through Round 4 on December 14, 2026. **None of these assignments has been physically verified.** This is a simultaneous allocation for the 15 E2/M2/M6 signals on the documented Waveshare N8R8 carrier, subject to confirming the delivered board/revision. Numbers mean **GPIO**, not header position. `include/gpio_config.h` is the code authority; `python tools/check_gpio_map.py` compares this table to it.

The published carrier exposes the selected signals and uses GPIO38 for its onboard RGB LED. GPIO47 is in the 3.3 V domain for the documented N8R8 variant. [Waveshare overview](https://docs.waveshare.com/ESP32-S3-DEV-KIT-N8R8), [carrier schematic](https://files.waveshare.com/wiki/ESP32-S3-DEV-KIT-N8R8/ESP32-S3-DEV-KIT-N8R8-schematic.pdf)

## Reset notation

R1: the SoC datasheet lists a typical brief LOW power-up glitch for GPIO1-17. This can occur before application code. R2: GPIO21/47 are absent from that glitch table; this is **not** a guarantee of an inactive relay at reset. Neither label promises a safe state during all reset/power sequences. A firmware output latch is only applied after startup. [Espressif SoC datasheet, pin/reset tables](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf)

The table's pulls are **proposed electrical design**, not installed or tested behavior. E2 I/O, M2 sensor reads and M6 BH1750/limit acquisition are behind separate false enable flags. M2 relay/strip and M6 motor backends remain inhibited. Default firmware initializes no feature GPIO or I2C bus. Conditional M2 sensor code uses only GPIO6/1; conditional M6 bus/limit code uses GPIO8/9/14/17. Relay21/47, strip7 and motor10..13 have no electrical output implementation. See [M6 implementation](m6-implementation.md) for raw inhibition, debounced evidence and NC wiring limitations.

## Allocation

| Symbol | GPIO | Component / direction | Signal voltage and component supply | Boot/reset and intended active state | Pull requirement / conflicts | Physically verified |
| --- | ---: | --- | --- | --- | --- | --- |
| `kE2Pir` | 4 | E2 HC-SR501 OUT -> input | Expected 0/3.3 V output; PIR nominal 5 V supply, measure first | R1; internal pulldown when enabled; HIGH accepted after warm-up | `INPUT_PULLDOWN`; optional external pulldown if needed; digital-only use of ADC-capable pin | No |
| `kE2Led` | 5 | Output -> one white LED/resistor | 3.3 V GPIO, source a few mA only | R1; preload LOW then OUTPUT; HIGH=ON | LED cathode to ground defines load; optional weak external pulldown; do not attach five LEDs directly | No |
| `kM2Pir` | 6 | Separate M2 HC-SR501 OUT -> input | Expected 0/3.3 V; nominal 5 V PIR supply, measure first | R1; no firmware initialization yet | Future pulldown; separate sensor, wiring and state from E2 | No |
| `kM2Ldr` | 1 | KY-018 S -> analog input | Supply divider from 3.3 V only; signal within GPIO domain | R1; no initialization | ADC1_CH0, preserve analog input; no digital pull; near-rail saturation/calibration pending | No |
| `kM2Relay1` | 21 | Output -> reviewed interface -> relay CH1 IN | GPIO 3.3 V; module input/power still unknown | R2; module is described active-LOW, actual interface polarity/default-OFF pending | Verified external OFF bias/isolation required; no assumed direct pull-up connection | No |
| `kM2Relay2` | 47 | Output -> reviewed interface -> relay CH2 IN | GPIO 3.3 V on assumed N8R8; module rails unknown | R2; no initialization; default-OFF pending | Same relay blocker; do not apply N8R8 plan to an unidentified 1.8 V variant | No |
| `kM2StripData` | 7 | Output -> HCT125 -> WS2812B DIN | 3.3 V before buffer, 5 V after; strip/buffer 5 V | R1; output not initialized | Defined data/OE bias; buffer disabled by reviewed default circuit; 330 ohm series at strip data | No |
| `kM6Sda` | 8 | BH1750 SDA, bidirectional open-drain | 3.3 V bus; breakout supply/pull-up circuit verify | R1; no I2C initialization | Pull-up to 3.3 V only, nominal 4.7k if not already suitable; no duplicate excessive pull-ups | No |
| `kM6Scl` | 9 | BH1750 SCL, open-drain bus clock | 3.3 V bus; breakout rails verify | R1; no I2C initialization | Same bus pull-up rule; no other feature uses bus pins | No |
| `kM6MotorIn1` | 10 | Output -> ULN2003 IN1 | 3.3 V logic subject to actual driver check; motor 5 V | R1; no initialization; future LOW=coil OFF | Proposed weak external pulldown at driver input; board's own resistors verify | No |
| `kM6MotorIn2` | 11 | Output -> ULN2003 IN2 | 3.3 V logic; separate 5 V motor rail | R1; no initialization | Same driver/pulldown review; alternative SPI function unused | No |
| `kM6MotorIn3` | 12 | Output -> ULN2003 IN3 | 3.3 V logic; separate 5 V motor rail | R1; no initialization | Same driver/pulldown review; alternative SPI function unused | No |
| `kM6MotorIn4` | 13 | Output -> ULN2003 IN4 | 3.3 V logic; separate 5 V motor rail | R1; no initialization | Same driver/pulldown review; sequence/connector order unverified | No |
| `kM6LimitOpen` | 14 | OPEN endpoint switch -> input | 3.3 V pull-up, contact to ground | R1; no initialization; proposed HIGH=endstop/open circuit | Proposed NC contact, external 10k pull-up plus future internal pull-up; switch type verify | No |
| `kM6LimitClosed` | 17 | CLOSED endpoint switch -> input | 3.3 V pull-up, contact to ground | R1; no initialization; proposed HIGH=endstop/open circuit | Same NC/10k plan; no optional 32k crystal pin used | No |

Two physical PIRs are mandatory: E2 uses GPIO4, M2 GPIO6. Static assertions reject duplicate or reserved GPIOs, assert distinct PIR pins and keep the LDR on ADC1. The source/doc validator checks all 15 symbols, not just the two PIRs.

## Preserved resources

GPIO26-37 stay unavailable to feature wiring because of the module memory bus/R8 PSRAM. GPIO19/20 remain USB; GPIO43/44 remain UART0 diagnostics; GPIO0/3/45/46 are excluded boot straps. GPIO38 remains onboard RGB, GPIO39-42 remain available for JTAG, and GPIO15/16 are left free for possible 32k-clock use. GPIO18 is unused. ADC2 is not needed for the LDR, supporting later Wi-Fi integration without changing this assignment. [Module pinout and memory variants](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf)

Unused alternate peripheral functions on the assigned pins are not simultaneous allocations. Future SPI, UART or additional peripherals must revisit this map; do not silently reuse a signal. Relay21/47 selection reduces exposure to the documented LOW-glitch group but does not replace a tested hardware interlock/default-OFF interface.

## E2 wiring reference - conditional, not a tested circuit

```text
Verified carrier GPIO4 <--- HC-SR501 OUT (measure HIGH/LOW before connecting)
PIR VCC <--- reviewed 5 V sensor rail
PIR GND --- controller/sensor reference ground

Verified carrier GPIO5 --- 330 ohm --- white LED anode
                                      white LED cathode --- GND
```

This reference covers **one** white LED on 3.3 V GPIO power. Its polarity, forward voltage/current and resistor tolerance must be checked. Never connect 5 V to GPIO4/5. A five-LED hallway circuit needs individual resistors and a reviewed transistor/driver/power path. Cable pin order must be read from actual sensor/board markings, not assumed from the drawing.

`include/e2_config.h` keeps `kHardwareIoEnabled=false` pending carrier confirmation and wiring review. It defaults to 10 seconds inactivity and a 60-second non-blocking warm-up; these are engineering choices. See [electrical review](electrical-safety.md) for missing components, reset behavior and power blockers, and [E2 tests](e2-testing.md) for software-only evidence. This plan supports a future Fritzing/KiCad diagram and is not that final deliverable.
