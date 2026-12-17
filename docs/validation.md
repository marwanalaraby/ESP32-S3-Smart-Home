# S2C software verification

Starting S2B baseline was rerun before changes:964 native tests,25 frontend tests,34 browser checks, four firmware builds and board/GPIO/assets/production-symbol checks passed. Seven gates were false and the private repository was clean/synchronized at 801a06b72540e652be6118f751cf45e6f04f3136.

Current S2C suite passes1,005 native tests (964 retained+41 additional actual-component/audit cases),25 frontend tests and34 browser checks. Four target builds pass. Native compiler warnings are errors. Existing fifteen-pixel codec cases explicitly set15 pixels and remain alternative coverage; production jobs are21 bytes/169 symbols. Default-disabled adapters still perform zero GPIO/ADC/Wire/RMT calls.

```powershell
python tools/run_host_tests.py
node --test tests/frontend.test.mjs
node tools/test_dashboard_browser.mjs --playwright <existing-index.mjs> --out <external-evidence>
python -m platformio run -e waveshare_nano_m
python -m platformio run -e waveshare_nano_diagnostics
python -m platformio run -e waveshare_n8r8
python -m platformio run -e waveshare_driver_compile
python tools/check_board_config.py
python tools/check_gpio_map.py
python tools/check_actual_components.py
python tools/check_web_assets.py
python tools/check_production_drivers.py
python tools/check_production_drivers.py --environment waveshare_nano_m
```

The external S2C package records exact commands, exit codes, build resource usage and candidate-source archive integrity. ELF checks retain actual SDK methods/internal-DRAM buffers and compile activation-rejection probes. Cross-file checks compare purchased inventory, firmware contract and wiring/GPIO/net records. SDK/FreeRTOS tasks themselves are compiled/reviewed rather than executed natively.

Browser screenshots are actual captures of production UI served against a simulated localhost API, visibly labelled SIMULATED API / NO PHYSICAL ESP32. Fixture values are not physical measurements. No hardware connection, port probing, upload, sampling, energization or demonstrated prototype is claimed. Waveforms, current, contacts, pixels, motion, mechanics, STOP/cache/worker latency and heap/stack watermarks remain physical qualification work.
