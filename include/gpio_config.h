#pragma once

#include <cstddef>
#include <cstdint>
#include "board_profile.h"

// Waveshare Nano-M header allocation, schematic-reviewed but NOT wire-tested.
// Every value is a native ESP32 GPIO. See docs/gpio-map.md for printed labels.
#if defined(BOARD_HAS_PIN_REMAP) && !defined(BOARD_USES_HW_GPIO_NUMBERS)
#error "Smart Home pins require native GPIO numbering, not Nano Arduino indices"
#endif
namespace board_pins {
constexpr std::uint8_t kE2Pir = 4;
constexpr std::uint8_t kE2Led = 5;
constexpr std::uint8_t kM2Pir = 6;
constexpr std::uint8_t kM2Ldr = 1;
constexpr std::uint8_t kM2Relay1 = 21;
constexpr std::uint8_t kM2Relay2 = 47;
constexpr std::uint8_t kM2StripData = 7;
constexpr std::uint8_t kM2StripEnable = 38;
constexpr std::uint8_t kM6Sda = 11;
constexpr std::uint8_t kM6Scl = 12;
constexpr std::uint8_t kM6MotorIn1 = 8;
constexpr std::uint8_t kM6MotorIn2 = 9;
constexpr std::uint8_t kM6MotorIn3 = 10;
constexpr std::uint8_t kM6MotorIn4 = 17;
constexpr std::uint8_t kM6LimitOpen = 13;
constexpr std::uint8_t kM6LimitClosed = 14;

constexpr std::uint8_t kAssignedPins[] = {
    kE2Pir, kE2Led, kM2Pir, kM2Ldr, kM2Relay1, kM2Relay2, kM2StripData, kM2StripEnable,
    kM6Sda, kM6Scl, kM6MotorIn1, kM6MotorIn2, kM6MotorIn3, kM6MotorIn4,
    kM6LimitOpen, kM6LimitClosed
};
constexpr std::size_t kAssignmentCount = sizeof(kAssignedPins) / sizeof(kAssignedPins[0]);

// C++11 constexpr recursion keeps the existing Arduino compiler configuration.
constexpr bool allowed(std::uint8_t pin) {
    return nano_board::projectAllowed(pin);
}
constexpr bool differsFromAll(std::uint8_t pin, const std::uint8_t* rest,
                             std::size_t count) {
    return count == 0 || (pin != rest[0] && differsFromAll(pin, rest + 1, count - 1));
}
constexpr bool validAssignments(const std::uint8_t* pins, std::size_t count) {
    return count == 0 || (allowed(pins[0]) && differsFromAll(pins[0], pins + 1, count - 1) &&
                          validAssignments(pins + 1, count - 1));
}
static_assert(kAssignmentCount == 16, "All selected feature signals must be allocated");
static_assert(validAssignments(kAssignedPins, kAssignmentCount),
              "GPIO assignments must be unique and avoid reserved resources");
static_assert(kE2Pir != kM2Pir, "TA condition: the PIRs need distinct GPIOs and devices");
static_assert(nano_board::adc1Channel(kM2Ldr)>=0, "LDR must stay on ADC1");
static_assert(kM6Sda==nano_board::analog(4) && kM6Scl==nano_board::analog(5),
              "Nano I2C must use printed A4/A5 with native GPIO11/12");
}  // namespace board_pins
