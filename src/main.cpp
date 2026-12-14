#include <Arduino.h>
#include <esp_arduino_version.h>
#include <esp_system.h>
#include <esp32s3/spiram.h>

#include "app_config.h"
#include "features/e2_hallway/e2_hallway.h"
#include "features/m2_lighting/m2_lighting.h"
#include "features/m6_curtains/m6_curtains.h"
#include "gpio_config.h"

#if !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "This foundation requires an ESP32-S3 target"
#endif
#if !defined(BOARD_HAS_PSRAM)
#error "N8R8 requires the PSRAM build configuration"
#endif

namespace {
uint32_t lastHeartbeatMs = 0;
e2::Hallway hallway;
m2::Lighting roomLighting;
m6::Curtains curtains;

void printStartupDiagnostics() {
    // Arduino's getPsramSize() reports allocator totals, which exclude overhead.
    // Read chip capacity only after the core confirms PSRAM initialization.
    const uint32_t psramBytes = psramFound() ? esp_spiram_get_size() : 0;
    Serial.printf("\n=== %s ===\n", app_config::kProjectName);
    Serial.printf("Firmware: %s | Round 4 M6 curtain logic\n", app_config::kVersion);
    Serial.printf("Chip: %s rev %u | cores: %u | CPU: %u MHz\n",
                  ESP.getChipModel(), static_cast<unsigned>(ESP.getChipRevision()),
                  static_cast<unsigned>(ESP.getChipCores()),
                  static_cast<unsigned>(ESP.getCpuFreqMHz()));
    Serial.printf("Arduino: %u.%u.%u | ESP-IDF: %s | reset reason: %d\n",
                  static_cast<unsigned>(ESP_ARDUINO_VERSION_MAJOR),
                  static_cast<unsigned>(ESP_ARDUINO_VERSION_MINOR),
                  static_cast<unsigned>(ESP_ARDUINO_VERSION_PATCH), ESP.getSdkVersion(),
                  static_cast<int>(esp_reset_reason()));
    Serial.printf("Flash detected: %u bytes | expected: %u | clock: %u Hz\n",
                  static_cast<unsigned>(ESP.getFlashChipSize()),
                  static_cast<unsigned>(app_config::kExpectedFlashBytes),
                  static_cast<unsigned>(ESP.getFlashChipSpeed()));
    Serial.printf("PSRAM chip capacity: %u bytes | expected: %u\n",
                  static_cast<unsigned>(psramBytes),
                  static_cast<unsigned>(app_config::kExpectedPsramBytes));
    Serial.printf("Free heap: %u bytes | free PSRAM: %u bytes\n",
                  static_cast<unsigned>(ESP.getFreeHeap()),
                  static_cast<unsigned>(ESP.getFreePsram()));
    if (ESP.getFlashChipSize() != app_config::kExpectedFlashBytes ||
        psramBytes != app_config::kExpectedPsramBytes) {
        Serial.println("WARNING: memory mismatch; inspect board markings and configuration.");
    }
    Serial.printf("Provisional PIR GPIOs: E2=%u, M2=%u; separate physical devices required.\n",
                  static_cast<unsigned>(board_pins::kE2Pir),
                  static_cast<unsigned>(board_pins::kM2Pir));
    Serial.printf("E2 hardware I/O: %s | M2/M6 outputs inhibited; networking deferred.\n",
                  hallway.hardwareIoEnabled() ? "enabled" : "disabled pending wiring review");
    Serial.printf("M2 sensor reads: %s | relay/strip physical state: unknown\n",
                  roomLighting.sensorReadingsEnabled() ? "enabled" : "disabled");
}
}  // namespace

void setup() {
    Serial.begin(app_config::kSerialBaud);
    // No wait for a serial client. E2 keeps its GPIOs untouched while I/O is disabled.
    printStartupDiagnostics();
    lastHeartbeatMs = millis();
    hallway.begin(lastHeartbeatMs);
    roomLighting.begin(lastHeartbeatMs);
    curtains.begin(lastHeartbeatMs);
}

void loop() {
    const uint32_t nowMs = millis();
    hallway.update(nowMs);
    roomLighting.update(nowMs);
    curtains.update(nowMs);
    // Future: poll reviewed network services in bounded steps using nowMs.
    // E2 must remain local; network callbacks must not drive actuators directly.

    // Unsigned subtraction remains valid when millis() rolls over.
    if (static_cast<uint32_t>(nowMs - lastHeartbeatMs) >=
        app_config::kHeartbeatIntervalMs) {
        char message[96];
        const int length = snprintf(message, sizeof(message),
                                    "[health] uptime_ms=%lu free_heap=%u\n",
                                    static_cast<unsigned long>(nowMs),
                                    static_cast<unsigned>(ESP.getFreeHeap()));
        // Avoid waiting for UART space during normal cooperative loop service.
        if (length > 0 && length < static_cast<int>(sizeof(message)) &&
            Serial.availableForWrite() >= length) {
            Serial.write(reinterpret_cast<const uint8_t*>(message), length);
            lastHeartbeatMs = nowMs;
        }
    }
}
