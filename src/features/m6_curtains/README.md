# M6 - smart curtains / blinds

Reserved module boundary; no motor or sensor logic is implemented in Round 1.

Own BH1750 readings, the two mechanical endpoint switches and 28BYJ-48/ULN2003 outputs. Future local control arbitrates ambient light, valid wall-clock schedules and validated dashboard commands. Movement must be a bounded state machine with endpoint checks and a finite motion deadline, not a blocking motor run.

Before implementation: review GPIOs, I2C pull-up voltage, switch wiring/debounce, motor power, travel calibration and homing. Define unknown-position startup, contradictory/missing switch faults, command priority and stop behavior before permitting motion. Add initialization and bounded polling at `src/main.cpp` integration points after review.
