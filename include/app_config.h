#pragma once

#include <cstdint>
#include "board_profile.h"

namespace app_config {
constexpr char kProjectName[] = "ESP32-S3 Smart Home";
constexpr char kVersion[] = "0.7.0-round7a";
constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kHeartbeatIntervalMs = 5000;
constexpr uint32_t kExpectedFlashBytes = board_profile::kFlashBytes;
constexpr uint32_t kExpectedPsramBytes = board_profile::kPsramBytes;
static_assert(kHeartbeatIntervalMs > 0 && kHeartbeatIntervalMs < 0x80000000UL,
              "Heartbeat interval must fit rollover-safe elapsed-time arithmetic");
}  // namespace app_config
