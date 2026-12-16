# Verification records

## Round 7A - actual Nano migration, December 16, 2026

**526 native tests (original477 plus38 Nano/startup-policy and11 actual-adapter cases),25 frontend tests and34 browser checks passed. All final commands exited0.** Baseline477/25/34 and legacy build/GPIO/assets were independently rerun before edits. No physical hardware was connected, flashed, sampled or energized.

Commands: `python tools/run_host_tests.py`, `node --test tests/frontend.test.mjs`, existing `node tools/test_dashboard_browser.mjs --playwright <local-module> --out <output>`, `python tools/check_gpio_map.py`, `python tools/check_board_config.py`, `python tools/check_web_assets.py`; builds use `python -m platformio run -e <environment>`. The board checker verifies actual binary headers/partitions, negative compiler probes and the linked NVS no-autoformat guard.

| Built environment | RAM bytes /327680 | Flash bytes / application capacity |
| --- | ---: | ---: |
|waveshare_nano_m|133056|810717 / 6553600|
|waveshare_nano_diagnostics|18420|255941 / 6553600|
|waveshare_n8r8|133248|823485 / 3342336|

Original controller/host/frontend/browser tests and hardware-gate headers are unchanged. Only a comment changed in a feature adapter. New transport spies run production adapters and confirm no GPIO/ADC/I2C access while inhibited. Custom variant startup has no LED/recovery constructor. The NVS guard corrects framework autoformat on two init errors; actual device/power-loss behavior remains pending.

An Arduino B0/B1 binary-macro collision was caught and corrected with explicit boot-pad aliases. A concurrent PlatformIO run hit its shared package lock; builds were serialized and completed successfully, without reinstalling/upgrading dependencies. These failed attempts are not the final passing results.

ELF review locates service storage69192 bytes and network18992 bytes in internal BSS; compressed dashboard assets29516 bytes reside in flash rodata. Configured stacks are loop8192, network6144, HTTP12288, storage12288 bytes; actual heap/stack/PSRAM/latency remains unmeasured. See [commissioning](hardware-commissioning.md) for the measurement plan and flash/motor overlap blocker. See [migration](nano-board-migration.md), [electrical review](electrical-safety.md) and [inventory](hardware-inventory.md) for unresolved physical acceptance.

## Round 6 - completed December 16, 2026

**477 native cases, 25 frontend cases and 34 Edge browser checks passed, zero failures. Firmware compilation, all 15 GPIO assignments and all four embedded assets passed. No ESP32 upload, physical Wi-Fi/NTP/NVS test, sensor test or actuator operation occurred.** The expected Round 5 baseline `a547d7471a18353d58e9a8f29e7763b5dc572a0f` was clean/synchronized before changes; its 278 native/16 frontend/20 browser cases and build/assets/GPIO were independently rerun successfully before implementation.

| Actual command from repository root | Final outcome / evidence category |
| --- | --- |
| `python tools/run_host_tests.py` | Exit 0: original 278 unchanged; time 54, configuration 39, scheduler 39, service API/queue 21, service owner 31, service JSON 15; total 477 |
| `node --test tests/frontend.test.mjs` | Exit 0: original 16 plus 9 service cases  = 25 |
| `node tools/test_dashboard_browser.mjs --playwright <local-playwright-core-index.mjs> --out <output-directory>` | Exit 0: original 20 plus 14 schedule/settings cases  = 34; existing headless Edge against synthetic localhost API |
| `python -m platformio run -e waveshare_n8r8` | Exit 0 SUCCESS 44.35 s; RAM 133248/327680 (40.7%); flash 823145/3342336 (24.6%) |
| `python tools/check_web_assets.py` | Exit 0: four gzip assets found in actual firmware and decompress to exact source bytes |
| `python tools/check_gpio_map.py` | Exit 0: all 15 unchanged unique assignments; separate PIR4/6 preserved |

Tests use strict MSVC 19.51.36263 with C++14, /W4 /WX. Original feature/network C++ test files are unchanged. New tests execute production code: real platform calendar/DST, trust/retry, CRUD/revision/collision validation, actual journal serialization with read/write/partial-record/CRC/schema faults, minute windows/durable replay, M2/M6 interfaces, settings acknowledgement/failures/cooldown/STOP and bounded full-table/result-ring encoders. Browser tests exercise production HTML/CSS/modules and memory-only authentication using a clearly synthetic API; fixture acceptance is not ESP32 HTTP/storage testing.

Implementation corrections during verification included test-runner link/include dependencies, deliberate active-slot verification after corruption, semantic fault fixtures needing owned JSON strings, and late-night next-date search across spring DST. Final logs are outside the repository in the Round 6 completion evidence; earlier failed/preliminary attempts are not the claimed final results.

Physical acceptance remains pending: SNTP/DNS/retry/drift, flash power-loss recovery/capacity/endurance, HTTP/task stack/heap high-water marks, loop/limit/STOP latency during NVS writes and slow clients, real sensor calibration/limits, isolated hardware startup, drivers/electrical levels, all feature behavior and integrated schedule replay across restart/network/DST scenarios. Measure cache stalls before physical motor enablement; a worker task alone is not a timing guarantee. Keep all gates false and loads disconnected until separately authorized bring-up.

Historical results below retain their original scope; Round 6 behavior is detailed in [time](time-synchronization.md), [scheduling](scheduling.md) and [persistent configuration](persistent-configuration.md).

## Round 5 - completed December 15, 2026

**278 native tests, 16 frontend tests and 20 actual Edge browser checks passed, zero failures. Firmware compilation, all 15 GPIO assignments and the three embedded assets passed. No ESP32 upload, radio/network-on-device test or physical operation occurred.** Work began December 14 and completed December 15 in Europe/Berlin. Historical records below retain their original scope.

| Actual command from repository root | Final outcome |
| --- | --- |
| `python tools/run_host_tests.py` | Exit 0: E2 22, M2 45, M6 inputs 34, motor 24, protocol 10, FSM 47; network policy 31, commands 45, status 20; total 278 |
| `node --test tests/frontend.test.mjs` | Exit 0: 16 passed, 0 failed |
| `node tools/test_dashboard_browser.mjs --playwright <local-playwright-core-index.mjs> --out <output-directory>` | Exit 0: 20 passed, 0 failed; existing Edge, production UI with synthetic localhost API |
| `python -m platformio run -e waveshare_n8r8` | Exit 0, SUCCESS, final incremental build 10.37 s |
| `python tools/check_web_assets.py` | All three gzip assets match actual firmware bytes and decompress to editable sources |
| `python tools/check_gpio_map.py` | All 15 unchanged unique assignments match; separate PIR4/6 preserved |

Final firmware: RAM 62656/327680 bytes (19.1%); flash 767181/3342336 bytes (23.0%). Pinned board/memory/serial settings are preserved. Added dependency ArduinoJson 6.21.5 and the asset pre-build hook; Wire/WiFi/HTTPD come from the existing framework. No warnings/errors appeared in the final firmware build. Host compiler remains MSVC 19.51.36263 with strict warnings as errors. Node is 26.13.1. Playwright Core was installed only in task-local development scratch and used existing Edge; no browser/runtime framework/global tool was installed.

The first firmware attempt found a captured Wi-Fi callback signature mismatch and an Arduino `byte` name collision. Correcting the callback to the pinned two-argument API and renaming the range helper resolved them. A status test found fixed JSON capacity insufficient for all eight outcomes on the 64-bit host; a 6144-byte per-owner workspace, outside the control stack, now passes the full-ring and reuse cases. Review also corrected authenticated-epoch enqueue binding, failed-start listener cleanup and stale endpoint/physical feedback presentation. Native regressions cover the pure boundaries. A local log wrapper's cp1252 display failure was corrected with process-local UTF-8 output; it was not a firmware/test failure.

Existing feature cores/tests and all hardware gates remain unchanged. E2 gains only a const timeout accessor because its validated setter already existed. Loop-only controller dispatch, zero-wait shared access, one-second command TTL, reserved authenticated STOP, session invalidation and no POST replay are implemented. The frontend is tested at 1440px desktop and 390px mobile with keyboard controls, login/logout, malformed/stale state, every control payload, confirmation, hidden tabs, failures/timeouts and unconfirmed results. Screenshots are explicitly simulated UI evidence. No successful device serving/association or physical acceptance is inferred.

Native tests execute real policy/parser/broker/dispatcher/serializer and feature code. They do not execute the ESP32 HTTP/Wi-Fi task/socket adapter. The browser test uses a synthetic API rather than a physical controller. GPIO and source reviews, asset bytes and firmware compilation are separate evidence. Device association/reconnect, malformed socket traffic, memory/stack/load/latency and physical features remain pending. Logs, exact browser paths, final commit/private synchronization and screenshots accompany the external Round 5 completion report.

## Round 4 - December 14, 2026

**All software checks passed: 182 host cases, zero failures, including unchanged E2 22 and M2 45. Firmware compilation and all 15 GPIO checks passed. No physical test, firmware upload, I2C transaction or actuator energization occurred.** Earlier records below describe their respective rounds.

| Actual command from repository root | Result |
| --- | --- |
| `python tools/run_host_tests.py` | Exit 0; E2 22, M2 45, M6 inputs 34, motor 24, BH1750 protocol 10, FSM/integration 47; total 182 |
| `python tools/check_gpio_map.py` | Exit 0; all 15 source/document assignments match and are unique; PIR GPIO4/6 remain separate |
| `python -m platformio run -e waveshare_n8r8` | Exit 0; SUCCESS; final incremental rebuild 7.29 seconds |

The host workflow used existing MSVC 19.51.36263 with `/std:c++14 /permissive- /W4 /WX /EHsc`; production code is compiled directly. Firmware uses 19,140/327,680 bytes internal RAM (5.8%) and 277,025/3,342,336 bytes application flash (8.3%). There were no compiler warnings/errors in the final build. Bundled Wire is supplied by the existing pinned Arduino framework; no development dependency or firmware library was installed.

The approved starting commit was `93ffed866e39d56318ae95933b10286837cd24de`, initially clean and synchronized with main. PlatformIO settings, all 15 source GPIO assignments, E2/M2 source/configuration and their original test files remain unchanged. `main.cpp` adds an independent M6 lifecycle and keeps existing diagnostics/heartbeat; project version becomes `0.4.0-round4`.

M6 tests cover the pure FSM, limit/light qualification, actual acquisition protocol, logical half-step planner, inhibited backend and multi-feature independence. Review added regressions for cached snapshots failing to renew freshness, post-I2C elapsed deadlines inhibiting the next planner phase, malformed qualified limits, exact timing boundaries, rollover and stale evidence that must not revive. Native integration exercises production components; the Arduino wrapper is cross-compiled but not executed by host tests. See [M6 implementation](m6-implementation.md) for API, transition rules, test scope and limitations. Full command output is retained with the external completion report.

BH1750/limit physical acquisition is false; direction verification is false; homing direction is unconfigured. Motor hardware enablement is compile-time prohibited and the backend implements no electrical output. Physical state remains Unknown. Limit-switch evidence cannot distinguish all wiring failures, logical steps are not travel calibration, and the schedule ID ledger is RAM-only. Conditional Wire transaction timeout does not bound mutex waits, so future hardware use requires exclusive bus ownership and latency measurements.

The original PDF is unchanged (SHA-256 `CA6B1B41A9B215146BD9FE39640897AF87D4C6F67490D0658612DEF73E22D891`). No source PDF, credential, generated binary or unrelated personal file is part of the repository. Network/dashboard/time-service integration, electrical driver implementation, commissioning and university physical acceptance remain pending. No result here establishes mechanical or electrical safety.

## Round 3 - December 14, 2026

**All software checks passed: 22 unchanged E2 cases plus 45 M2 cases, zero failures. Firmware compilation and the 15-signal GPIO check passed. No physical test or firmware upload occurred.**

| Actual command from repository root | Result |
| --- | --- |
| `python tools/run_host_tests.py` | Exit 0; E2 22/22 and M2 45/45, total 67; existing MSVC 19.51.36263 with strict warnings treated as errors |
| `python tools/check_gpio_map.py` | Exit 0; all 15 source/document assignments match, are unique and preserve separate PIR4/6 |
| `python -m platformio run -e waveshare_n8r8` | Exit 0; SUCCESS; 23.29 seconds |

Firmware used 18,788/327,680 bytes internal RAM (5.7%) and 271,905/3,342,336 bytes application flash (8.1%). The build compiled E2, M2 core/sensor/output boundaries and main, linked the ELF and generated the ESP32-S3 image. No compiler warnings or errors were reported. The PlatformIO configuration, GPIO header, E2 implementation/configuration and original E2 test file remain unchanged from approved commit `94749629aea4df8b702d240c566b615ecb0442f7`. No development dependency or firmware library was installed.

M2 tests exercise production logic, actual inhibited outputs and the actual E2/M2 cores together. They cover all 20 requested categories and additional validity/boundary cases. Review corrected short-timeout handling of valid cached HIGH, stale-gap hysteresis recovery, and permanently invalidated stale frames across later counter wrap; passing regressions cover these paths. See [M2 implementation](m2-implementation.md) for API, policies and evidence limits. Earlier E2 and Round 1 evidence is retained below.

All E2/M2 hardware gates remain false. M2 disabled sensor frames explicitly report unavailable; its relay/strip boundaries make no GPIO, buffer or data calls and report physical Unknown even after an OFF request. Actual relay/strip electrical drivers are not implemented. Network services, full civil-time scheduling and M6 remain deferred. Build/test success establishes none of the pending electrical measurements or physical feature acceptance.

## Round 2 - December 13, 2026

**E2 software tests and firmware compilation passed. Physical hardware remains untested.** The original `platformio.ini` is unchanged from Round 1; no new development dependency was installed.

| Actual command from repository root | Result |
| --- | --- |
| `python tools/run_host_tests.py` | Exit 0; MSVC 19.51.36263; 22 passed, 0 failed; warnings treated as errors |
| `python tools/check_gpio_map.py` | Exit 0; 15 unique source/document allocations; distinct PIR GPIO4/6; reserved pins excluded |
| `python -m platformio run -e waveshare_n8r8` | Exit 0; SUCCESS; 17.16 seconds after partial compilation |

Round 2 firmware uses 18,644/327,680 bytes internal RAM (5.7%) and 270,009/3,342,336 bytes application flash (8.1%). The generic board banner still names N8/no-PSRAM, while the preserved N8R8 memory overrides apply as documented. This is compiler evidence, not detected memory or physical pin confirmation.

The first Round 2 firmware compilation exposed a namespace collision between the proposed `gpio_config` namespace and ESP-IDF's `gpio_config()` function. Renaming the project namespace to `board_pins` fixed it; allocation and PlatformIO settings did not change. The corrected build completed with no compiler warnings/errors. The initial failure and successful build logs are retained with the completion report outside the repository.

The E2 core and all 22 named cases are described in [E2 testing](e2-testing.md). Source review confirms no blocking waits, no Wi-Fi dependency and no M2/M6 output initialization. The default E2 hardware-enable flag is false: the adapter compiles and participates in the lifecycle, but no feature GPIO is read/configured in this build's intended runtime. The [provisional map](gpio-map.md) and [electrical review](electrical-safety.md) do not constitute a validated circuit.

No flashing, serial monitoring, physical PIR/LED test, actuator energization or sensor voltage measurement occurred. E2 physical acceptance, carrier identification, relay interface approval and electrical power checks remain pending.

## Round 1 - retained historical record

Date: December 12, 2026. **Final build passed. No hardware testing or upload occurred.**

### Actual build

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

### Issues investigated and resolved

Dependency acquisition encountered stalled responses, connection resets (`10054`), an incomplete archive transfer and a temporary GitHub mirror rate limit. Early attempts were stopped during package acquisition; they were not successful builds. The exact RISC-V and framework archives were recovered with bounded range downloads from official registry-selected mirrors, then verified against registry SHA-256 values before normal PlatformIO package installation. Registry package identities were retained; no project package/version override or PlatformIO source/cache patch was used.

| Recovered archive | Bytes | Verified SHA-256 |
| --- | ---: | --- |
| RISC-V Windows toolchain 8.4.0+2021r2-patch5 | 258829021 | `55c5c36593d87021ff19857d99da17a85fe4d708e77333e98ff54a8ac0ed1804` |
| Arduino framework 3.20017.241212+sha.dcc1105b | 246321254 | `7dbcfb86f9dfd5ecf6c881ed8226239d9ef63f27e1e1a2ddd87a87762e2ffbc9` |

The first actual compilation failed because `ESP_ARDUINO_VERSION_STR` is absent from Arduino 2.0.17. The source now prints the supported `ESP_ARDUINO_VERSION_MAJOR`, `MINOR` and `PATCH` macros. Rebuilding completed successfully. No compiler warnings or errors appeared in the final build. Earlier package-manager warnings and the corrected compiler failure are retained in the completion evidence outside the repository.

An independent review also corrected the separate-PIR startup wording to state a requirement rather than imply an observed circuit. PSRAM capacity uses the guarded IDF chip-size API rather than comparing Arduino allocator totals with nominal capacity.

### Configuration and repository checks

- Parsed PlatformIO project configuration confirms ESP32-S3, QIO/80 MHz, 8 MB flash, `qio_opi`, PSRAM enable, UART0 and 115200 baud settings.
- The selected `qio_opi` SDK header enables QIO, octal PSRAM and 80 MHz PSRAM with automatic size detection (`CONFIG_SPIRAM_SIZE=-1`). PSRAM physical size still requires a runtime check.
- Reviewed the standard partition table: two `0x330000` application slots and data regions fit in 8 MB.
- Reviewed source for feature GPIO writes, blocking waits and network initialization: none are implemented. The loop checks UART space before writing.
- Representative ignore checks cover builds, binaries, editor state and local secret paths. Review staged files before every future commit.
- No Wi-Fi credentials, access tokens, personal files or source PDF are part of the project.

Package-list display in this Windows shell can encounter a cp1252 tree-character error; `python -X utf8 -m platformio pkg list` works without global encoding changes. The build command above succeeded without that option.

### Physical acceptance remains pending

No board was flashed. No serial monitor or physical test ran. Expected boot output and capacity checks are firmware behavior to verify later, not measured results. Ordered components, HCT buffer, relay inactive levels, motor stopping, sensor calibration and wiring remain untested.

Before a later authorized hardware bring-up: confirm board/module markings, review the low-voltage power/wiring plan and disconnect loads. Then verify chip/flash/PSRAM diagnostics and safe startup. Future tests in [requirements tracking](requirements.md) cover independent PIR operation, E2 timing, M2 modes/schedules/outputs, M6 endpoints/faults and integrated network-loss behavior. Mark tests passed only after recording actual observations.
