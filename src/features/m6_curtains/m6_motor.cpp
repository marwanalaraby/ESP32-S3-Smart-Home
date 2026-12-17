#include "m6_motor.h"

#include "m6_hardware_config.h"

namespace {
constexpr std::uint32_t kMaxBound = 0x7fffffffU;
// Candidate half-step requests for logical IN1..IN4. The actual motor/connector
// phase order, direction, current and physical travel have not been verified.
constexpr std::uint8_t kHalfSteps[] = {1, 3, 2, 6, 4, 12, 8, 9};

bool validDirection(m6::Direction direction) {
    return direction == m6::Direction::Stopped ||
           direction == m6::Direction::Opening ||
           direction == m6::Direction::Closing;
}

bool validBound(std::uint32_t value) {
    return value > 0 && value <= kMaxBound;
}
}  // namespace

namespace m6 {
StepPlanner::StepPlanner()
    : status_{0, false, false, false, 0, Direction::Stopped},
      initialized_(false), movementActive_(false), havePhase_(false),
      runDirection_(Direction::Stopped), phase_(0), lastStepMs_(0),
      intervalMs_(0), maxSteps_(0) {}

void StepPlanner::begin(std::uint32_t nowMs) {
    status_ = {0, false, false, false, 0, Direction::Stopped};
    initialized_ = true;
    movementActive_ = false;
    havePhase_ = false;
    runDirection_ = Direction::Stopped;
    phase_ = 0;
    lastStepMs_ = nowMs;
    intervalMs_ = 0;
    maxSteps_ = 0;
}

void StepPlanner::stop() {
    status_.mask = 0;
    status_.stepDue = false;
    status_.budgetExhausted = false;
    status_.invalidRequest = false;
    status_.direction = Direction::Stopped;
    // Keep the last run's count for diagnostics; the next active request resets
    // it. A disabled request is an explicit stop, never an automatic pause.
    movementActive_ = false;
    havePhase_ = false;
    runDirection_ = Direction::Stopped;
    intervalMs_ = 0;
    maxSteps_ = 0;
}

void StepPlanner::reject() {
    status_.mask = 0;
    status_.stepDue = false;
    status_.invalidRequest = true;
    status_.direction = Direction::Stopped;
}

void StepPlanner::update(std::uint32_t nowMs, const MotorRequest& request) {
    status_.stepDue = false;
    if (!validDirection(request.direction)) {
        reject();
        return;
    }
    if (!request.energize || request.direction == Direction::Stopped) {
        // A stop needs no valid stepping parameters and takes effect immediately.
        stop();
        return;
    }
    if (!initialized_ || !validBound(request.stepIntervalMs) ||
        !validBound(request.maxSteps)) {
        reject();
        return;
    }
    if (status_.invalidRequest) {
        // A corrected command alone cannot resume an interrupted run.
        return;
    }
    if (!movementActive_) {
        movementActive_ = true;
        havePhase_ = false;
        runDirection_ = request.direction;
        intervalMs_ = request.stepIntervalMs;
        maxSteps_ = request.maxSteps;
        lastStepMs_ = nowMs;
        status_.logicalSteps = 0;
        status_.budgetExhausted = false;
        status_.mask = 0;
        status_.direction = runDirection_;
        return;
    }
    if (request.direction != runDirection_ ||
        request.stepIntervalMs != intervalMs_ || request.maxSteps != maxSteps_) {
        // Mechanical settling belongs to the curtain FSM. This layer additionally
        // rejects reversal/configuration changes without an explicit STOP.
        reject();
        return;
    }
    if (status_.logicalSteps >= maxSteps_) {
        // The Nth phase was emitted on the preceding update. Every later call is
        // inhibited, including repeated requests and counter rollover.
        status_.mask = 0;
        status_.budgetExhausted = true;
        status_.direction = Direction::Stopped;
        return;
    }
    if (static_cast<std::uint32_t>(nowMs - lastStepMs_) < intervalMs_) {
        return;
    }

    // Emit at most one phase. Schedule from now, never drain a late-call backlog.
    lastStepMs_ = nowMs;
    if (!havePhase_) {
        phase_ = runDirection_ == Direction::Opening ? 0U : 7U;
        havePhase_ = true;
    } else {
        phase_ = static_cast<std::uint8_t>((phase_ +
            (runDirection_ == Direction::Opening ? 1U : 7U)) & 7U);
    }
    status_.mask = kHalfSteps[phase_];
    status_.stepDue = true;
    status_.direction = runDirection_;
    ++status_.logicalSteps;
}


MotorOutputs::MotorOutputs(){begin();}
void MotorOutputs::attach(hardware::GpioTransport* io,hardware::ResourceArbiter* a,hardware::Board b,const hardware::Qualification& q){io_=io;arbiter_=a;board_=b;qualification_=&q;}
void MotorOutputs::begin(){
    status_={};status_.driverImplemented=true;status_.driverCompiled=true;
    driver_.begin(io_,m6_hardware_config::kMotorHardwareEnabled,board_,*qualification_);
    status_.hardwareEnabled=m6_hardware_config::kMotorHardwareEnabled && driver_.state()==hardware::DriverState::Ready;
    status_.qualified=qualification_->motorReady();status_.transportState=driver_.state();
}
void MotorOutputs::apply(const StepStatus& request,std::uint32_t now){
    status_.lastLogicalMask=request.mask;
    if(qualification_->revoked)driver_.revoke();
    hardware::MotorCommand c;c.mask=request.mask;c.stepDue=request.stepDue;c.logicalSteps=request.logicalSteps;
    c.stop=request.direction==Direction::Stopped || request.mask==0;
    c.fault=request.invalidRequest || request.budgetExhausted;c.opening=request.direction==Direction::Opening;
    driver_.apply(c,arbiter_,now);
    status_.transmissionAttempted=driver_.attempted();status_.transportState=driver_.state();
}
} // namespace m6
