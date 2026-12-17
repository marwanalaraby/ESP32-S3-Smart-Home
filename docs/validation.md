# S2B software verification

Starting commit: `16bf0d7671d08104cf2bac91a350745b71db0621`, initially clean, private and synchronized. Before implementation, the baseline passed: 526 native tests, 25 frontend tests, 34 browser checks, three firmware builds and board/GPIO/embedded-asset checks.

Final results: **964 native tests, 25 frontend tests, 34 browser checks and four successful firmware builds**. The original 526 native cases remain. Intentional updates inject explicit movement permission into logical test fixtures, assert the newly implemented capabilities and extend the GPIO allocation to 16 signals. New tests exercise real production sequencers, asynchronous acquisition and resource arbitration. Existing assertions were not removed to hide failures.

```powershell
python tools/run_host_tests.py
node --test tests/frontend.test.mjs
node tools/test_dashboard_browser.mjs --playwright <installed-index.mjs> --out <external-review-output>
python -m platformio run -e waveshare_nano_m
python -m platformio run -e waveshare_nano_diagnostics
python -m platformio run -e waveshare_n8r8
python -m platformio run -e waveshare_driver_compile
python tools/check_board_config.py
python tools/check_gpio_map.py
python tools/check_web_assets.py
python tools/check_production_drivers.py
python tools/check_production_drivers.py --environment waveshare_nano_m
```

The external S2B review package contains exact commands, exit codes, complete logs and resource summaries. The driver compile target retains an unused probe and the actual SDK implementations. ELF checks require linked relay/RGB/motor methods, Wire/RMT workers, masked GPIO operations, SDK transmission symbols and internal-DRAM RMT storage. Negative compile probes reject the wrong board, missing record and wrong schema. Runtime profiles enforce interface, timing and mechanical qualification. All seven hardware gates remain false.

The board checker passes with an isolated custom Core directory pointing to the existing installed packages. No installation was moved/deleted. It checks actual image headers, partitions and the no-autoformat NVS guard. GPIO validation checks 16 unique native signals and separate PIRs; asset validation checks four embedded gzip assets. Versions remain pinned.

Native fakes do not execute ESP-IDF tasks, radio, NVS or real GPIO. Browser API responses are synthetic. These checks establish software state, codec, lease and transport sequencing; they do not measure contacts, pixels, coil current, rotation, stopping distance, waveforms, cache-stall latency or stack/heap watermarks. No hardware execution or physical qualification occurred.
