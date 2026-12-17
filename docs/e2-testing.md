## S2B E2 electrical contract

The 22 E2 logic cases and default-disabled adapter tests remain. GPIO5 HIGH controls five LEDs through an IRLML2502 candidate with a 330-ohm gate resistor and 100k pulldown; each LED has its own 330-ohm resistor. Hardware I/O additionally requires immutable PIR/LED qualification. All gates and default qualification deny activation. Networking and persistent timeout settings are implemented. No physical LED/PIR test occurred.

## Retained design details / historical round evidence


# E2 implementation and software test record

December 13, 2026. **Implemented and compiled; 22 host logic tests passed. No physical PIR, LED, GPIO or ESP32 execution has been tested.** This does not mark the university E2 hardware requirement complete.

## Files and lifecycle

- `include/e2_config.h`: 10,000 ms inactivity default, 60,000 ms warm-up default and the false hardware-I/O enable flag.
- `src/features/e2_hallway/e2_logic.h/.cpp`: the actual pure C++ state component, used by firmware and host tests.
- `src/features/e2_hallway/e2_hallway.h/.cpp`: bounded Arduino input, LED-output and diagnostic adapter.
- `src/main.cpp`: creates the module, calls `begin()` after serial startup and calls `update(nowMs)` before the unchanged heartbeat service.
- `tests/test_e2_logic.cpp` and `tools/run_host_tests.py`: standalone native tests with no Arduino or network simulation.

Default `kHardwareIoEnabled=false` leaves **all feature GPIOs untouched**, including PIR reads and LED configuration. The complete adapter is present and compiled. With I/O disabled, its state logic receives LOW and logs `io=disabled`; this is not a measured no-motion reading. A future status page must show this enable/validity context beside logic status. Enable E2 I/O only in a later reviewed board/wiring test; no flashing or enabling occurred in Round 2.

When later enabled, `begin()` preloads LED LOW before OUTPUT mode and selects the dedicated E2 PIR input pulldown. `update()` reads only GPIO4 and applies LED transitions only to GPIO5. It never initializes the second PIR, relay, strip, I2C or motor pins. Firmware cannot guarantee the LED's state before it starts; reset glitches are documented in [GPIO mapping](gpio-map.md) and [electrical review](electrical-safety.md).

## Defined behavior

The 10-second timeout is a user-requested engineering default, not a number in the university specification. The 60-second ignore interval is an engineering warm-up default for an uncharacterized HC-SR501. Tune it after real sensor characterization; firmware cannot detect when an independently powered sensor has actually stabilized.

1. A default/uninitialized component is OFF. Every `begin()` resets accepted motion and light OFF.
2. During warm-up, ignore HIGH and LOW samples. Do not retain startup motion for later replay.
3. At exactly the warm-up deadline, become Ready and process the current sample. A HIGH already present at that point is accepted; no new rising edge is required.
4. Every accepted HIGH turns/keeps the light ON and refreshes the last-HIGH timestamp. This handles long PIR pulses and continuous HIGH without timeout flicker.
5. On LOW, keep the light ON until `uint32_t(nowMs - lastHighMs) >= timeoutMs`, then switch OFF. New HIGH at the old deadline wins and extends the interval.
6. Timeout changes retain the last-HIGH timestamp and affect the next update. Invalid requests leave the current valid configuration intact. Reinitialization with invalid configuration instead fails to Uninitialized/OFF.

The timeout starts at the **last sampled HIGH**, not the first LOW. It therefore includes the PIR's own HIGH hold/retrigger period plus approximately the software timeout after it falls. Physical expiry observation has normal loop-sampling uncertainty. There is no separate pulse-width qualification: a digital HIGH after warm-up is the accepted software signal. A stuck-HIGH sensor keeps the light ON; identifying that fault would require additional policy and physical characterization.

Elapsed timing uses unsigned subtraction across `millis()` rollover. Timeout range is 1..2,147,483,647 ms; warm-up range is 0..2,147,483,647 ms. Regular polling is required; the code does not reconstruct time after a full unobserved 32-bit clock cycle. Zero is a valid activity timestamp, not an unused sentinel.

The core has no GPIO, Arduino, Wi-Fi, wall-clock, heap allocation or logging dependency. The adapter reports phase/light changes only and checks UART capacity before a bounded write. If serial is busy it coalesces to the latest state instead of delaying control. The existing five-second heartbeat remains.

## Actual host run

From the repository root:

```powershell
python tools/run_host_tests.py
```

Result: **exit 0; 22 passed, 0 failed** using the already installed MSVC x64 compiler **19.51.36263**. Strict flags: `/std:c++14 /permissive- /W4 /WX /EHsc`; MSVC does not offer a C++11 selector. Firmware compiles the same core under its unchanged GNU C++11 configuration. The runner also supports an existing GNU/Clang compiler with C++11 and strict warnings. No tool was installed; MSVC activation is limited to child processes. Generated files stay in ignored `.pio/host-tests/`.

| Actual named case | Result |
| --- | --- |
| Startup and update before initialization remain OFF | PASS |
| No motion remains OFF beyond timeout | PASS |
| Motion ON and exact inactivity deadline OFF | PASS |
| Repeated motion extends timeout and can restart | PASS |
| Continuous HIGH remains ON beyond multiple timeouts | PASS |
| HIGH at old deadline refreshes without turning OFF | PASS |
| Motion timestamp zero is valid | PASS |
| Warm-up ignores pulses without carrying motion forward | PASS |
| Warm-up accepts current HIGH at exact expiry | PASS |
| Inactivity timeout crosses millis rollover | PASS |
| Warm-up crosses millis rollover | PASS |
| Repeated HIGH across rollover refreshes timeout | PASS |
| Begin again resets active light and warm-up | PASS |
| Invalid begin clears active state and remains uninitialized | PASS |
| Minimum timeout and zero warm-up accepted | PASS |
| Maximum timeout accepted at exact boundary | PASS |
| Maximum warm-up accepted at exact boundary | PASS |
| Extending timeout retains last HIGH timestamp | PASS |
| Shortening timeout applies on next update | PASS |
| Invalid timeout change preserves configuration and state | PASS |
| Timeout can change during warm-up | PASS |
| Instances have independent motion and configuration | PASS |

Wi-Fi independence is evidenced by compiling and linking the actual logic with only standard C++ headers and by the absence of network calls in its integration. There is no artificial Wi-Fi-state variable test or claim of an observed network outage on a board. Independent instances demonstrate absence of shared state; they do not prove that the two physical PIRs are installed.

## Other checks and limits

`python tools/check_gpio_map.py` passed: all 15 assignments are unique, source/document values agree, E2/M2 PIRs differ and reserved resources remain excluded. Firmware compilation also evaluates the GPIO static assertions.

`python -m platformio run -e waveshare_n8r8` passed with exit 0 after correcting an initial namespace collision with ESP-IDF's `gpio_config()` function. The application namespace is now `board_pins`; the map and board configuration were not changed. See [validation](validation.md) for actual sizes and retained Round 1 evidence.

No source-level timing test establishes voltage compatibility, detection range, PIR warm-up duration, physical LED current, UART waveforms or boot/reset output safety. Hardware tests remain pending: identify the carrier and sensor, verify the one-LED resistor circuit, review supply/grounding, then use a separately approved bring-up procedure. Record actual observed timing and independent PIR behavior before accepting E2 as a working prototype feature.
