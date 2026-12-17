## S2B extension to the retained Nano migration

The Nano-M memory, native USB and custom variant contracts remain. There are now 16 signals, including GPIO38/D11 for NPN-isolated RGB OE. Real drivers compile, but gates and commissioning defaults deny activation. The legacy environment remains compile-only. Earlier 15-signal or missing-driver statements below are historical Round 7A records.

## Retained design details / historical round evidence


# Waveshare Nano-M migration - Round 7A

The delivered board is **Waveshare ESP32-S3-Nano-M, SKU 26752**, as identified by the user's photographs/packaging report. Those photographs are not attached to this round; this is user-supplied identification, not our physical inspection. It supersedes the provisional DevKit-N8R8 carrier. No board connection, flash read, upload or electrical measurement was performed.

## Authoritative evidence and limits

| Source | Documentary finding |
| --- | --- |
| [Waveshare overview](https://docs.waveshare.com/ESP32-S3-Nano) | SKU 26752 is the header-fitted Nano-M; ESP32-S3R8, 16 MB flash, 8 MB PSRAM, native USB-C; identifies W25Q128JVSIQ and MP2322GQH |
| [Waveshare schematic, one sheet](https://files.waveshare.com/wiki/ESP32-S3-Nano/ESP32-S3-Nano-Schematic.pdf) | JP1/JP2 native pin nets, external 128-Mbit flash, USB19/20, power/LED circuits; PDF creation metadata February 5, 2024, no explicit PCB revision guarantee |
| [Manufacturer header pinout](https://docs.waveshare.com/assets/images/ESP32-S3-Nano-details-inter-1-c806cf5e83bb5f6f6f71fc5bad2239c7.webp) | D/A labels differ from native GPIO; B0=GPIO46 and B1=GPIO0; VBUS is schematic VUSB |
| [Waveshare Arduino instructions](https://docs.waveshare.com/ESP32-S3-Nano/Arduino) | Recommends the Arduino Nano ESP32 profile; this does not establish identical power circuits or bootloader state |
| [Waveshare recovery FAQ](https://docs.waveshare.com/ESP32-S3-Nano/FAQ) | B1-to-GND at reset for recovery; identify pads and disconnect loads before a future authorized procedure |
| [Pinned PlatformIO Arduino Nano manifest](https://github.com/platformio/platform-espressif32/blob/v6.13.0/boards/arduino_nano_esp32.json) | Stock profile has Nano pin remapping, Arduino USB identity, default DFU and a factory-recovery partition layout |
| [Pinned Nano variant startup](https://github.com/espressif/arduino-esp32/blob/2.0.17/variants/arduino_nano_nora/variant.cpp) | Global startup constructor uses RGB pins/double-tap factory recovery and can select/erase an OTA image; deliberately not inherited |
| [ESP32-S3 datasheet](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf) | R8 octal in-package PSRAM, strapping/USB/memory resources, voltage/reset limits |
| [MP2322 manufacturer](https://www.monolithicpower.com/en/products/power-management/switching-converters-controllers/mp2322.html) | Converter IC is a 1 A buck; this is not 1 A spare peripheral capacity on the delivered PCB |

Manufacturer capacity is independently corroborated by the schematic and the R8/flash part identities. **Detected capacity is still unverified:** later diagnostic acceptance requires flash 16777216 and PSRAM 8388608 bytes with successful initialization. Product-table GPIO-current and power-output headlines are not safe design budgets.

The Nano has discrete common-anode RGB channels on GPIO0/45/46 and a buffered SCK indicator on GPIO48. It does **not** use the old DevKit's GPIO38 WS2812B circuit. The resources page's generic WS2812B link does not override its schematic. GPIO38 is D11/MOSI here. We leave all onboard LEDs untouched; preserve straps, USB19/20, memory26..37, UART43/44, crystal15/16 and bottom JTAG resources. GPIO18/D9 is additionally avoided for its documented HIGH startup glitch. The complete [project mapping](gpio-map.md) fits 15 ordinary side-header signals.

## Target configuration

No exact Waveshare Nano manifest was present in the pinned platform. The project therefore supplies `boards/waveshare_esp32_s3_nano.json` and a minimal `variants/waveshare_esp32_s3_nano/pins_arduino.h`. The variant contains aliases only, with no startup GPIO code, recovery constructor or pin remapper. Platform/framework/library versions remain pinned; no upgrade was needed.

| Item | Original legacy environment | Intended deployment environment |
| --- | --- | --- |
| Environment | `waveshare_n8r8` | **`waveshare_nano_m`**, project default |
| Board definition | `esp32-s3-devkitc-1` plus N8R8 overrides | Project Waveshare Nano definition |
| MCU / framework | ESP32-S3 / Arduino2.0.17, IDF4.4.7 | Same supported framework/MCU family |
| Platform | espressif32 6.13.0 | Unchanged |
| Flash | 8 MB QIO,80 MHz | 16 MB W25Q128 quad flash, QIO/80 MHz SDK |
| PSRAM | 8 MB octal, qio_opi, BOARD_HAS_PSRAM | 8 MB octal, same SDK selection |
| Partitions | default_8MB.csv | default_16MB.csv; two 0x640000 application slots |
| NVS | offset0x9000, size0x5000 | Same offset/size; service schema unchanged |
| Console | UART0, assumed CH343 | Native USB Serial/JTAG CDC, USB_MODE1, CDC_ON_BOOT1 |
| Upload protocol | esptool,115200 | esptool,115200; ROM download recovery, no factory-DFU assumption |
| Monitor | 115200 baud UART | 115200 requested; native USB transport is not a UART bit-rate guarantee |
| Port | Deferred | Deferred; never guess COM number or assume factory USB VID/PID persists |

The 16 MB layout fits within0x1000000, retaining NVS and separate OTA slots; unused filesystem/coredump regions do not implement a filesystem, OTA update service or Arduino factory recovery. Arduino's QIO SDK uses a DIO bootstrap image header, then enables QIO; the actual application/bootloader headers declare16 MB/80 MHz. Do not equate the precompiled SDK's generic4 MB macro with the image's configured flash capacity.

The legacy environment is a compilation reference, not the received hardware. It uses the migrated native signal numbers, which remain accessible on the former carrier; old Round6 wiring assignments must not be reused without the current map. Hardware gates stay false in both environments.

## Pin-number contract

Every GPIO API uses **native ESP32 numbers**. In our variant `D5` equals8, `A4` equals11 and `A0` equals1. Bare5 means GPIO5 (D2), not printed D5. The stock Nano Arduino-numbering profile instead maps index5 to GPIO8 and index21 to GPIO11. `nano_board::fromArduinoNumber()` is a documentation/test conversion, not a second API mode.

`include/nano_pinout.h` centralizes the physical label map; `board_profile.h` validates accessibility/ADC/resource policy; `gpio_config.h` allocates feature signals. `target_contract.h` checks actual selected SDK/USB/variant constants during both Nano builds. Stock remapping is rejected at compile time. Do not enable BOARD_HAS_PIN_REMAP or substitute an unreviewed variant.

**B0/B1 are also legacy Arduino binary-literal macros.** Exporting them as pin names caused a real compile-time assertion failure during migration. The custom variant instead names the printed boot pads `PIN_BOOT_B0`/`PIN_BOOT_B1`; both are reserved from feature wiring. Do not write `digitalWrite(B1,...)` or use B1 as a feature pin.

## USB, diagnostics and recovery

The published circuit connects USB directly to the SoC, with no CH343 bridge/hub. `Serial` uses the hardware USB Serial/JTAG CDC controller; firmware sets USB transmit timeout0 so a missing client cannot hold the controller loop waiting for log output. Production startup text can be missed before USB enumeration; this is not proof of boot failure.

`waveshare_nano_diagnostics` builds a separate repeating USB-only capacity/pin-table sketch. It links no feature adapters, application configuration or Wi-Fi and does not sample/drive external pins. Its table output is not electrical pin verification. It waits non-blockingly for host space and repeats so late monitor attachment can capture records. No diagnostic firmware was uploaded in this round.

After separately authorizing commissioning, document factory enumeration first and retain any needed factory image before replacing it. An esptool application/partition update need not preserve vendor factory DFU/double-tap behavior. Hardware B1(GPIO0)-to-GND during reset enters ROM download mode with GPIO46 in its required boot state; use only the identified pad, remove the temporary strap afterwards, and follow the [manufacturer procedure](https://docs.waveshare.com/ESP32-S3-Nano/Firmware-Flashing) and [Espressif USB recovery guide](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/usb-serial-jtag-console.html). Do not erase flash or program eFuses as routine troubleshooting. No recovery procedure was executed.

## Power caveat

The schematic shows VUSB-to-VIN diode D3 **and a CLOSED SJ1 bypass**. Do not infer reverse-current isolation from the diode alone. A delivered revision/jumper may differ and must be inspected/measured. The board documents VIN 6..21 V; a converter's wider IC range does not approve5 V VIN, nor is VBUS a protected second power input. Use the [single-source power modes](power-distribution.md); no simultaneous PC USB and external VIN/VBUS positive connection is approved.

Framework NVS startup still occurs in diagnostic and application images. A project linker guard prevents Arduino error-triggered formatting; failed initialization requires recovery. It does not erase or migrate storage.
