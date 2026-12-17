#include "m2_lighting.h"

#include <Arduino.h>
#include <cstdio>

#include "gpio_config.h"
#include "m2_hardware_config.h"
#include "commissioned_profile.h"
#include "../../hardware/esp_transports.h"

namespace m2 {
bool Lighting::sensorReadingsEnabled() const {
    return m2_hardware_config::kSensorReadingsEnabled && commissioned::profile().identity() && commissioned::profile().m2Sensors;
}

void Lighting::begin(std::uint32_t nowMs) {
    outputs_.attach(&hardware::productionGpio(),&hardware::productionRmt(),arbiter_,hardware::compiledBoard(),commissioned::profile());
    outputs_.begin(nowMs);
    logic_.begin(nowMs, defaultConfig());
    lastPollMs_ = nowMs;
    lastReportedSummary_ = -1;
    if (sensorReadingsEnabled()) {
        // This path requires a later verified wiring/calibration procedure.
        pinMode(board_pins::kM2Pir, INPUT_PULLDOWN);
        pinMode(board_pins::kM2Ldr, INPUT);
        analogReadResolution(12);
        analogSetPinAttenuation(board_pins::kM2Ldr, ADC_11db);
    }
    // Default-denied profiles/gates leave relay/data/OE pins untouched.
}

void Lighting::update(std::uint32_t nowMs) {
    if (static_cast<std::uint32_t>(nowMs - lastPollMs_) >=
        logic_.config().sensorPollIntervalMs) {
        lastPollMs_ = nowMs;
        SensorFrame frame = {false, false, false, -1};
        if (sensorReadingsEnabled()) {
            frame.pirAvailable = true;
            frame.pirHigh = digitalRead(board_pins::kM2Pir) == HIGH;
            frame.rawLight = analogRead(board_pins::kM2Ldr);
            frame.ldrAvailable = frame.rawLight >= 0 && frame.rawLight <= 4095;
        }
        // Disabled hardware remains unavailable, never a fabricated dark/LOW sample.
        logic_.ingestSensors(nowMs, frame);
    }
    logic_.tick(nowMs);
    outputs_.apply(logic_.status().computed,nowMs);
    reportStatus();
}

void Lighting::reportStatus() {
    const CoreStatus& current = logic_.status();
    const int summary = (current.mode == Mode::Automatic ? 1 : 0) |
        (current.pirValid ? 2 : 0) | (current.ldrValid ? 4 : 0) |
        (current.computed.relay1On ? 8 : 0) | (current.computed.relay2On ? 16 : 0) |
        (current.computed.stripOn ? 32 : 0) |
        (current.scheduleSuspended ? 64 : 0) |
        (static_cast<int>(current.ambientLight) << 7) |
        (current.motionHigh ? 512 : 0) | (current.motionHeld ? 1024 : 0);
    if (summary == lastReportedSummary_) {
        return;
    }
    char message[112];
    const int length = snprintf(message, sizeof(message),
        "[M2] %s PIR=%s motion=%u/%u LDR=%s computed=%u%u/%u physical=unknown\n",
        current.mode == Mode::Manual ? "manual" : "auto",
        current.pirValid ? "valid" : "unavailable",
        current.motionHigh ? 1U : 0U, current.motionHeld ? 1U : 0U,
        current.ambientLight == AmbientLight::Dark ? "dark" :
            current.ambientLight == AmbientLight::Bright ? "bright" : "unknown",
        current.computed.relay1On ? 1U : 0U,
        current.computed.relay2On ? 1U : 0U, current.computed.stripOn ? 1U : 0U);
    if (length > 0 && length < static_cast<int>(sizeof(message)) &&
        Serial.availableForWrite() >= length) {
        Serial.write(reinterpret_cast<const uint8_t*>(message), length);
        lastReportedSummary_ = summary;
    }
}
}  // namespace m2
