#pragma once

#include <cstdint>

#include "m6_types.h"

namespace m6 {
struct StepStatus {
    std::uint8_t mask;  // Logical IN1..IN4 request bits, never measured coils.
    bool stepDue;
    bool budgetExhausted;
    bool invalidRequest;
    std::uint32_t logicalSteps;
    Direction direction;
};

// Non-blocking, bounded logical half-step planner. No electrical output exists.
// A run starts on its first active request; its first step waits one interval.
// Repeated requests preserve timing/budget. STOP or energize=false is required
// before reversal or a new run; the FSM separately enforces mechanical settling.
class StepPlanner {
public:
    StepPlanner();
    void begin(std::uint32_t nowMs);
    void update(std::uint32_t nowMs, const MotorRequest& request);
    const StepStatus& status() const { return status_; }

private:
    void stop();
    void reject();
    StepStatus status_;
    bool initialized_;
    bool movementActive_;
    bool havePhase_;
    Direction runDirection_;
    std::uint8_t phase_;
    std::uint32_t lastStepMs_;
    std::uint32_t intervalMs_;
    std::uint32_t maxSteps_;
};

struct MotorOutputStatus {
    bool hardwareEnabled;
    bool driverImplemented;
    bool physicalStateKnown;
    bool transmissionAttempted;
    std::uint8_t lastLogicalMask;
};

// The production output boundary records intent only. It never initializes
// GPIOs, energizes a driver, or reports a known physical ON/OFF state.
class InhibitedMotor {
public:
    InhibitedMotor();
    void begin();
    void apply(const StepStatus& request);
    const MotorOutputStatus& status() const { return status_; }

private:
    MotorOutputStatus status_;
};
}  // namespace m6
