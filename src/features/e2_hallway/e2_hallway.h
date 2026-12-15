#pragma once

#include "e2_logic.h"

namespace e2 {
class Hallway {
public:
    void begin(std::uint32_t nowMs);
    void update(std::uint32_t nowMs);
    const Status& status() const { return logic_.status(); }
    bool hardwareIoEnabled() const;
    // Future command handlers may validate a timeout without owning LED GPIOs.
    bool setTimeoutMs(std::uint32_t timeoutMs) { return logic_.setTimeoutMs(timeoutMs); }
    std::uint32_t timeoutMs() const { return logic_.timeoutMs(); }

private:
    HallwayLogic logic_;
    bool appliedLightOn_ = false;
    Phase reportedPhase_ = Phase::Uninitialized;
    bool reportedLightOn_ = false;
};
}  // namespace e2
