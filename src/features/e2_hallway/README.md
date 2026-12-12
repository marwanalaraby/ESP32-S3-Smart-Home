# E2 - motion-activated hallway light

Reserved module boundary; no hardware logic is implemented in Round 1.

Own the dedicated E2 HC-SR501 input and hallway LED output. The M2 PIR is a separate physical device and must have separate wiring, GPIO and state. Later use bounded polling with a monotonic millisecond timestamp for motion and a configurable timeout. Local E2 operation must not depend on network availability.

Before implementation: approve GPIOs, LED resistor/current design, PIR warm-up behavior, timeout configuration and retrigger semantics. Add the module initialization and polling calls at the integration points in `src/main.cpp` after review.
