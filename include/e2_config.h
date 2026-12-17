#pragma once

#include <cstdint>

namespace e2_config {
// Enable only after the actual board, five-LED MOSFET/resistor and independent PIR wiring are reviewed.
// The full GPIO adapter compiles while this false default leaves all feature pins alone.
constexpr bool kHardwareIoEnabled = false;
constexpr std::uint32_t kInactivityTimeoutMs = 10000;
constexpr std::uint32_t kPirWarmupMs = 60000;
static_assert(kInactivityTimeoutMs > 0 && kInactivityTimeoutMs <= 0x7FFFFFFFUL,
              "E2 timeout must be 1..2147483647 ms");
static_assert(kPirWarmupMs <= 0x7FFFFFFFUL, "E2 warm-up must fit elapsed-time arithmetic");
}  // namespace e2_config
