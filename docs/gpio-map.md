# GPIO allocation - Waveshare ESP32-S3-Nano-M

**Software-definitive allocation for the documented Nano-M; every physical connection remains unverified.** This supersedes the Dev Kit map from Rounds2-6. All seven hardware gates remain false. Printed header labels are for the manufacturer's top view with USB at the top; they are not physical position numbers and not stock Arduino-numbering indices.

Source: [Waveshare schematic JP1/JP2](https://files.waveshare.com/wiki/ESP32-S3-Nano/ESP32-S3-Nano-Schematic.pdf), [manufacturer pinout](https://docs.waveshare.com/assets/images/ESP32-S3-Nano-details-inter-1-c806cf5e83bb5f6f6f71fc5bad2239c7.webp), [Espressif pin/reset specifications](https://documentation.espressif.com/esp32_s3_datasheet_en.pdf). The user's reported SKU 26752/ESP32-S3R8 must still be physically checked. GPIO47 is 3.3 V on this R8 design, not an assumed1.8 V R8V replacement.

## Required signal table

Every Arduino GPIO/ADC/Wire argument below is the native number in `board_pins::symbol`. The custom variant aliases Dx/Ax to those numbers; **bare5 means GPIO5/D2, not printed D5/GPIO8**. Never enable the stock pin remapper.

| Symbol | Native GPIO | Feature / signal | Printed Nano header | Arduino API argument | Direction | Voltage domain | Reset behavior | Required bias / protection | Physically verified |
| --- | ---: | --- | --- | --- | --- | --- | --- | --- | --- |
| `kE2Pir` | 4 | E2 PIR | `A3` | Native GPIO4 | Input |3.3 V logic|R1|10k to GND; proposed1k series; verify PIR OUT|No|
| `kE2Led` | 5 | E2 hallway light | `D2` | Native GPIO5 | Output |3.3 V logic|R1|330R per LED; default-low external driver for five LEDs|No|
| `kM2Pir` | 6 | M2 independent PIR | `D3` | Native GPIO6 | Input |3.3 V logic|R1|Separate physical sensor; 10k to GND; proposed1k series|No|
| `kM2Ldr` | 1 | M2 LDR / ADC1_CH0 | `A0` | Native GPIO1 | Analog input |3.3 V logic|R1|Verified3.3 V divider; no5 V signal; calibrate polarity|No|
| `kM2Relay1` | 21 | M2 relay1 interface | `D10` | Native GPIO21 | Output |3.3 V logic|R2|Owned RBS16464 via qualified NPN; GPIO HIGH -> moduleLOW|No|
| `kM2Relay2` | 47 | M2 relay2 interface | `D12` | Native GPIO47 | Output |3.3 V logic|R2|Same owned-relay NPN interface; verify actual R8 domain|No|
| `kM2StripData` | 7 | M2 strip data | `D4` | Native GPIO7 | Output |3.3 V logic|R1|HCT A pulldown; 5 V HCT Y via330R to DIN; reviewed OE/sequence|No|
| `kM2StripEnable` | 38 | M2 isolated RGB OE | `D11` | Native GPIO38 | Output |3.3V base, 5V OE isolated|R2|2.2k base, 100k B-E, 10k OE-to5V; LOW disables buffer|No|
| `kM6Sda` | 11 | M6 BH1750 SDA | `A4` | Native GPIO11 | Bidirectional open-drain |3.3 V logic|R1|Verified pullup to3.3 V; inspect GY-302 regulator/DVI|No|
| `kM6Scl` | 12 | M6 BH1750 SCL | `A5` | Native GPIO12 | Open-drain clock |3.3 V logic|R1|Verified pullup to3.3 V; 100 k Hz reviewed bus|No|
| `kM6MotorIn1` | 8 | M6 ULN2003 IN1 | `D5` | Native GPIO8 | Output |3.3 V logic|R1|10k pulldown at driver; external motor supply; clamp COM|No|
| `kM6MotorIn2` | 9 | M6 ULN2003 IN2 | `D6` | Native GPIO9 | Output |3.3 V logic|R1|10k pulldown; never direct coil drive|No|
| `kM6MotorIn3` | 10 | M6 ULN2003 IN3 | `D7` | Native GPIO10 | Output |3.3 V logic|R1|10k pulldown; phase order must be measured|No|
| `kM6MotorIn4` | 17 | M6 ULN2003 IN4 | `D8` | Native GPIO17 | Output |3.3 V logic|R1|10k pulldown; reviewed coherent phase/inhibit behavior|No|
| `kM6LimitOpen` | 13 | M6 OPEN NC limit | `A6` | Native GPIO13 | Input |3.3 V logic|R1|External10k to3.3 V; COM to GND; NC sense|No|
| `kM6LimitClosed` | 14 | M6 CLOSED NC limit | `A7` | Native GPIO14 | Input |3.3 V logic|R1|External10k to3.3 V; COM to GND; NC sense|No|

**R1:** documented typical LOW startup glitch on these GPIO s; reset/pulls/boot sequencing are not qualified electrically. Firmware leaves pins untouched while inhibited. **R2:** not in that listed glitch group, but reset-OFF is still unverified. External default-off interfaces and real reset/brownout/power-sequence waveform tests are mandatory before actuator approval. Internal pulls and later software latch levels are not a pre-firmware guarantee.

The relay table uses the owned RBS16464 through external NPN sinks and an independent qualified relay supply. GPIO HIGH requests module input LOW; supply/input/clamp/reset acceptance remains blocked. Direct-low GPIO is a separate conditional profile. Unowned Grove/LVC is fallback only. RGB is the actual seven-pixel ring; data uses HCT and GPIO38 controls its isolated OE. Silicon revision and HCT power order remain unqualified. All gates and default profiles deny activation. See the [corrected pin/net register](wiring-connections.md).

## Changes from Round6

E2 and M2's seven native assignments remain4/5/6/1/21/47/7. M6 SDA/SCL moves8/9 ->11/12 (printed A4/A5). Motor IN1..4 moves10/11/12/13 ->8/9/10/17 (D5..D8). OPEN/CLOSED moves14/17 ->13/14 (A6/A7). Do not reuse the old M6 wiring diagram or connect an old harness without tracing every signal.

Two physically independent PIRs remain mandatory: E2 A3/GPIO4 and M2 D3/GPIO6, each with its own sensor/state path. The received PIR count still needs confirmation. All16 assignments are unique; LDR is ADC1_CH0. `nano_pinout.h` centralizes header aliases; `board_profile.h`/`gpio_config.h` enforce policy and native-number constraints. The validator checks source, labels and documentation, not electrical continuity.

## Preserved / unused resources

| Resource | Current treatment |
| --- | --- |
|GPIO19/20|Native USB D-/D+; never repurpose|
|GPIO26..37|Flash/PSRAM/internal memory resources; no peripheral wiring|
|GPIO0/3/45/46|Boot straps; 0/45/46 also onboard RGB; A2/GPIO3 and B0/B1 excluded|
|GPIO48/D13|Buffered onboard SCK LED; no project signal|
|GPIO43/44, D1/D0|UART0 retained for possible future diagnostics; not CH343 on Nano|
|GPIO15/16|Crystal resources, no ordinary Nano side-header assignment|
|GPIO39..42|Bottom JTAG resources, not treated as ordinary side headers|
|GPIO18/D9|Unallocated; avoided HIGH-glitch pin|
|GPIO2/A1|Unallocated spare ADC1-capable input, subject to future review|
|GPIO38/D11|Assigned to NPN-isolated RGB OE; no SPI use; gate false|

GPIO38 was an onboard RGB pin on the former Dev Kit, not this Nano. S2B allocates it explicitly as signal 16 and updates firmware/checkers/diagnostics. The legacy build is compile-only and cannot activate this Nano harness.

## Wiring and validation boundary

E2 uses five individually 330-ohm-limited white LED branches through an IRLML2502 MOSFET candidate; GPIO5/D2 is active HIGH gate control and PIR uses GPIO4/A3. Actual parts remain unqualified. Never apply 5 V to a GPIO. All other circuit details, NC limitations, protection and power sequencing are in [electrical review](electrical-safety.md) and [commissioning](hardware-commissioning.md). This table is not the final Fritzing/KiCad wiring deliverable or a permission to energize.

```powershell
python tools/check_gpio_map.py
python tools/check_board_config.py
```
