# Hardware and board configuration

Updated Round 4, 2026-12-14; board configuration preserved from Round 1 and provisional allocation from Round 2. This document records source-backed configuration and engineering decisions. No board, sensor, actuator, power supply, circuit, or wiring has been physically validated. A successful build establishes compiler compatibility only. Round 4 adds M6 control, input qualification, BH1750 protocol and logical motor planning; it does not approve physical outputs, I2C activity or homing. See the [complete provisional GPIO map](gpio-map.md) and [electrical review](electrical-safety.md) for current allocation and pending checks.

## Controller identification and memory

The ordered controller is described as a Waveshare development board with an ESP32-S3-WROOM-1-N8R8 module and soldered headers. The working carrier-board assumption is Waveshare ESP32-S3-DEV-KIT-N8R8-M, or the corresponding N8R8 carrier with headers fitted. The exact SKU and PCB revision have not been inspected. Confirm the module marking, carrier silkscreen, connector layout, and schematic revision before assigning pins or uploading.

Waveshare documents the N8R8 carrier as DevKitC-1 pin compatible, with 8 MB Quad-SPI flash and 8 MB PSRAM. Espressif identifies the N8R8 module's PSRAM as Octal SPI and specifies 80 MHz as the default maximum flash frequency. These are expected component specifications, not memory detected on the team's board. Sources: [Waveshare overview and variant table](https://docs.waveshare.com/ESP32-S3-DEV-KIT-N8R8), [Espressif module datasheet, Table 1-1 and notes](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf).

## PlatformIO choices

The authoritative project settings are in `platformio.ini`.

| Setting | Configured value | Reason |
| --- | --- | --- |
| Platform | `espressif32 @ 6.13.0` | Pin the official platform release used for this foundation. |
| Framework | `arduino` | This platform release supplies Arduino-ESP32 2.0.17, based on ESP-IDF 4.4.7. |
| Board | `esp32-s3-devkitc-1` | Compatible ESP32-S3 base manifest; carrier differences are documented below. |
| CPU | Manifest default, 240 MHz | ESP32-S3 target, inherited from the pinned board definition. |
| Flash mode / clock | `qio` / `80000000L` | Quad-SPI flash at 80 MHz. Do not select OPI flash for N8R8. |
| Flash capacity | `board_upload.flash_size = 8MB` | Match the expected module capacity. |
| Partitions | `default_8MB.csv` | Framework-provided 8 MB layout; no custom partition table needed yet. |
| Arduino memory type | `qio_opi` | Quad-SPI flash plus Octal-SPI PSRAM SDK configuration. |
| PSRAM enable | `-DBOARD_HAS_PSRAM` | Enable framework PSRAM initialization support. |
| Serial | `115200`, `ARDUINO_USB_CDC_ON_BOOT=0` | Arduino `Serial` uses UART0, routed through the assumed carrier's CH343. |
| Upload | `esptool`, 115200 baud | Conservative initial transfer rate; no physical upload is part of Rounds 1-4. |
| Upload / monitor port | Unspecified | Determine actual CH343 COM port from the connected board. |

The generic PlatformIO manifest describes an N8 board **without PSRAM**. Its label does not describe the ordered N8R8 module. The explicit `qio_opi` and `BOARD_HAS_PSRAM` overrides are therefore necessary. The internal RAM figure shown in a build summary is not the external PSRAM capacity. Capacity is fixed by the module, not by a numeric PSRAM allocation setting. The firmware's eventual runtime diagnostics must be checked for an expected 8,388,608 bytes of flash and PSRAM; initialization failures or different capacities require investigation before feature integration. Sources: [pinned platform release](https://github.com/platformio/platform-espressif32/releases/tag/v6.13.0), [pinned board manifest](https://raw.githubusercontent.com/platformio/platform-espressif32/v6.13.0/boards/esp32-s3-devkitc-1.json), [Arduino 2.0.17 board memory options](https://raw.githubusercontent.com/espressif/arduino-esp32/2.0.17/boards.txt), [Arduino ESP32-S3 PlatformIO SDK selection](https://raw.githubusercontent.com/espressif/arduino-esp32/2.0.17/tools/platformio-build-esp32s3.py).

The standard partition table reserves application/update slots and a filesystem region. Selecting that table does not implement OTA updates, mount a filesystem, or start a network service.

## USB, serial, and upload assumptions

The documented Waveshare carrier uses a CH334 hub to expose native ESP32-S3 USB and a CH343 USB-to-UART bridge from one USB-C connection. Native USB uses GPIO19/20; UART0 uses GPIO43/44. Identify the UART device by its CH343 name in Windows before setting a COM port. Native USB is an alternative requiring an explicit serial configuration change; with USB CDC enabled, `Serial` instead refers to native USB. Source: [Waveshare Arduino connection instructions](https://docs.waveshare.com/ESP32-S3-DEV-KIT-N8R8/Arduino).

No driver installation is assumed necessary without a connected-device check. Driver requirements, USB enumeration, reset/boot behavior, serial output, and transfer reliability remain untested. Do not run an upload target during Round 4, even if a serial device appears. A later hardware session must first review board identity and disconnect actuators.

## Pins and wiring status

There is **no validated wiring diagram or final physical pinout**. Round 2 provisionally assigns all 15 signals in `include/gpio_config.h`; E2/M2/M6 hardware gates remain false pending carrier/wiring verification. Relay, motor, strip, I2C, limit-switch and built-in LED GPIOs remain physically disabled. The Round 3 M2 and Round 4 M6 logic do not approve output enablement. This replaces Round 1's unassigned peripheral map without changing memory/serial configuration or the existing 15 assignments.

| Pins / resource | Reservation or restriction for later design |
| --- | --- |
| GPIO35, GPIO36, GPIO37 | R8 Octal PSRAM connections; unavailable for peripherals. Waveshare marks the carrier positions NC. |
| Internal flash/PSRAM bus | Do not allocate GPIO26-34 or assume chip-only signals are available on module headers. Use the actual module/carrier pinout. |
| GPIO19, GPIO20 | Preserve native USB connection. |
| GPIO43, GPIO44 | Preserve UART0 and CH343 diagnostics. |
| GPIO0, GPIO3, GPIO45, GPIO46 | Strapping pins sampled at reset; avoid initial peripheral assignment. |
| GPIO38 | Onboard RGB LED in the published Waveshare schematic; leave unconfigured. |
| GPIO39-42 | Review external JTAG needs before assignment. |
| 3.3 V GPIO domain | Review every external signal voltage before connection; do not connect 5 V logic outputs directly. |

The published Waveshare schematic places its onboard WS2812B on **GPIO38**. Generic DevKitC-1 built-in LED assumptions must not be used. Recheck against the delivered revision. Sources: [Waveshare schematic](https://files.waveshare.com/wiki/ESP32-S3-DEV-KIT-N8R8/ESP32-S3-DEV-KIT-N8R8-schematic.pdf), [Espressif module pin, supply, and boot configuration specifications](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf).

Two physical HC-SR501 sensors are mandatory under the TA-approved condition: one owned by E2 and one independently owned by M2. Give them distinct GPIO assignments and independent state when wiring is reviewed. Sharing one PIR reading between both modules would violate that approval.

## RBS16464 relay identification - Round 3

The newly supplied relay identifier is **RBS16464**. Its [primary vendor page](https://www.roboter-bausatz.de/p/low-level-trigger-relais-2-channel-3.3v-3v) and [four-page vendor information PDF](https://www.roboter-bausatz.de/datasheet/RBS16464.pdf) identify MakerMind/EAN 4251755803958, describe a 3 V two-channel module with VCC/GND/two inputs, and state activation at 0 V. This is documentary identification and active-low intent, not confirmation of the received board or electrical compatibility.

Neither source specifies a schematic, supply tolerance, coil power, input pull-up rail/current, or guaranteed reset-OFF behavior. The 3 V description does not establish acceptable 3.3 V tolerance, and gives no basis for applying 5 V. Identify the delivered module/coil markings and obtain or verify the missing electrical details before any GPIO connection, supply selection, or output enablement. GPIO21/47 remain provisional, with external default-off interfacing subject to review. The earlier hypothetical 5 V/0.36 W coil budget is **not an RBS16464 rating**; see the [electrical review](electrical-safety.md) for retained calculations and outstanding checks.

## M6 physical boundary - Round 4

| Resource | Provisional allocation | Current hardware status / unresolved evidence |
| --- | --- | --- |
| GY-302 BH1750 | SDA8, SCL9; provisional address 0x23 | I2C gate false; breakout supply, DVI reset, address strap and pull-up rails unverified |
| OPEN/CLOSED switches | GPIO14/GPIO17 | GPIO gate false and wiring verification false; NC contact type, polarity, cable faults and actual endpoint behavior unverified |
| ULN2003/motor | IN1..IN4 on GPIO10..13 | Hardware false, real backend unavailable, direction unverified and homing direction unconfigured |

The BH1750 acquisition protocol and Wire adapter are implemented but cannot execute physical bus actions with the disabled gate. The adapter limits work to one action per service, uses completion timestamps and preserves new-acquisition/freshness distinctions. The planned Wire timeout is 10 ms, but its internal mutex waits are not globally bounded; exclusive loop-context bus ownership is required. See the [electrical review](electrical-safety.md) for the sourced opcodes, conversion wait, voltage/reset requirements and limitations.

The switch interface separates immediate observed raw assertions from stable endpoint confirmation. Proposed NC wiring detects an open circuit as HIGH, but cannot distinguish a reached endpoint from a broken wire or prove physical position. The logical half-step planner records masks/steps only. Its inhibited output boundary performs no motor GPIO initialization or coil transmission and reports unknown physical state. A Boolean cannot activate the missing physical driver.

Before a later motor session, review power/ground/flyback wiring, driver input compatibility, winding/connector order, travel direction, stop placement, stopping margin and an accessible power-removal method. Homing requires an explicitly selected and validated safe direction, finite travel/step bounds and fault procedures. No boot-time physical homing or assumed restored position is permitted. The software FSM and tests do not establish jam detection, cable supervision or mechanical safety. See [M6 implementation](m6-implementation.md) and [validation](validation.md) for software behavior and actual execution evidence.

## SN74HCT125N replacement review

The replacement has a defensible electrical basis for a **one-way 3.3 V ESP32 data output to a 5 V strip input**. It is not yet a tested circuit or an unconditional substitution for every application.

| Specification | SN74HCT125N | SN74AHCT125N |
| --- | --- | --- |
| Package and signal arrangement | 14-pin PDIP, four non-inverting buffers, separate active-low enables | Same functional PDIP pinout |
| Recommended supply | 4.5-5.5 V | 4.5-5.5 V |
| Input high / low thresholds | High >=2.0 V; low <=0.8 V | High >=2.0 V; low <=0.8 V |
| Rated output drive | +/-6 mA | +/-8 mA |
| A-to-Y delay at 50 pF | Maximum 25 ns at 4.5 V across SN74 temperature range | Maximum 8.5 ns at 5 V +/-0.5 V across SN74 temperature range |
| Output-enable behavior | High disables output; low passes input | Same logical behavior |
| Input voltage when supplied | Recommended 0 to VCC; input clamp diode | Recommended 0 to 5.5 V |

Thus valid 3.3 V GPIO logic can meet HCT's TTL input thresholds while the buffer runs at regulated 5 V. HCT is slower and has different drive/protection characteristics; verify actual strip revision, signal load, timing, and supply sequencing. Sources: [TI SN74HCT125 datasheet, sections 4-5](https://www.ti.com/lit/ds/symlink/sn74hct125.pdf), [TI SN74AHCT125 datasheet, sections 4-5](https://www.ti.com/lit/ds/symlink/sn74ahct125.pdf).

Future wiring prerequisites:

- Confirm the delivered part is SN74HCT125N and check its notch/pin1 orientation. Pin14 is VCC and pin7 is ground.
- Add a **100 nF ceramic bypass capacitor** immediately between the buffer's supply and ground. It is absent from the stated inventory; the strip's 1000 uF bulk capacitor serves a different purpose. TI recommends local 0.1 uF bypassing and defined states for unused inputs. Source: [TI HCT supply/layout recommendations, sections 8-9](https://www.ti.com/lit/ds/symlink/sn74hct125.pdf).
- Review defined A/OE states during reset, startup, power loss, and disconnection. Do not leave unused data or enable inputs floating. Select any required pull resistors during the wiring review.
- Connect a common reference ground and keep the buffer output directed toward strip DIN. Never feed its 5 V output into an ESP32 input.
- Prevent an ESP32 signal from driving an unpowered HCT input; review clamp current and separate-supply sequencing before connection.
- Check the received strip's exact datasheet and verify DIN waveform/timing on the assembled low-voltage circuit before claiming operation.

## Power and prototype boundaries

The supplied inventory specifies a regulated 5 V, 3 A supply, 15-LED strip, stepper, two-channel relay, hallway LEDs, sensors, 330 ohm resistors, bulk capacitor, and connection hardware. This is an inventory description, not a measured or completed power design. Worst-case combined current, motor current, strip full-white demand, relay consumption, wiring ratings, voltage drop, and startup transients have not been established. A component-by-component power budget and measurements are required before concurrent operation.

The project engineering boundary is a **low-voltage DC prototype, nominal 5 V distribution with appropriate lower-voltage branches and 3.3 V controller logic; no mains switching**. RBS16464 must not be treated as a 5 V module. Its supply and current requirements remain unresolved. Design relay loads and motor power separately from GPIO drive. Do not power motors or the LED strip from ESP32 GPIOs. Review the board's 5 V power path before combining USB and external power to avoid unintended backfeeding. Confirm capacitor polarity, protective wiring, external default-off states, sensor output voltages, limit-switch wiring, and motor stall/travel behavior in the next hardware review.

These are engineering constraints for safe implementation, not additional university feature requirements. No final relay off-state guarantee, motor stopping behavior, sensor calibration, or electrical validation is claimed through Round 4. All physical checks remain pending.
