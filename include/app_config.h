#pragma once

#include <cstdint>

namespace app_config {
constexpr char kProjectName[] = "ESP32-S3 Smart Home";
constexpr char kVersion[] = "0.6.0-round6";
constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kHeartbeatIntervalMs = 5000;
constexpr uint32_t kExpectedFlashBytes = 8U * 1024U * 1024U;
constexpr uint32_t kExpectedPsramBytes = 8U * 1024U * 1024U;
static_assert(kHeartbeatIntervalMs > 0 && kHeartbeatIntervalMs < 0x80000000UL,
              "Heartbeat interval must fit rollover-safe elapsed-time arithmetic");
}  // namespace app_config
