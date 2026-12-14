#pragma once

#include <cstdint>

namespace m2_hardware_config {
// Sensor pinout/voltages and LDR polarity still require physical verification.
constexpr bool kSensorReadingsEnabled = false;
constexpr bool kRelayHardwareEnabled = false;
constexpr bool kStripHardwareEnabled = false;
constexpr std::uint8_t kStripPixelCount = 15;

// Round 3 implements inhibited output boundaries, not guessed electrical drivers.
// A flag alone must never activate an unimplemented or unverified backend.
static_assert(!kRelayHardwareEnabled,
              "Implement and electrically verify the relay backend before enabling it");
static_assert(!kStripHardwareEnabled,
              "Implement and electrically verify the RGB backend before enabling it");
}  // namespace m2_hardware_config
