# ESP32-S3 Smart Home

University Embedded System Architecture project, Berlin Winter 2026. A Waveshare ESP32-S3-Nano-M integrates E2 hallway lighting, M2 remote lighting and M6 curtains. [Requirements](docs/requirements.md) retain the official Project.pdf specification and the reported TA condition: **two physically independent HC-SR501 PIR sensors**.

**Current stage: S2B production firmware implemented; physical activation disabled.** Real relay GPIO, WS2812B encoding/RMT and ULN2003 phase backends compile against the pinned target. Native tests exercise the actual production sequencers through transport spies. Electrical qualification, execution on the device and mechanical commissioning remain unverified. No connection, port probing, upload, sensor sampling or actuator operation occurred.

## Selected architecture

| Subsystem | Current design and boundary |
| --- | --- |
| Controller | Nano-M SKU 26752; 16 MB QIO flash at 80 MHz, 8 MB octal PSRAM; native USB and native GPIO numbering. Actual unit remains unmeasured. |
| E2 | Dedicated PIR on GPIO4/A3; GPIO5/D2 controls five white LEDs through an IRLML2502 MOSFET candidate and individual 330-ohm resistors; local warm-up, retrigger and configurable timeout. |
| M2 | Independent PIR on GPIO6/D3; KY-018 on ADC1 GPIO1/A0; Manual/Automatic modes, RGB scenes, brightness and schedules. |
| Relay | Proposed Seeed Grove 103020132 with SN74LVC2T45DCUR translation; GPIO21/47 HIGH requests activation, LOW requests deactivation. Replacement parts are not claimed purchased or instructor-approved. |
| RGB | 15 pixels; GPIO7/D4 RMT data and GPIO38/D11 NPN-isolated HCT125N OE. Only the identified WS2812B-V6 V1.5 timing profile is implemented. Unknown strip identity and unresolved HCT power sequencing deny activation. |
| M6 | BH1750 acquisition through an exclusive Wire worker; NC limits on GPIO13/14; ULN2003 outputs on GPIO8/9/10/17; common movement permission, qualified profiles, STOP/fault release and no boot homing. |
| Shared | Authenticated local Wi-Fi/HTTP dashboard, SNTP, Europe/Berlin weekly schedules, durable occurrence claims and CRC journal. The application loop owns feature state. |

The [GPIO map](docs/gpio-map.md) validates 16 unique signals. [Production contracts](docs/production-drivers.md), [architecture](docs/architecture.md) and [commissioning](docs/hardware-commissioning.md) distinguish implemented code, compiled code, enabled configuration, qualification and measured physical feedback. Without feedback, relay contact, pixel and motor state remain Unknown.

## Build and verification

Existing development tools: Git, Python 3.12.10, VS Code and PlatformIO Core 6.2.0. Dependencies remain pinned: espressif32 6.13.0, Arduino-ESP32 2.0.17 / ESP-IDF 4.4.7 and ArduinoJson 6.21.5. No new firmware library dependency or framework upgrade.

```powershell
python -m platformio run -e waveshare_nano_m
python -m platformio run -e waveshare_nano_diagnostics
python -m platformio run -e waveshare_n8r8
python -m platformio run -e waveshare_driver_compile
python tools/run_host_tests.py
node --test tests/frontend.test.mjs
python tools/check_gpio_map.py
python tools/check_board_config.py
python tools/check_web_assets.py
python tools/check_production_drivers.py
python tools/check_production_drivers.py --environment waveshare_nano_m
```

The legacy environment is compilation-only. The driver compile target retains actual SDK transport methods for ELF inspection; its setup/loop never invoke the retained probe. Do not upload these images during software verification. Generated files stay ignored under `.pio/`.

[Validation](docs/validation.md) records 964 native tests, 25 frontend tests, 34 browser checks and four successful builds. Native tests use an existing MSVC/GNU/Clang compiler and explicitly synthetic qualification with fakes. Browser checks use development-only Playwright Core and existing Edge/Chrome:

```powershell
node tools/test_dashboard_browser.mjs --playwright <installed-playwright-core-index.mjs> --out <review-output-directory>
```

Tool discovery honors `PLATFORMIO_CORE_DIR` and `PLATFORMIO_PACKAGES_DIR`. No installed PlatformIO directory was moved or deleted.

## Credentials and safety defaults

Copy the empty `include/secrets.example.h` to ignored `include/secrets.h` only if no local copy exists. Supply credentials locally; never commit/export that file or credential-bearing binaries. Without valid configuration, network services do not start. HTTP is intended for a trusted isolated LAN; see [security](docs/security.md).

All seven hardware gates remain false. The immutable `commissioned::profile()` has unknown identities, record 0 and no measured calibration. Dashboard requests and persisted user preferences cannot create qualification or restore movement permission. Compile-time contracts additionally reject activation without the actual Nano target and a reviewed record. No activation or homing bypass endpoint exists.

The received nominal 3 V BESTEP module remains an unsupported conditional alternative. Do not substitute it for Branch B, feed it 5 V or assume the Nano regulator can power it. Keep loads low-voltage DC. PC USB and external supply positives must remain separate; HCT signal back-power remains unresolved. [Power](docs/power-distribution.md) and [inventory](docs/hardware-inventory.md) describe proposals rather than measured acceptance.

## Layout and next stages

`src/features/` contains E2/M2/M6 controllers; `src/hardware/` contains transports, sequencers, profiles and resource handoff; `src/services/` owns time, scheduling and journal; `src/network/` owns bounded HTTP queues/snapshots; `web/`, `tests/` and `tools/` contain dashboard sources and verification.

User-reported milestone: immediate source, a 5-10 page final report and native KiCad diagram; physical evaluation January 1-10, 2027. Permission to amend already submitted source remains unconfirmed. S2B changes the working/private repository, not a submitted university artifact. Next stages: independent review, electrical/BOM closure, KiCad, final report, consistency review and explicitly authorized submission.
