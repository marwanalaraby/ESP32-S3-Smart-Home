# Round 1 verification record

Date: December 12, 2026. **Final build passed. No hardware testing or upload occurred.**

## Actual build

Working directory: this repository root.

```powershell
python -m platformio run -e waveshare_n8r8
```

The final command completed with exit code **0**, `[SUCCESS]`, in **15.47 seconds** after earlier package installation and partial compilation. It compiled the corrected application, linked the ESP32-S3 ELF and generated the firmware binary. This timing is not a clean first-install benchmark.

```text
RAM:   5.7% (18604 / 327680 bytes)
Flash: 8.1% (269401 / 3342336 bytes)
```

The RAM denominator is internal RAM, not the external PSRAM capacity. The flash denominator is one application partition, not total 8 MB flash. Generated files remain ignored in `.pio/build/waveshare_n8r8/`.

Offline `esptool.py --chip esp32s3 image_info` inspection of the 269760-byte binary completed with exit 0 and valid checksum/hash. This reads a local image only and does not connect to a board.

Installed packages:

| Package | Actual version |
| --- | --- |
| espressif32 platform | 6.13.0 |
| framework-arduinoespressif32 | 3.20017.241212+sha.dcc1105b (Arduino 2.0.17) |
| toolchain-xtensa-esp32s3 | 8.4.0+2021r2-patch5 |
| toolchain-riscv32-esp | 8.4.0+2021r2-patch5 |
| tool-esptoolpy | 2.41100.260830 (esptool 4.11.0) |
| tool-openocd-esp32 | 2.1100.20220706 |
| tool-scons | 4.41101.0 |

## Issues investigated and resolved

Dependency acquisition encountered stalled responses, connection resets (`10054`), an incomplete archive transfer and a temporary GitHub mirror rate limit. Early attempts were stopped during package acquisition; they were not successful builds. The exact RISC-V and framework archives were recovered with bounded range downloads from official registry-selected mirrors, then verified against registry SHA-256 values before normal PlatformIO package installation. Registry package identities were retained; no project package/version override or PlatformIO source/cache patch was used.

| Recovered archive | Bytes | Verified SHA-256 |
| --- | ---: | --- |
| RISC-V Windows toolchain 8.4.0+2021r2-patch5 | 258829021 | `55c5c36593d87021ff19857d99da17a85fe4d708e77333e98ff54a8ac0ed1804` |
| Arduino framework 3.20017.241212+sha.dcc1105b | 246321254 | `7dbcfb86f9dfd5ecf6c881ed8226239d9ef63f27e1e1a2ddd87a87762e2ffbc9` |

The first actual compilation failed because `ESP_ARDUINO_VERSION_STR` is absent from Arduino 2.0.17. The source now prints the supported `ESP_ARDUINO_VERSION_MAJOR`, `MINOR` and `PATCH` macros. Rebuilding completed successfully. No compiler warnings or errors appeared in the final build. Earlier package-manager warnings and the corrected compiler failure are retained in the completion evidence outside the repository.

An independent review also corrected the separate-PIR startup wording to state a requirement rather than imply an observed circuit. PSRAM capacity uses the guarded IDF chip-size API rather than comparing Arduino allocator totals with nominal capacity.

## Configuration and repository checks

- Parsed PlatformIO project configuration confirms ESP32-S3, QIO/80 MHz, 8 MB flash, `qio_opi`, PSRAM enable, UART0 and 115200 baud settings.
- The selected `qio_opi` SDK header enables QIO, octal PSRAM and 80 MHz PSRAM with automatic size detection (`CONFIG_SPIRAM_SIZE=-1`). PSRAM physical size still requires a runtime check.
- Reviewed the standard partition table: two `0x330000` application slots and data regions fit in 8 MB.
- Reviewed source for feature GPIO writes, blocking waits and network initialization: none are implemented. The loop checks UART space before writing.
- Representative ignore checks cover builds, binaries, editor state and local secret paths. Review staged files before every future commit.
- No Wi-Fi credentials, access tokens, personal files or source PDF are part of the project.

Package-list display in this Windows shell can encounter a cp1252 tree-character error; `python -X utf8 -m platformio pkg list` works without global encoding changes. The build command above succeeded without that option.

## Physical acceptance remains pending

No board was flashed. No serial monitor or physical test ran. Expected boot output and capacity checks are firmware behavior to verify later, not measured results. Ordered components, HCT buffer, relay inactive levels, motor stopping, sensor calibration and wiring remain untested.

Before a later authorized hardware bring-up: confirm board/module markings, review the low-voltage power/wiring plan and disconnect loads. Then verify chip/flash/PSRAM diagnostics and safe startup. Future tests in [requirements tracking](requirements.md) cover independent PIR operation, E2 timing, M2 modes/schedules/outputs, M6 endpoints/faults and integrated network-loss behavior. Mark tests passed only after recording actual observations.
