#include "m6_curtains.h"

#include <Arduino.h>

#include <cstdio>

#include "gpio_config.h"
#include "m6_hardware_config.h"
#include "commissioned_profile.h"
#include "../../hardware/esp_transports.h"

namespace m6 {
void Curtains::begin(std::uint32_t nowMs) {
    const auto& q=commissioned::profile();
    Config config=defaultConfig();
    if(q.motorReady()){config.directionVerified=true;config.maxSteps=q.maxSteps;config.stepIntervalMs=q.stepIntervalMs;config.motionTimeoutMs=q.timeoutMs;}
    logic_.begin(nowMs,config);
    logic_.bindMovementPermission(arbiter_);
    auto lc=defaultLimitConfig();lc.wiringVerified=q.identity() && q.limits;
    limits_.begin(nowMs,lc);
    light_.begin(nowMs, defaultLightConfig());
    acquisition_.begin(nowMs,&hardware::productionI2c(),m6_hardware_config::kBh1750HardwareEnabled,q);
    planner_.begin(nowMs);
    output_.attach(&hardware::productionGpio(),arbiter_,hardware::compiledBoard(),q);
    output_.begin();
    lastLimitsMs_ = nowMs;
    lastReport_ = -1;
    if (m6_hardware_config::kLimitHardwareEnabled && commissioned::profile().identity() && commissioned::profile().limits) {
        pinMode(board_pins::kM6LimitOpen, INPUT_PULLUP);
        pinMode(board_pins::kM6LimitClosed, INPUT_PULLUP);
    }
    // No Wire SDK call occurs in this loop owner. No boot-time homing.
}

bool Curtains::serviceLight(std::uint32_t nowMs, std::uint32_t& completedAtMs) {
    LightFrame frame;
    if (!acquisition_.poll(nowMs,frame,completedAtMs)) return false;
    light_.ingest(completedAtMs,frame);
    return true;
}

void Curtains::update(std::uint32_t nowMs) {
    bool newLimits = false;
    if (static_cast<std::uint32_t>(nowMs - lastLimitsMs_) >= m6_hardware_config::kLimitPollingMs) {
        lastLimitsMs_ = nowMs;
        LimitFrame frame = {false, false, false, false};
        if (m6_hardware_config::kLimitHardwareEnabled && commissioned::profile().identity() && commissioned::profile().limits) {
            frame = {true, true, digitalRead(board_pins::kM6LimitOpen) == HIGH,
                                  digitalRead(board_pins::kM6LimitClosed) == HIGH};
        }
        limits_.ingest(nowMs, frame);
        newLimits = true;
    }
    limits_.tick(nowMs);
    // Forward a new limit sample before polling asynchronous completions, preserving its
    // acquisition time and applying fast safety inhibition at the earliest point.
    publishLimits(logic_, nowMs, limits_.status(), newLimits);
    if (!logic_.status().motor.energize) {
        // Clear retained coil intent before ordinary acquisition/snapshot work.
        planner_.update(nowMs, logic_.status().motor);
        output_.apply(planner_.status(),nowMs);
    }
    std::uint32_t completionMs = nowMs;
    const bool newLight = serviceLight(nowMs, completionMs);
    const std::uint32_t controlMs = millis();
    limits_.tick(controlMs);
    light_.tick(controlMs);
    if (newLight) logic_.ingestLight(controlMs,completionMs,light_.status());
    publishLimits(logic_, controlMs, limits_.status(), false);
    publishLight(logic_, controlMs, light_.status(), false);
    logic_.setDriverAvailable(controlMs, output_.status().hardwareEnabled && output_.healthy());
    logic_.tick(controlMs);
    planner_.update(controlMs, logic_.status().motor);
    if (planner_.status().budgetExhausted) {
        logic_.reportStepBudgetExceeded(controlMs);
        planner_.update(controlMs, logic_.status().motor);
    } else if (planner_.status().invalidRequest) {
        logic_.setDriverAvailable(controlMs, false);
        planner_.update(controlMs, logic_.status().motor);
    }
    output_.apply(planner_.status(),controlMs);
    if(arbiter_ && arbiter_->motionHeld() && !logic_.status().motor.energize) {
        if(!arbiter_->complete(arbiter_->lease(),output_.released()))arbiter_->quarantine();
    }
    if(output_.status().transportState==hardware::DriverState::Fault)logic_.setDriverAvailable(controlMs,false);
    reportStatus();
}

void Curtains::reportStatus() {
    const Status& current = logic_.status();
    const int summary = static_cast<int>(current.state) |
        (static_cast<int>(current.fault) << 4) | (static_cast<int>(current.blockReason) << 8);
    if (summary == lastReport_) return;
    char message[112];
    const int n = snprintf(message, sizeof(message),
        "[M6] state=%u position=%u fault=%u block=%u motor_gate=disabled_by_default physical=unknown\n",
        static_cast<unsigned>(current.state), static_cast<unsigned>(current.position),
        static_cast<unsigned>(current.fault), static_cast<unsigned>(current.blockReason));
    if (n > 0 && n < static_cast<int>(sizeof(message)) && Serial.availableForWrite() >= n) {
        Serial.write(reinterpret_cast<const uint8_t*>(message), n);
        lastReport_ = summary;
    }
}
}  // namespace m6
