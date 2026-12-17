#pragma once

#include <cstdint>
#include "../src/hardware/qualification.h"

namespace m2_hardware_config {
// Sensor pinout/voltages and LDR polarity still require physical verification.
constexpr bool kSensorReadingsEnabled = false;
constexpr bool kRelayHardwareEnabled = false;
constexpr bool kStripHardwareEnabled = false;
constexpr std::uint8_t kStripPixelCount = hardware::rgb::kConfiguredPixels;
// Owned low-trigger module through TWO external NPN sinks, not direct GPIO.
constexpr hardware::RelayInterface kRelayInterface = hardware::RelayInterface::Rbs16464NpnSink;

// S2B implements real output drivers; electrical commissioning is still required.
// Implemented drivers remain default-disabled and require a reviewed profile.
static_assert(!kRelayHardwareEnabled && !kStripHardwareEnabled,
              "Physical outputs remain disabled until electrical commissioning");
} // namespace m2_hardware_config
