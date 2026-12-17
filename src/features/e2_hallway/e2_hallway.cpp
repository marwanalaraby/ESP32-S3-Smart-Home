#include "e2_hallway.h"

#include <Arduino.h>
#include <cstdio>

#include "e2_config.h"
#include "gpio_config.h"
#include "commissioned_profile.h"

namespace e2 {
bool Hallway::hardwareIoEnabled() const {
    return e2_config::kHardwareIoEnabled && commissioned::profile().identity() && commissioned::profile().e2Pir && commissioned::profile().e2Leds;
}

void Hallway::begin(std::uint32_t nowMs) {
    appliedLightOn_ = false;
    reportedPhase_ = Phase::Uninitialized;
    reportedLightOn_ = false;
    if (hardwareIoEnabled()) {
        // Preload the inactive latch before enabling the output driver.
        // This is not a guarantee about pre-firmware reset glitches.
        digitalWrite(board_pins::kE2Led, LOW);
        pinMode(board_pins::kE2Led, OUTPUT);
        pinMode(board_pins::kE2Pir, INPUT_PULLDOWN);
    }
    logic_.begin(nowMs, {e2_config::kInactivityTimeoutMs, e2_config::kPirWarmupMs});
}

void Hallway::update(std::uint32_t nowMs) {
    const bool high = hardwareIoEnabled() && digitalRead(board_pins::kE2Pir) == HIGH;
    logic_.update(nowMs, high);
    const Status& current = logic_.status();
    if (hardwareIoEnabled() && current.lightOn != appliedLightOn_) {
        digitalWrite(board_pins::kE2Led, current.lightOn ? HIGH : LOW);
        appliedLightOn_ = current.lightOn;
    }

    // Coalesce transitions if serial is busy. No logging wait and no print per motion sample.
    if (current.phase != reportedPhase_ || current.lightOn != reportedLightOn_) {
        char message[112];
        const char* phase = current.phase == Phase::Ready ? "ready" :
                            current.phase == Phase::WarmingUp ? "warming-up" : "uninitialized";
        const int length = snprintf(message, sizeof(message), "[E2] %s light=%s io=%s\n",
                                    phase, current.lightOn ? "ON" : "OFF",
                                    hardwareIoEnabled() ? "enabled" : "disabled");
        if (length > 0 && length < static_cast<int>(sizeof(message)) &&
            Serial.availableForWrite() >= length) {
            Serial.write(reinterpret_cast<const uint8_t*>(message), length);
            reportedPhase_ = current.phase;
            reportedLightOn_ = current.lightOn;
        }
    }
}
}  // namespace e2
