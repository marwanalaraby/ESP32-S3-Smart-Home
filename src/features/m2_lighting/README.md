# M2 - remote lighting control

Round 3 implements production manual/automatic logic, gated sensor polling and inhibited relay/RGB output boundaries. See `docs/m2-implementation.md` for API, defaults, precedence and verification.

Own GPIO6 PIR and GPIO1 LDR independently of E2 GPIO4. Keep requested/computed lighting separate from physical outputs, which remain Unknown. Manual settings are protected; Automatic requires valid calibrated darkness and fresh motion. Schedule events require Automatic mode and trusted time and cannot bypass sensor constraints.

Sensor reads and relay/strip hardware remain disabled in `include/m2_hardware_config.h`; actual relay and RGB electrical drivers are deferred. The output boundary makes no GPIO, buffer or strip-library calls. No Wi-Fi, web server, NTP or scheduling service is implemented. Confirm the RBS16464 circuit, carrier, sensor calibration and strip electrical path before any later physical activation.
