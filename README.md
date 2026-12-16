# ESP32-S3 Smart Home

University Embedded System Architecture project, Berlin Winter 2026. One ESP32-S3 integrates hallway lighting, remote room lighting and smart curtains. The official `Project.pdf` is the requirements source; see [requirements tracking](docs/requirements.md) for page references, grading and the distinction between university requirements, the reported TA approval and engineering decisions.

**Status: Round 6 implements trusted Berlin civil time, weekly M2/M6 scheduling, transactional saved settings and dashboard management. Verification passed 477 native cases, 25 frontend cases, 34 Edge browser checks, the firmware build, all 15 GPIO checks and all four actual embedded assets.** No board has been flashed or physically tested. All hardware gates remain false. See [time](docs/time-synchronization.md), [scheduling](docs/scheduling.md), [persistent configuration](docs/persistent-configuration.md), [API](docs/api-reference.md) and [validation](docs/validation.md).

## Selected features

| Feature | Planned hardware and behavior |
| --- | --- |
| E2 - motion-activated hallway light | Dedicated HC-SR501 PIR; white LED lighting; configurable motion timeout |
| M2 - remote lighting control | A second HC-SR501 PIR, KY-018 LDR, two-channel relay and 15-pixel WS2812B strip; web control, automatic/manual modes and schedules |
| M6 - curtains / blinds | GY-302 BH1750, 28BYJ-48 5 V stepper, ULN2003 and two mechanical limit switches; light, time and dashboard control |

**TA condition reported by the team: E2 and M2 must use two physically separate PIR sensors.** They will have distinct wiring, GPIOs and module state. This condition must survive integration.

Controller: ordered Waveshare ESP32-S3-WROOM-1-N8R8 development board, expected 8 MB quad flash and 8 MB octal PSRAM. The carrier is assumed to be Waveshare ESP32-S3-DEV-KIT-N8R8 or N8R8-M until markings are checked. The generic PlatformIO board alone does not enable its PSRAM. See [board and electrical notes](docs/hardware-and-board.md), including the SN74HCT125N replacement review.

All 15 signals now have a [provisional GPIO allocation](docs/gpio-map.md), with source/document consistency checks. E2 uses GPIO4/5 and M2's separate PIR uses GPIO6. The [electrical review](docs/electrical-safety.md) records component compatibility, conditional current estimates and hardware blockers; this is not a physically verified wiring plan.

M2 now supports validated manual relay/strip requests, RGB/brightness, automatic motion-plus-darkness control, LDR hysteresis, sensor freshness and mode-aware schedule requests. Requested/computed states are separate from physical feedback. Actual relay and WS2812B drivers remain deferred; no output library, GPIO initialization or data transmission was added for them. The identified RBS16464 vendor calls it a 3 V module; its electrical interface is still unverified.

M6 supports Manual Open/Close/Stop, automatic light hysteresis/dwell/cooldown, trusted-time schedule requests, explicit bounded homing, raw endpoint inhibition before debounce, latched faults and explicit recovery. It starts with unknown position. BH1750 acquisition is a testable timed action protocol; physical I2C and limit reads remain disabled. Motor GPIO operation is absent and compile-time inhibited, direction is unverified and homing direction unconfigured. Logical step counts never imply physical position.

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

No upload is authorized in Round 6. After board identification, wiring review and approval of a future physical test, use the actual CH343 COM port for UART monitoring at 115200 baud. Do not select the Bluetooth COM ports or assume a native USB CDC port is UART0. Boot diagnostics remain expected behavior until physically observed.

## Host verification and configuration

```powershell
python tools/run_host_tests.py
python tools/check_gpio_map.py
```

The host runner compiles actual E2, M2 and M6 production components with an existing MSVC, GNU or Clang compiler, including inhibited output boundaries and multi-feature independence checks. Feature regression subset: E2 22, M2 45, M6 inputs 34, motor 24, BH1750 protocol 10 and FSM/integration 47; 182 cases, zero failures, within the full 477-case suite. This computer's MSVC 19.51.36263 is discovered automatically; activation affects child processes only. No Arduino simulation or Wi-Fi connection is required. Round 6 service serialization/API tests use the already pinned ArduinoJson dependency; install packages with the command below if absent. Generated files stay under ignored `.pio/host-tests/<suite>/`. Optional `--suite e2`, `--suite m2` or `--suite m6` selects a feature; default runs every suite.

`include/e2_config.h` defaults to 10 seconds inactivity, 60 seconds ignored PIR warm-up and `kHardwareIoEnabled=false`. The timeout is refreshed on every HIGH after warm-up, so sustained/repeated motion stays lit. LOW expires relative to the last HIGH using rollover-safe timing. The defaults are engineering choices, not university-specified numeric values. Do not enable GPIO I/O until the provisional pinout, actual PIR signal and one-LED resistor circuit have been reviewed. Disabled status is not a physical sensor reading.

M2's `defaultConfig()` uses 10 seconds inactivity, 60 seconds PIR warm-up, 100 ms polling and 1 second freshness. Candidate LDR center 1800 / margin 200 and DarkWhenHigher polarity are **uncalibrated**, with calibration confirmation false. Automatic output requires valid sensors and confirmed calibration. `include/m2_hardware_config.h` disables sensor reads and both output backends; enabling a deferred output backend fails a compile-time guard. See [M2 policies/API](docs/m2-implementation.md) before changing settings.

M6's engineering defaults include 30 s motion / 15 s homing deadlines, 250 ms reversal settling, 2 s light stability, 5 s cooldown, 100/500 lux hysteresis and a 4,096-phase logical cap at 3 ms intervals. Limit wiring and motor direction are unverified, homing direction unconfigured and driver unavailable. Fresh credible endpoint evidence is mandatory for automatic/scheduled starts. See [M6 policies/API](docs/m6-implementation.md), including its controller-local sequence ledger and hardware commissioning prerequisites. Round 6 adds durable occurrence claims before schedule delivery; see [scheduling](docs/scheduling.md).

## Repository layout

```text
platformio.ini                 Pinned target, memory and serial configuration
include/app_config.h           Project identity and diagnostic constants
include/gpio_config.h          Provisional allocation and conflict assertions
include/e2_config.h            E2 timing defaults and disabled hardware gate
include/m2_hardware_config.h   M2 sensor/output inhibition and backend guards
include/m6_hardware_config.h   M6 acquisition gates and motor activation guard
src/main.cpp                   Diagnostics, E2/M2/M6 lifecycles and bounded heartbeat
src/features/e2_hallway/        Pure E2 logic and Arduino I/O adapter
src/features/m2_lighting/       M2 core, sensor adapter and inhibited outputs
src/features/m6_curtains/       M6 core, input/protocol logic, planner and inhibited output
docs/requirements.md           Source requirements, status and grading
docs/architecture.md           Boundaries, integration and control decisions
docs/hardware-and-board.md     Board assumptions and electrical prerequisites
docs/validation.md             Actual native/build/browser evidence and deferred device tests
src/services/                  Trusted time, scheduling, configuration journal and owner coordinator
src/network/                   Wi-Fi/HTTP owner, auth policy, command broker and status encoder
web/                           Editable local dashboard HTML, CSS and JavaScript
include/secrets.example.h      Empty credential template (real secrets.h is ignored)
docs/github.md                 Shared private repository and team workflow
docs/gpio-map.md               All 15 provisional signals and E2 wiring reference
docs/electrical-safety.md      Electrical review and unresolved hardware blockers
docs/e2-testing.md             Timing policy and actual host-test results
docs/m2-implementation.md      M2 API, modes, calibration and schedule policy
docs/m6-implementation.md      M6 FSM, homing, inputs, motor and recovery policies
tests/test_e2_logic.cpp        Hardware-independent behavioral tests
tests/test_m2_logic.cpp        M2 production logic/output and independence tests
tests/test_m6_*.cpp            Input, motor, BH1750 protocol and FSM/integration suites
tools/                        Native test runner and GPIO consistency checker
```

E2, M2 and M6 have independent implemented cores and adapters. The existing feature cores remain intact. M6 uses bundled Wire; networking uses bundled WiFi/ESP-IDF HTTPD plus pinned ArduinoJson 6.21.5 for bounded JSON parsing/serialization.

## Local dashboard setup

The tracked `include/secrets.example.h` has empty fields. Copy it to ignored `include/secrets.h` without overwriting an existing file, then locally supply your WPA2-compatible SSID/password and a random 32..64 character URL-safe API token. Never commit that copy or share a credential-bearing firmware image. Without valid configuration no radio, AP or HTTP listener starts.

After a separately authorized device bring-up, use its numeric station IP at `http://<device-ip>/` and enter the token in Connect. The page retains it only in memory. All APIs require authentication; commands additionally require the current session. Plain HTTP is intended for a trusted isolated LAN, without TLS/WAN exposure. All actuator gates stay disabled.

Editable HTML/CSS/JavaScript is under `web/`; the pre-build hook embeds gzip assets into the application without a filesystem upload or CDN. Verify with:

```powershell
python -m platformio pkg install -e waveshare_n8r8
python tools/run_host_tests.py
node --test tests/frontend.test.mjs
python -m platformio run -e waveshare_n8r8
python tools/check_web_assets.py
python tools/check_gpio_map.py
```

The native runner covers all original 278 feature/network cases plus 199 Round 6 time, journal, scheduling, API/queue, owner-integration and serialization cases: total 477. The original C++ test files remain unchanged. Browser verification uses optional development-only Playwright Core plus existing Edge/Chrome; see `node tools/test_dashboard_browser.mjs --help`. Its synthetic API and screenshots do not prove an ESP32 connection. Full setup and resource/failure limits are in the four linked network/dashboard documents.

## Credentials and collaboration

Use the one shared team repository described in [GitHub setup](docs/github.md). Commit small reviewed changes; pull teammates' changes before integrating. Keep the repository private unless the team explicitly authorizes a visibility change. Add teammates after their GitHub usernames are known.

Never place real Wi-Fi credentials, access tokens or passwords in tracked source, documentation, build flags or command lines. Future secrets belong in ignored `include/secrets.h`, an ignored local configuration, or reviewed provisioning. `.gitignore` is a safeguard; inspect staged changes before every commit. Networking requires ignored local configuration; the default build remains fail-closed without it. See the setup below.

## Next phases

1. Confirm board/module markings, power distribution, logic voltages, provisional GPIO allocation and inactive relay states. Identify the exact relay supply/input circuit and acquire missing bypass/bias components. Validate the board alone with all loads disconnected under a separately reviewed test.
2. Bench-test the implemented E2 using its own PIR and one LED/resistor after approving I/O enablement; characterize the independent M2 PIR/LDR and M6 BH1750/limit inputs.
3. Implement reviewed M2 electrical backends and the M6 electrical motor driver under approved hardware procedures. Integrate and device-test the implemented Wi-Fi/dashboard, measure the implemented SNTP, scheduling and NVS behavior on device; preserve mode/precedence, STOP, freshness and replay policies.
4. Integrate and record real tests. Produce the Fritzing/KiCad wiring diagram, 5-10 page final report and live demo evidence.

The PDF sets submission for **December 17, 2026** and evaluation for **December 18, 2026**. Optional bonus work is outside Rounds 1-6. Compilation and host tests do not complete the assessed physical features.
