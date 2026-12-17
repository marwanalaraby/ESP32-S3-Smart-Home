#pragma once

#include <cstdint>

namespace m6_hardware_config {
constexpr bool kBh1750HardwareEnabled = false;
constexpr bool kLimitHardwareEnabled = false;
constexpr bool kMotorHardwareEnabled = false;
constexpr std::uint8_t kBh1750Address = 0x23;
constexpr std::uint32_t kI2cClockHz = 100000;
constexpr std::uint16_t kI2cTimeoutMs = 10;
constexpr std::uint32_t kConversionWaitMs = 180;
constexpr std::uint32_t kRetryBackoffMs = 1000;
constexpr std::uint32_t kLimitPollingMs = 10;

// The implemented driver requires reviewed motor/power/mechanical qualification.
// A Boolean alone cannot enable coils or initiate homing.
// Implementation exists; enabling is a separate reviewed commissioning step.
static_assert(!kMotorHardwareEnabled,
              "Physical motor remains disabled until electrical and mechanical commissioning");
} // namespace m6_hardware_config
