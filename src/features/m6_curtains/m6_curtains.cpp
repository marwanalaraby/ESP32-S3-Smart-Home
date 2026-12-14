#include "m6_curtains.h"

#include <Arduino.h>
#include <Wire.h>
#include <cstdio>

#include "gpio_config.h"
#include "m6_hardware_config.h"

namespace m6 {
void Curtains::begin(std::uint32_t nowMs) {
    logic_.begin(nowMs, defaultConfig());
    limits_.begin(nowMs, defaultLimitConfig());
    light_.begin(nowMs, defaultLightConfig());
    bh1750_.begin(nowMs, defaultBhConfig(), m6_hardware_config::kBh1750HardwareEnabled);
    planner_.begin(nowMs);
    output_.begin();
    lastLimitsMs_ = nowMs;
    lastReport_ = -1;
    if (m6_hardware_config::kLimitHardwareEnabled) {
        pinMode(board_pins::kM6LimitOpen, INPUT_PULLUP);
        pinMode(board_pins::kM6LimitClosed, INPUT_PULLUP);
    }
    // Neither motor GPIOs nor I2C are initialized here. No boot-time homing.
}

bool Curtains::serviceLight(std::uint32_t nowMs, std::uint32_t& completedAtMs) {
    const BhAction action = bh1750_.next(nowMs);
    if (action.kind != BhActionKind::None) {
        bool ok = false;
        std::uint16_t raw = 0;
        // All Wire operations are inside this physical permission boundary.
        // The bus must have one loop-context owner; Wire mutex waits are not a
        // hard real-time guarantee even with a finite transaction timeout.
        if (m6_hardware_config::kBh1750HardwareEnabled) {
            if (action.kind == BhActionKind::BeginBus) {
                Wire.setTimeOut(m6_hardware_config::kI2cTimeoutMs);
                ok = Wire.begin(board_pins::kM6Sda, board_pins::kM6Scl,
                                m6_hardware_config::kI2cClockHz);
            } else if (action.kind == BhActionKind::WriteCommand) {
                Wire.beginTransmission(m6_hardware_config::kBh1750Address);
                const bool wrote = Wire.write(action.command) == 1;
                const std::uint8_t result = Wire.endTransmission(true);
                ok = wrote && result == 0;
            } else if (action.kind == BhActionKind::ReadSample) {
                const std::size_t count = Wire.requestFrom(
                    m6_hardware_config::kBh1750Address, static_cast<std::size_t>(2), true);
                ok = count == 2 && Wire.available() >= 2;
                if (ok) {
                    const int high = Wire.read();
                    const int low = Wire.read();
                    ok = high >= 0 && low >= 0;
                    if (ok) raw = static_cast<std::uint16_t>((high << 8) | low);
                }
            }
        }
        completedAtMs = millis();
        bh1750_.complete(completedAtMs, ok, raw);
    }
    LightFrame frame;
    if (!bh1750_.takeFrame(frame)) return false;
    light_.ingest(completedAtMs, frame);
    return true;
}

void Curtains::update(std::uint32_t nowMs) {
    bool newLimits = false;
    if (static_cast<std::uint32_t>(nowMs - lastLimitsMs_) >= m6_hardware_config::kLimitPollingMs) {
        lastLimitsMs_ = nowMs;
        LimitFrame frame = {false, false, false, false};
        if (m6_hardware_config::kLimitHardwareEnabled) {
            frame = {true, true, digitalRead(board_pins::kM6LimitOpen) == HIGH,
                                  digitalRead(board_pins::kM6LimitClosed) == HIGH};
        }
        limits_.ingest(nowMs, frame);
        newLimits = true;
    }
    limits_.tick(nowMs);
    // Forward a new limit sample before any bus transaction, preserving its
    // acquisition time and applying fast safety inhibition at the earliest point.
    publishLimits(logic_, nowMs, limits_.status(), newLimits);
    if (!logic_.status().motor.energize) {
        // Clear any retained logical coil request before a possible I2C call.
        planner_.update(nowMs, logic_.status().motor);
        output_.apply(planner_.status());
    }
    std::uint32_t completionMs = nowMs;
    const bool newLight = serviceLight(nowMs, completionMs);
    const std::uint32_t controlMs = millis();
    limits_.tick(controlMs);
    light_.tick(controlMs);
    if (newLight) publishLight(logic_, completionMs, light_.status(), true);
    publishLimits(logic_, controlMs, limits_.status(), false);
    publishLight(logic_, controlMs, light_.status(), false);
    logic_.setDriverAvailable(controlMs, output_.status().hardwareEnabled && output_.status().driverImplemented);
    logic_.tick(controlMs);
    planner_.update(controlMs, logic_.status().motor);
    if (planner_.status().budgetExhausted) {
        logic_.reportStepBudgetExceeded(controlMs);
        planner_.update(controlMs, logic_.status().motor);
    } else if (planner_.status().invalidRequest) {
        logic_.setDriverAvailable(controlMs, false);
        planner_.update(controlMs, logic_.status().motor);
    }
    output_.apply(planner_.status());
    reportStatus();
}

void Curtains::reportStatus() {
    const Status& current = logic_.status();
    const int summary = static_cast<int>(current.state) |
        (static_cast<int>(current.fault) << 4) | (static_cast<int>(current.blockReason) << 8);
    if (summary == lastReport_) return;
    char message[112];
    const int n = snprintf(message, sizeof(message),
        "[M6] state=%u position=%u fault=%u block=%u motor=INHIBITED physical=unknown\n",
        static_cast<unsigned>(current.state), static_cast<unsigned>(current.position),
        static_cast<unsigned>(current.fault), static_cast<unsigned>(current.blockReason));
    if (n > 0 && n < static_cast<int>(sizeof(message)) && Serial.availableForWrite() >= n) {
        Serial.write(reinterpret_cast<const uint8_t*>(message), n);
        lastReport_ = summary;
    }
}
}  // namespace m6
