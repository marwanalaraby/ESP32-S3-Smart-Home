#pragma once

#include <cstdint>

#include "m6_types.h"
#include "../../hardware/output_drivers.h"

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
    bool driverCompiled,qualified;
    hardware::DriverState transportState;
};

// Production facade executes the real GPIO backend only after gate/profile
// validation. Physical coil/motion feedback remains unknown in all configurations.
class MotorOutputs {
public:
    MotorOutputs();
    void attach(hardware::GpioTransport*,hardware::ResourceArbiter*,hardware::Board,const hardware::Qualification&);
    void begin();
    void apply(const StepStatus& request,std::uint32_t now=0);
    bool released() const { return driver_.released(); }
    bool healthy() const { return driver_.state()==hardware::DriverState::Ready || driver_.state()==hardware::DriverState::Busy; }
    const MotorOutputStatus& status() const { return status_; }

private:
    MotorOutputStatus status_;
    hardware::MotorDriver driver_;
    hardware::GpioTransport* io_=nullptr;
    hardware::ResourceArbiter* arbiter_=nullptr;
    hardware::Board board_=hardware::Board::Unknown;
    const hardware::Qualification* qualification_=&hardware::uncommissioned();
};
}  // namespace m6
