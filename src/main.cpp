#include <Arduino.h>
#include <esp_arduino_version.h>
#include <esp_system.h>
#include <esp32s3/spiram.h>
#include <esp_timer.h>

#include "app_config.h"
#include "features/e2_hallway/e2_hallway.h"
#include "features/m2_lighting/m2_lighting.h"
#include "features/m6_curtains/m6_curtains.h"
#include "gpio_config.h"
#include "target_contract.h"
#include "nvs_startup_policy.h"
#include "network/network_service.h"

#if !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "This foundation requires an ESP32-S3 target"
#endif
#if !defined(BOARD_HAS_PSRAM)
#error "Both supported targets require the PSRAM build configuration"
#endif
#if !defined(SMART_HOME_TARGET_NANO) && !defined(SMART_HOME_TARGET_LEGACY_N8R8)
#error "Select the explicit Nano or legacy project target"
#endif

namespace {
uint32_t lastHeartbeatMs = 0;
e2::Hallway hallway;
m2::Lighting roomLighting;
m6::Curtains curtains;
dashboard::NetworkService network;
services::Services systemServices;
hardware::ResourceArbiter resources;
uint32_t lastStatusMs = 0;

void printStartupDiagnostics() {
    // Arduino's getPsramSize() reports allocator totals, which exclude overhead.
    // Read chip capacity only after the core confirms PSRAM initialization.
    const uint32_t psramBytes = psramFound() ? esp_spiram_get_size() : 0;
    Serial.printf("\n=== %s ===\n", app_config::kProjectName);
    Serial.printf("Firmware: %s | S2B default-denied production drivers\n", app_config::kVersion);
    Serial.printf("Board profile: %s | GPIO API: native numbers\n",board_profile::kName);
    Serial.printf("NVS init result: %d | automatic error-triggered formatting blocked\n",
                  startup_storage::observedInitializationResult());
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
    Serial.printf("PIR GPIOs: E2=%u (A3), M2=%u (D3); separate physical devices required.\n",
                  static_cast<unsigned>(board_pins::kE2Pir),
                  static_cast<unsigned>(board_pins::kM2Pir));
    Serial.printf("E2 hardware I/O: %s | M2/M6 drivers implemented; physical activation disabled; network configured locally.\n",
                  hallway.hardwareIoEnabled() ? "enabled" : "disabled pending wiring review");
    Serial.printf("M2 sensor reads: %s | relay/strip physical state: unknown\n",
                  roomLighting.sensorReadingsEnabled() ? "enabled" : "disabled");
}
}  // namespace

void setup() {
    Serial.begin(app_config::kSerialBaud);
#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0); // Missing/slow USB clients must not stall controllers.
#endif
    // No wait for a serial client. E2 keeps its GPIOs untouched while I/O is disabled.
    printStartupDiagnostics();
    lastHeartbeatMs = millis();
    resources.begin(1,lastHeartbeatMs);
    roomLighting.attachArbiter(&resources);curtains.attachArbiter(&resources);systemServices.attachArbiter(&resources);
    hallway.begin(lastHeartbeatMs);
    roomLighting.begin(lastHeartbeatMs);
    curtains.begin(lastHeartbeatMs);
    systemServices.begin();
    network.begin(&systemServices);
}

void loop() {
    const uint32_t nowMs = millis();
    resources.poll(nowMs);
    dashboard::Pending command;
    bool haveCommand=network.take(millis(),command) && network.current(command);
    if(haveCommand && dashboard::isStop(command.command)) {
        systemServices.cancelCurtains();
        const auto result=dashboard::dispatch(command.command,millis(),hallway,roomLighting.control(),curtains.control());
        network.finish(command,result);
        curtains.update(millis());
        haveCommand=false;
    }
    hallway.update(millis());
    roomLighting.update(millis());
    curtains.update(millis());
    const auto monotonicMs=static_cast<uint64_t>(esp_timer_get_time())/1000U;
    systemServices.network(network.linkUp(),network.observedRevision());
    systemServices.update(millis(),monotonicMs,curtains.status().motor.energize);
    // The loop is the only controller owner. Network tasks only enqueue/copy;
    // shared access here is always zero-wait. Recheck epoch at dispatch start.
    if (haveCommand && network.current(command)) {
        if (dashboard::isStop(command.command)) systemServices.cancelCurtains();
        const auto result = dashboard::dispatch(command.command, millis(), hallway,
                                                roomLighting.control(), curtains.control());
        network.finish(command, result);
        // Apply controller STOP/changed intent through existing owners before
        // snapshot work. Never duplicate actuator logic in the network layer.
        hallway.update(millis()); roomLighting.update(millis()); curtains.update(millis());
    }
    systemServices.control().apply(millis(),static_cast<uint64_t>(esp_timer_get_time())/1000U,
                                   hallway,roomLighting.control(),curtains.control());
    const uint32_t statusMs = millis();
    if (static_cast<uint32_t>(statusMs - lastStatusMs) >= 250) {
        lastStatusMs = statusMs;
        dashboard::Snapshot snapshot = {};
        snapshot.firmware = app_config::kVersion;
        snapshot.resourceState=resources.name();
        const auto clock=systemServices.control().time(static_cast<uint64_t>(esp_timer_get_time())/1000U);
        snapshot.civilClock=&clock;
        snapshot.uptimeMs = static_cast<uint64_t>(esp_timer_get_time()) / 1000U;
        snapshot.freeHeap = ESP.getFreeHeap(); snapshot.freePsram = ESP.getFreePsram();
        snapshot.hallway = hallway.status(); snapshot.hallwayTimeout = hallway.timeoutMs();
        snapshot.hallwayHardware = hallway.hardwareIoEnabled();
        snapshot.lighting = roomLighting.status(); snapshot.lightingConfig = roomLighting.control().config();
        snapshot.lightingOutput = roomLighting.outputStatus();
        snapshot.curtains = curtains.status(); snapshot.motorOutput = curtains.outputStatus();
        network.publish(snapshot);
        systemServices.readiness(roomLighting.status(),curtains.status());
        systemServices.publish(millis(),static_cast<uint64_t>(esp_timer_get_time())/1000U);
    }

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
