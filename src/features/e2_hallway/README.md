# E2 - motion-activated hallway light

Implemented in Round 2: pure C++ timing/state logic plus a bounded Arduino GPIO adapter. See `docs/e2-testing.md` for the actual 22 passing host cases and physical-test limits.

Own the dedicated E2 HC-SR501 input on provisional GPIO4 and one white LED/resistor output on GPIO5. M2's separate physical PIR is reserved on GPIO6. Use the centralized GPIO header; never merge their readings or state. The core has no Wi-Fi dependency.

Configuration in `include/e2_config.h` defaults to 10 seconds inactivity, 60 seconds ignored warm-up and **hardware I/O disabled**. Each accepted HIGH keeps the LED on and refreshes the timestamp; LOW expires at the timeout measured from the last HIGH. `begin()`/`update()` are integrated in `src/main.cpp`. Before enabling I/O or flashing, confirm carrier/pinout, PIR voltage and the single-LED resistor circuit under an approved physical-test procedure. No hardware has been tested.
