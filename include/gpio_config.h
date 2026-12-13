#pragma once

#include <cstddef>
#include <cstdint>

// PROVISIONAL Waveshare N8R8 allocation. Confirm the delivered carrier before I/O.
// GPIO numbers are not physical header position numbers. See docs/gpio-map.md.
namespace board_pins {
constexpr std::uint8_t kE2Pir = 4;
constexpr std::uint8_t kE2Led = 5;
constexpr std::uint8_t kM2Pir = 6;
constexpr std::uint8_t kM2Ldr = 1;
constexpr std::uint8_t kM2Relay1 = 21;
constexpr std::uint8_t kM2Relay2 = 47;
constexpr std::uint8_t kM2StripData = 7;
constexpr std::uint8_t kM6Sda = 8;
constexpr std::uint8_t kM6Scl = 9;
constexpr std::uint8_t kM6MotorIn1 = 10;
constexpr std::uint8_t kM6MotorIn2 = 11;
constexpr std::uint8_t kM6MotorIn3 = 12;
constexpr std::uint8_t kM6MotorIn4 = 13;
constexpr std::uint8_t kM6LimitOpen = 14;
constexpr std::uint8_t kM6LimitClosed = 17;

constexpr std::uint8_t kAssignedPins[] = {
    kE2Pir, kE2Led, kM2Pir, kM2Ldr, kM2Relay1, kM2Relay2, kM2StripData,
    kM6Sda, kM6Scl, kM6MotorIn1, kM6MotorIn2, kM6MotorIn3, kM6MotorIn4,
    kM6LimitOpen, kM6LimitClosed
};
constexpr std::size_t kAssignmentCount = sizeof(kAssignedPins) / sizeof(kAssignedPins[0]);

// C++11 constexpr recursion keeps the existing Arduino compiler configuration.
constexpr bool allowed(std::uint8_t pin) {
    return (pin >= 1 && pin <= 18 && pin != 3 && pin != 15 && pin != 16) ||
           pin == 21 || pin == 47 || pin == 48;
}
constexpr bool differsFromAll(std::uint8_t pin, const std::uint8_t* rest,
                             std::size_t count) {
    return count == 0 || (pin != rest[0] && differsFromAll(pin, rest + 1, count - 1));
}
constexpr bool validAssignments(const std::uint8_t* pins, std::size_t count) {
    return count == 0 || (allowed(pins[0]) && differsFromAll(pins[0], pins + 1, count - 1) &&
                          validAssignments(pins + 1, count - 1));
}
static_assert(kAssignmentCount == 15, "All selected feature signals must be allocated");
static_assert(validAssignments(kAssignedPins, kAssignmentCount),
              "GPIO assignments must be unique and avoid reserved resources");
static_assert(kE2Pir != kM2Pir, "TA condition: the PIRs need distinct GPIOs and devices");
static_assert(kM2Ldr >= 1 && kM2Ldr <= 10, "LDR must stay on ADC1");
}  // namespace board_pins
