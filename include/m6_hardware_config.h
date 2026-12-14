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

// The physical driver needs a reviewed motor/power/mechanical implementation.
// A Boolean alone cannot enable coils or initiate homing.
static_assert(!kMotorHardwareEnabled,
              "Implement and validate the physical motor backend before enabling it");
}  // namespace m6_hardware_config
