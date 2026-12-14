#pragma once

#include "m6_bh1750.h"
#include "m6_inputs.h"
#include "m6_logic.h"
#include "m6_motor.h"

namespace m6 {
class Curtains {
public:
    void begin(std::uint32_t nowMs);
    void update(std::uint32_t nowMs);
    CurtainLogic& control() { return logic_; }
    const Status& status() const { return logic_.status(); }
    const MotorOutputStatus& outputStatus() const { return output_.status(); }
    const BhStatus& lightAcquisitionStatus() const { return bh1750_.status(); }
private:
    bool serviceLight(std::uint32_t nowMs, std::uint32_t& completedAtMs);
    void reportStatus();
    CurtainLogic logic_;
    LimitInputs limits_;
    LightInputs light_;
    Bh1750Protocol bh1750_;
    StepPlanner planner_;
    InhibitedMotor output_;
    std::uint32_t lastLimitsMs_ = 0;
    int lastReport_ = -1;
};
}  // namespace m6
