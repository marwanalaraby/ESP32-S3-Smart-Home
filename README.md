# ESP32-S3 Smart Home

University Embedded System Architecture project, Berlin Winter 2026. One ESP32-S3 integrates hallway lighting, remote room lighting and smart curtains. The official `Project.pdf` is the requirements source; see [requirements tracking](docs/requirements.md) for page references, grading and the distinction between university requirements, the reported TA approval and engineering decisions.

**Status: Round 1 software foundation. Build verification is recorded in [validation](docs/validation.md). No firmware has been uploaded or run on physical hardware.** No feature GPIO, relay, motor, strip, Wi-Fi or web service is initialized.

## Selected features

| Feature | Planned hardware and behavior |
| --- | --- |
| E2 - motion-activated hallway light | Dedicated HC-SR501 PIR; white LED lighting; configurable motion timeout |
| M2 - remote lighting control | A second HC-SR501 PIR, KY-018 LDR, two-channel relay and 15-pixel WS2812B strip; web control, automatic/manual modes and schedules |
| M6 - curtains / blinds | GY-302 BH1750, 28BYJ-48 5 V stepper, ULN2003 and two mechanical limit switches; light, time and dashboard control |

**TA condition reported by the team: E2 and M2 must use two physically separate PIR sensors.** They will have distinct wiring, GPIOs and module state. This condition must survive integration.

Controller: ordered Waveshare ESP32-S3-WROOM-1-N8R8 development board, expected 8 MB quad flash and 8 MB octal PSRAM. The carrier is assumed to be Waveshare ESP32-S3-DEV-KIT-N8R8 or N8R8-M until markings are checked. The generic PlatformIO board alone does not enable its PSRAM. See [board and electrical notes](docs/hardware-and-board.md), including the SN74HCT125N replacement review.

## Development environment

Verified on Windows: Git 2.54.0.windows.1, Python 3.12.10, VS Code 1.148.0, PlatformIO IDE 3.3.4 and PlatformIO Core 6.2.0. No working tools were reinstalled. PlatformIO installs the pinned ESP32 platform and required packages on first build.

| Setting | Value |
| --- | --- |
| Environment | `waveshare_n8r8` |
| Platform | Official `espressif32 @ 6.13.0`, pinned for reproducibility |
| Framework | Arduino-ESP32 2.0.17, based on ESP-IDF 4.4.7 |
| Base board | `esp32-s3-devkitc-1`, with explicit N8R8 overrides |
| Memory | QIO flash, 80 MHz, 8 MB; `qio_opi` SDK and `BOARD_HAS_PSRAM` for octal PSRAM |
| Partitions | Framework `default_8MB.csv`; app size is smaller than total flash |
| Monitor / upload | 115200 baud; UART0 / CH343; `esptool`; COM port deferred |

The official 6.13.0 platform is deliberately pinned as a known Arduino 2.0.17 combination, rather than following an unbounded latest version. Newer platform releases exist; upgrades should be reviewed and rebuilt separately. See [release notes](https://github.com/platformio/platform-espressif32/releases/tag/v6.13.0).

## Build

Open this folder in VS Code with PlatformIO IDE, or run these commands from the repository root in PowerShell:

```powershell
python -m platformio --version
python -m platformio run -e waveshare_n8r8
```

`pio` is absent from this computer's PATH, so `python -m platformio` is the verified command. On another computer with PlatformIO Core on PATH, `pio run -e waveshare_n8r8` is equivalent. The first build requires internet access for managed tool packages; the board does not need to be attached. Binaries are generated in ignored `.pio/build/waveshare_n8r8/`.

Round 1 does not authorize an upload. After board identification, wiring review and approval of the next hardware test, use the actual CH343 COM port for UART monitoring at 115200 baud. Do not select the Bluetooth COM ports or assume a native USB CDC port is UART0. The boot diagnostics are expected behavior until physically observed.

## Repository layout

```text
platformio.ini                 Pinned target, memory and serial configuration
include/app_config.h           Project identity and diagnostic constants
src/main.cpp                   setup(), startup diagnostics, bounded loop heartbeat
src/features/e2_hallway/        E2 ownership and integration notes
src/features/m2_lighting/       M2 ownership and integration notes
src/features/m6_curtains/       M6 ownership and integration notes
docs/requirements.md           Source requirements, status and grading
docs/architecture.md           Boundaries, integration and control decisions
docs/hardware-and-board.md     Board assumptions and electrical prerequisites
docs/validation.md             Actual checks and deferred hardware tests
docs/github.md                 Shared private repository and team workflow
```

The feature folders contain design notes only. They are intentionally not dummy implementations. Future module initialization and bounded polling have explicit integration points in `src/main.cpp`; no feature framework or unnecessary third-party library is introduced.

## Credentials and collaboration

Use the one shared team repository described in [GitHub setup](docs/github.md). Commit small reviewed changes; pull teammates' changes before integrating. Keep the repository private unless the team explicitly authorizes a visibility change. Add teammates after their GitHub usernames are known.

Never place real Wi-Fi credentials, access tokens or passwords in tracked source, documentation, build flags or command lines. Future secrets belong in ignored `include/secrets.h`, an ignored local configuration, or reviewed provisioning. `.gitignore` is a safeguard; inspect staged changes before every commit. No credentials or network configuration are needed for this round.

## Next phases

1. Confirm board/module markings, power distribution, logic voltages, GPIO allocation and inactive relay states. Acquire local bypass components for the HCT buffer. Validate the board alone with all loads disconnected under a separately reviewed hardware test.
2. Implement and bench-test E2 using its own PIR; calibrate the independent M2 PIR/LDR and M6 BH1750/limit inputs.
3. Implement safe M2 outputs, modes and schedules, then bounded M6 movement with endpoint/fault protection. Add Wi-Fi recovery, valid-time handling and the shared dashboard incrementally.
4. Integrate and record real tests. Produce the Fritzing/KiCad wiring diagram, 5-10 page final report and live demo evidence.

The PDF sets submission for **December 17, 2026** and evaluation for **December 18, 2026**. Optional bonus work is outside Round 1. A compiling foundation does not complete the assessed functional features.
