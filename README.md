# ESP32-S3 Smart Home

University Embedded System Architecture project, Berlin Winter 2026. A Waveshare ESP32-S3-Nano-M integrates E2 hallway lighting, M2 remote lighting and M6 curtains. [Requirements](docs/requirements.md) retain the official Project.pdf specification and the reported TA condition: **two physically independent HC-SR501 PIR sensors**.

**Team 06 — digital submission package. Physical activation disabled pending commissioning.** Real relay GPIO, WS2812B encoding/RMT and ULN2003 phase backends compile against the pinned target. Native tests exercise the actual production sequencers through transport spies. Electrical qualification, execution on the device and mechanical commissioning remain unverified. No connection, port probing, upload, sensor sampling or actuator operation occurred.

## Team 06 submission

- [Project report (PDF)](docs/submission/ESP32-S3-Smart-Home-Report.pdf)
- [Wiring diagram (PDF)](docs/submission/ESP32-S3-Smart-Home-Wiring.pdf)
- [Native KiCad project (ZIP)](docs/submission/ESP32-S3-Smart-Home-KiCad.zip)
- [Verified source archive (ZIP)](docs/submission/ESP32-S3-Smart-Home-Source.zip)
- [Bill of materials (PDF)](docs/submission/Final-BOM.pdf)
- [Submission overview and verification](docs/submission/README.md)

The code is available directly in this repository. The source archive preserves the exact tested source revision `bfefbbba7469dadeebaf5f32907062b60a3db2e1`; this submission update adds documentation only.

## Selected architecture

| Subsystem | Current design and boundary |
| --- | --- |
| Controller | Nano-M SKU 26752; 16 MB QIO flash at 80 MHz, 8 MB octal PSRAM; native USB and native GPIO numbering. Actual unit remains unmeasured. |
| E2 | Dedicated PIR on GPIO4/A3; GPIO5/D2 controls five white LEDs through an IRLML2502 MOSFET candidate and individual 330-ohm resistors; local warm-up, retrigger and configurable timeout. |
| M2 | Independent PIR on GPIO6/D3; KY-018 on ADC1 GPIO1/A0; Manual/Automatic modes, RGB scenes, brightness and schedules. |
| Relay | Owned RBS16464 / HL-52 V1.0 / BESTEP03VDC through a conditional independent relay supply and external NPN sinks. GPIO21/47 HIGH requests activation; module IN becomes LOW. Supply/input/flyback qualification remains pending. Unpurchased Seeed/LVC is fallback only. |
| RGB | Actual seven-pixel WS2812B ring: 21 bytes and 169 RMT symbols; GPIO7/D4 data, GPIO38/D11 NPN-isolated HCT OE. Silicon revision and HCT power-order remain unqualified. Explicit 15-pixel codec tests are alternative coverage only. |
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

[Validation](docs/validation.md) records 1,005 native tests, 25 frontend tests, 34 browser checks and four successful builds. Native tests use an existing MSVC/GNU/Clang compiler and explicitly synthetic qualification with fakes. Browser checks use development-only Playwright Core and existing Edge/Chrome:

```powershell
node tools/test_dashboard_browser.mjs --playwright <installed-playwright-core-index.mjs> --out <review-output-directory>
```

Tool discovery honors `PLATFORMIO_CORE_DIR` and `PLATFORMIO_PACKAGES_DIR`. No installed PlatformIO directory was moved or deleted.

## Credentials and safety defaults

Copy the empty `include/secrets.example.h` to ignored `include/secrets.h` only if no local copy exists. Supply credentials locally; never commit/export that file or credential-bearing binaries. Without valid configuration, network services do not start. HTTP is intended for a trusted isolated LAN; see [security](docs/security.md).

All seven hardware gates remain false. The immutable `commissioned::profile()` has unknown identities, record 0 and no measured calibration. Dashboard requests and persisted user preferences cannot create qualification or restore movement permission. Compile-time contracts additionally reject activation without the actual Nano target and a reviewed record. No activation or homing bypass endpoint exists.

The owned nominal 3 V BESTEP module now has explicit NPN-sink and separately qualified direct-low interface contracts. The selected NPN circuit preserves controller HIGH = ON. Do not feed the module 5 V or assume the Nano regulator can power it. Seeed/LVC parts are unowned alternatives. Keep loads low-voltage DC. PC USB and external supply positives must remain separate; HCT signal back-power remains unresolved. [Power](docs/power-distribution.md) and [inventory](docs/hardware-inventory.md) describe proposals rather than measured acceptance.

## Repository layout and evaluation

`src/features/` contains E2/M2/M6 controllers; `src/hardware/` contains transports, sequencers, profiles and resource handoff; `src/services/` owns time, scheduling and journal; `src/network/` owns bounded HTTP queues/snapshots; `web/`, `tests/` and `tools/` contain dashboard sources and verification.

The source, report and native KiCad/readable wiring PDFs are collected in [Submission](docs/submission/README.md). The scheduled physical evaluation window is January 1–10, 2027, as reported by the team. Electrical qualification and hands-on commissioning are the remaining evaluation work. Permission to amend already submitted source remains unconfirmed. No university submission or external invitation has been sent automatically.

## Actual components and submission handoff

[Actual inventory](docs/hardware-inventory.md), [compatibility matrix](docs/actual-component-compatibility.md), [practical BOM](docs/bom.md) and [per-pin connection register](docs/wiring-connections.md) reflect the purchased seven-pixel ring, owned RBS relay, exact CamdenBoss switches and five white LEDs. All five owned LEDs are E2; two relay demonstration loads remain additional/borrowed. Run `python tools/check_actual_components.py` to check cross-file GPIO/component consistency. Ring substitution for the PDF's WS2812B strip still needs instructor/TA acceptance. Separate E2/M2 PIRs do not imply a documented blanket two-sensors-per-feature rule.
