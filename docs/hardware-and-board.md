## S2C actual hardware contract

Actual purchased inventory supersedes old provisional lists. Nano-M custom16MB/8MB/nativeUSB and16signals remain; RGB is7pixels/21bytes; owned RBS16464 through a conditional NPN interface replaces unpurchased Grove as the main design. See actual-component-compatibility.md, bom.md and wiring-connections.md. All seven gates and immutable defaults deny physical I/O.

## Retained design details / historical round evidence



# Hardware and board configuration

**Current board: Waveshare ESP32-S3-Nano-M, SKU 26752.** User-reported received-board identification replaces the original WROOM-1-N8R8/DevKit carrier assumption. The Nano's documented16 MB flash/8 MB PSRAM is independently supported by its manufacturer schematic/chip part; physical capacities and revision remain unmeasured. No board connection/upload/test occurred.

The authoritative configuration and detailed evidence are in [Nano migration](nano-board-migration.md). `waveshare_nano_m` is the project default; a minimal custom manifest/variant provides native GPIO numbers, QIO/80 MHz16 MB flash, octal8 MB PSRAM, native USB Serial/JTAG CDC and esptool. The standard16 MB partition table preserves NVS offset/size. Versions remain espressif32 6.13.0 / Arduino2.0.17 / IDF4.4.7 / ArduinoJson6.21.5.

The stock Arduino Nano ESP32 profile is not blindly reused: its pin remapper, DFU default and factory-recovery startup constructor are deliberately excluded. Native USB uses GPIO19/20 with no CH343 on this board. Printed Dx/Ax labels are aliases of native GPIO in our variant; numeric arguments do not use the stock Arduino numbering. B0/B1 conflict with legacy binary macros, so explicit boot-pad aliases are used and remain reserved.

`waveshare_nano_diagnostics` compiles a USB-only repeating diagnostic image without feature I/O, application configuration or Wi-Fi. `waveshare_n8r8` retains the old8 MB/UART0 build configuration as a legacy compilation reference, not the delivered target or a wiring plan. No environment uploads automatically.

All15 required signals fit accessible side headers; see [GPIO map](gpio-map.md). The mapping is definitive for software but not electrically verified. Preserve native USB, memory, straps, onboard LEDs and UART diagnostics. Do not copy the former carrier's GPIO38 RGB assumption: Nano RGB uses 0/45/46, SCK LED48;38 is D11/MOSI.

The actual Nano power schematic shows CLOSED SJ1 bypassing the VUSB-to-VIN diode. Do not connect PC USB and external VIN/VBUS positives together. Published VIN range is 6..21 V; the planned5 V system does not authorize a5 V VIN feed. The [power architecture](power-distribution.md) separates controller and load feeds, common ground and protected returns.

The exact relay is now reported as BESTEP HL-52 V1.0 / JQC3F-03VDC-C, nominal 3 V coil, expected supplier RBS16464. Input/supply/current/reset/flyback compatibility remains unresolved; neither Nano3V3 nor5 V direct module power is approved. RGB/HCT/switches/resistors/external5 V source remain unconfirmed inventory. See [inventory](hardware-inventory.md), [electrical review](electrical-safety.md), [missing parts](missing-components.md) and [commissioning](hardware-commissioning.md).

Historical carrier/source decisions are preserved in Git history through Round6 commit e87621c. They are superseded for deployment by this round's actual-board review. Build/native/browser verification remains separate from physical acceptance in [validation](validation.md).

Framework NVS startup still occurs in diagnostic and application images. A project linker guard prevents Arduino error-triggered formatting; failed initialization requires recovery. It does not erase or migrate storage.
