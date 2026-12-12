# M2 - remote lighting control

Reserved module boundary; no hardware or network logic is implemented in Round 1.

Own the dedicated M2 HC-SR501, KY-018 LDR, two-channel active-low relay and 15-pixel WS2812B strip. Never reuse the E2 PIR input or state. Future automatic/manual mode logic arbitrates validated dashboard commands and schedule events before applying safe outputs.

Before implementation: review GPIOs and voltages, relay reset/power-up behavior, strip level buffer, light calibration, mode precedence and clock validity. Keep Wi-Fi recovery outside this module; accept commands through an explicit module interface once its required data is known. Add bounded polling through `src/main.cpp`; no blocking sensor waits or relay control in HTTP callbacks.
