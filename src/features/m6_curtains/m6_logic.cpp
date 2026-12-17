#include "m6_logic.h"

#include <cmath>

namespace {
bool duration(std::uint32_t value) { return value > 0 && value <= 0x7fffffffU; }
bool direction(m6::Direction value) {
    return value == m6::Direction::Stopped || value == m6::Direction::Opening ||
           value == m6::Direction::Closing;
}
bool valid(const m6::Config& c) {
    return duration(c.motionTimeoutMs) && duration(c.homingTimeoutMs) &&
        duration(c.reversalSettlingMs) && duration(c.autoStableMs) &&
        duration(c.minMoveCooldownMs) && duration(c.scheduleMaxAgeMs) &&
        duration(c.stepIntervalMs) && duration(c.maxSteps) &&
        duration(c.limitFreshnessMs) && duration(c.lightFreshnessMs) &&
        std::isfinite(c.closeDarkLux) && std::isfinite(c.openBrightLux) &&
        std::isfinite(c.maxLux) && c.closeDarkLux >= 0 &&
        c.closeDarkLux < c.openBrightLux && c.openBrightLux <= c.maxLux &&
        c.maxLux <= 54612.0F && direction(c.homingDirection);
}
m6::Endpoint target(m6::Direction d) {
    return d == m6::Direction::Opening ? m6::Endpoint::Open : m6::Endpoint::Closed;
}
bool singleOrNeither(m6::Endpoint value) {
    return value == m6::Endpoint::Neither || value == m6::Endpoint::Open ||
           value == m6::Endpoint::Closed;
}
bool consistentLimits(const m6::LimitSnapshot& value) {
    if (!value.debounced) return value.endpoint == m6::Endpoint::Unknown ||
                               value.endpoint == m6::Endpoint::Contradictory;
    return (value.endpoint == m6::Endpoint::Open && value.rawOpen && !value.rawClosed) ||
           (value.endpoint == m6::Endpoint::Closed && !value.rawOpen && value.rawClosed) ||
           (value.endpoint == m6::Endpoint::Neither && !value.rawOpen && !value.rawClosed);
}
}  // namespace

namespace m6 {
Config defaultConfig() {
    // Uncharacterized mechanism: these are bounded planning values, not travel calibration.
    return {30000, 15000, 250, 2000, 5000, 2000, 3, 4096, 250, 3000,
            100.0F, 500.0F, 54612.0F, true, false, Direction::Stopped};
}

CurtainLogic::CurtainLogic()
    : config_(defaultConfig()), status_{}, haveLimits_(false), haveLight_(false),
      haveStopped_(false), haveMoved_(false), awaitingEndpoint_(false),
      dwellActive_(false), dwellMature_(false), settlingComplete_(true),
      cooldownComplete_(true), departedSource_(false), endpointTarget_(Direction::Stopped),
      dwellDirection_(Direction::Stopped), limitsAtMs_(0), lightAtMs_(0),
      startedMs_(0), stoppedMs_(0), dwellStartedMs_(0) {
    status_.mode = Mode::Manual;
    status_.state = State::UnknownPosition;
    status_.position = Endpoint::Unknown;
    status_.motor = {Direction::Stopped, false, config_.stepIntervalMs, config_.maxSteps};
    status_.source = Source::None;
    status_.fault = Fault::None;
    status_.blockReason = BlockReason::Uninitialized;
    status_.lastReject = BlockReason::None;
    status_.limits = {false, false, false, false, false, false, Endpoint::Unknown};
    status_.light = {false, false, false, 0.0F};
}

bool CurtainLogic::begin(std::uint32_t nowMs, Config config) {
    *this = CurtainLogic();
    if (!valid(config)) {
        status_.blockReason = BlockReason::InvalidConfiguration;
        status_.lastReject = status_.blockReason;
        return false;
    }
    config_ = config;
    status_.initialized = true;
    status_.motor = {Direction::Stopped, false, config_.stepIntervalMs, config_.maxSteps};
    limitsAtMs_ = lightAtMs_ = startedMs_ = stoppedMs_ = dwellStartedMs_ = nowMs;
    status_.blockReason = BlockReason::LimitsUnavailable;
    return true;
}

bool CurtainLogic::moving() const { return status_.motor.energize; }
void CurtainLogic::resetDwell() {
    dwellActive_ = false;
    dwellMature_ = false;
    dwellDirection_ = Direction::Stopped;
}
void CurtainLogic::stop(std::uint32_t nowMs, bool hold) {
    if (moving()) {
        haveMoved_ = true;
    }
    status_.motor.direction = Direction::Stopped;
    status_.motor.energize = false;
    status_.source = Source::None;
    status_.stopHold = hold;
    status_.state = status_.fault == Fault::None ? State::Stopped : State::Fault;
    haveStopped_ = true;
    stoppedMs_ = nowMs;
    settlingComplete_ = false;
    cooldownComplete_ = false;
    awaitingEndpoint_ = false;
    resetDwell();
}
void CurtainLogic::latchFault(std::uint32_t nowMs, Fault fault) {
    if (status_.fault == Fault::None) status_.fault = fault;
    stop(nowMs, true);
    status_.position = Endpoint::Unknown;
    status_.blockReason = BlockReason::FaultLatched;
}
Result CurtainLogic::reject(BlockReason reason) {
    status_.blockReason = reason;
    status_.lastReject = reason;
    return Result::Rejected;
}

void CurtainLogic::updateEndpoint() {
    const LimitSnapshot& limits = status_.limits;
    if (moving() || !limits.available || !limits.valid || !limits.fresh || !limits.debounced)
        return;
    if (limits.endpoint == Endpoint::Open || limits.endpoint == Endpoint::Closed) {
        status_.position = limits.endpoint;
        if (awaitingEndpoint_ && limits.endpoint == target(endpointTarget_)) {
            awaitingEndpoint_ = false;
            status_.stopHold = false;
        }
        if (!status_.stopHold) {
            status_.state = limits.endpoint == Endpoint::Open ? State::Open : State::Closed;
        }
    } else if (limits.endpoint == Endpoint::Neither) {
        status_.position = Endpoint::Unknown;
        if (!status_.stopHold) status_.state = State::UnknownPosition;
    }
}

void CurtainLogic::evaluateSafety(std::uint32_t nowMs) {
    if (!status_.initialized) return;
    // Latch completed waits so an old timestamp cannot reinstate them on a later wrap.
    if (haveStopped_ && !settlingComplete_ &&
        static_cast<std::uint32_t>(nowMs - stoppedMs_) >= config_.reversalSettlingMs)
        settlingComplete_ = true;
    if (haveStopped_ && !cooldownComplete_ &&
        static_cast<std::uint32_t>(nowMs - stoppedMs_) >= config_.minMoveCooldownMs)
        cooldownComplete_ = true;
    if (haveLimits_ && static_cast<std::uint32_t>(nowMs - limitsAtMs_) >= config_.limitFreshnessMs)
        haveLimits_ = false;
    if (!haveLimits_) status_.limits.fresh = false;
    if (haveLight_ && static_cast<std::uint32_t>(nowMs - lightAtMs_) >= config_.lightFreshnessMs)
        haveLight_ = false;
    if (!haveLight_) status_.light.fresh = false;

    if (status_.fault != Fault::None) {
        status_.motor = {Direction::Stopped, false, config_.stepIntervalMs, config_.maxSteps};
        status_.state = State::Fault;
        return;
    }
    const LimitSnapshot& limits = status_.limits;
    if (limits.available && limits.fresh &&
        ((limits.rawOpen && limits.rawClosed) || limits.endpoint == Endpoint::Contradictory)) {
        latchFault(nowMs, Fault::ContradictoryLimits);
        return;
    }
    if (limits.available && limits.fresh &&
        (!limits.valid || !consistentLimits(limits))) {
        latchFault(nowMs, Fault::InvalidLimits);
        return;
    }
    if (!limits.available || !limits.fresh || !limits.valid) {
        if (moving()) latchFault(nowMs, Fault::LimitsLost);
        else {
            status_.position = Endpoint::Unknown;
            status_.state = status_.stopHold ? State::Stopped : State::UnknownPosition;
            status_.blockReason = BlockReason::LimitsUnavailable;
        }
        resetDwell();
        return;
    }
    if (moving() && (!status_.driverAvailable || !permission_ || !permission_->motionHeld())) {
        latchFault(nowMs, Fault::DriverLost);
        return;
    }
    if (moving()) {
        const Direction active = status_.motor.direction;
        if ((active == Direction::Opening && limits.rawOpen) ||
            (active == Direction::Closing && limits.rawClosed)) {
            stop(nowMs, true);  // Fast inhibition; confirmation never delays stopping.
            awaitingEndpoint_ = true;
            endpointTarget_ = active;
            status_.position = Endpoint::Unknown;
            updateEndpoint();
            return;
        }
        const bool sourceAsserted = active == Direction::Opening ? limits.rawClosed : limits.rawOpen;
        if (!sourceAsserted) departedSource_ = true;
        else if (departedSource_) {
            latchFault(nowMs, Fault::UnexpectedLimit);
            return;
        }
        const bool home = status_.state == State::Homing;
        const std::uint32_t deadline = home ? config_.homingTimeoutMs : config_.motionTimeoutMs;
        if (static_cast<std::uint32_t>(nowMs - startedMs_) >= deadline) {
            latchFault(nowMs, home ? Fault::HomingTimeout : Fault::MotionTimeout);
            return;
        }
        if (status_.source == Source::Light &&
            (!status_.light.available || !status_.light.valid || !status_.light.fresh)) {
            stop(nowMs, true);
            status_.blockReason = BlockReason::LightUnavailable;
            return;
        }
    }
    updateEndpoint();
}

void CurtainLogic::ingestLimits(std::uint32_t nowMs, LimitSnapshot limits) {
    if (!status_.initialized) return;
    evaluateSafety(nowMs);
    status_.limits = limits;
    haveLimits_ = limits.fresh;
    limitsAtMs_ = nowMs;
    evaluateSafety(nowMs);
}
void CurtainLogic::ingestLight(std::uint32_t nowMs, LightSnapshot light) {
    ingestLight(nowMs,nowMs,light);
}
void CurtainLogic::ingestLight(std::uint32_t nowMs,std::uint32_t acquiredAt,LightSnapshot light) {
    if (!status_.initialized) return;
    evaluateSafety(nowMs);
    const bool wasValid = haveLight_ && status_.light.available && status_.light.valid && status_.light.fresh;
    status_.light = light;
    status_.light.valid = light.valid && std::isfinite(light.lux) &&
                         light.lux >= 0 && light.lux <= config_.maxLux;
    haveLight_ = light.fresh;
    lightAtMs_ = acquiredAt;
    if (!wasValid || !status_.light.available || !status_.light.valid || !status_.light.fresh)
        resetDwell();
    evaluateSafety(nowMs);
}
void CurtainLogic::setDriverAvailable(std::uint32_t nowMs, bool available) {
    if (!status_.initialized) return;
    evaluateSafety(nowMs);
    status_.driverAvailable = available;
    evaluateSafety(nowMs);
}

Result CurtainLogic::requestMovement(std::uint32_t nowMs, Direction requested, Source source, bool home) {
    evaluateSafety(nowMs);
    if (!status_.initialized) return reject(BlockReason::Uninitialized);
    if (status_.fault != Fault::None) return reject(BlockReason::FaultLatched);
    if (!status_.limits.available || !status_.limits.valid || !status_.limits.fresh)
        return reject(BlockReason::LimitsUnavailable);
    if (!status_.limits.debounced) return reject(BlockReason::LimitsUnsettled);
    if (moving()) {
        if (status_.motor.direction == requested) {
            if ((status_.state == State::Homing) != home) return reject(BlockReason::InvalidCommand);
            if (source == Source::Schedule) status_.source = source;
            return Result::Accepted;  // A repeated request never extends startedMs_.
        }
        stop(nowMs, true);
        status_.blockReason = BlockReason::RequiresSettling;
        status_.lastReject = status_.blockReason;
        return Result::RequiresSettling;
    }
    if (status_.position == target(requested)) return Result::AlreadyAtTarget;
    if (!config_.directionVerified) return reject(BlockReason::DirectionUnverified);
    if (!status_.driverAvailable) return reject(BlockReason::DriverUnavailable);
    if (haveStopped_ && !settlingComplete_)
        return reject(BlockReason::RequiresSettling);
    if ((source == Source::Light || source == Source::Schedule) && status_.position == Endpoint::Unknown)
        return reject(BlockReason::HomeRequired);
    if (source != Source::Manual && source != Source::Homing && status_.stopHold)
        return reject(BlockReason::StopHold);
    if (source != Source::Manual && source != Source::Homing && haveMoved_ && !cooldownComplete_)
        return reject(BlockReason::Cooldown);
    if (!permission_ || !permission_->acquireMotion(nowMs)) {
        resetDwell(); return reject(BlockReason::ResourceBusy);
    }
    status_.stopHold = false;
    status_.position = Endpoint::Unknown;
    status_.state = home ? State::Homing :
        requested == Direction::Opening ? State::Opening : State::Closing;
    status_.source = source;
    status_.motor = {requested, true, config_.stepIntervalMs, config_.maxSteps};
    status_.blockReason = BlockReason::None;
    status_.lastReject = BlockReason::None;
    startedMs_ = nowMs;
    departedSource_ = !(requested == Direction::Opening ? status_.limits.rawClosed : status_.limits.rawOpen);
    haveMoved_ = true;
    awaitingEndpoint_ = false;
    return Result::Accepted;
}

Result CurtainLogic::command(std::uint32_t nowMs, Command commandValue) {
    evaluateSafety(nowMs);
    if (!status_.initialized) return reject(BlockReason::Uninitialized);
    if (commandValue == Command::Stop) {
        stop(nowMs, true);
        return Result::Accepted;  // STOP cannot clear a latched fault.
    }
    if (commandValue != Command::Open && commandValue != Command::Close && commandValue != Command::Home)
        return reject(BlockReason::InvalidCommand);
    if (status_.fault != Fault::None) return reject(BlockReason::FaultLatched);
    if (status_.mode != Mode::Manual) return reject(BlockReason::WrongMode);
    if (commandValue == Command::Home) {
        if (config_.homingDirection == Direction::Stopped)
            return reject(BlockReason::HomingDirectionUnconfigured);
        return requestMovement(nowMs, config_.homingDirection, Source::Homing, true);
    }
    return requestMovement(nowMs, commandValue == Command::Open ? Direction::Opening : Direction::Closing,
                           Source::Manual, false);
}

Result CurtainLogic::setMode(std::uint32_t nowMs, Mode mode) {
    evaluateSafety(nowMs);
    if (!status_.initialized) return reject(BlockReason::Uninitialized);
    if (mode != Mode::Manual && mode != Mode::Automatic) return reject(BlockReason::InvalidCommand);
    if (status_.fault != Fault::None) return reject(BlockReason::FaultLatched);
    stop(nowMs, false);
    status_.mode = mode;
    haveLight_ = false;
    status_.light.fresh = false;
    status_.blockReason = BlockReason::None;
    updateEndpoint();
    return Result::Accepted;
}

Result CurtainLogic::clearFault(std::uint32_t nowMs) {
    evaluateSafety(nowMs);
    if (!status_.initialized) return reject(BlockReason::Uninitialized);
    const LimitSnapshot& limits = status_.limits;
    if (!limits.available || !limits.valid || !limits.fresh || !limits.debounced ||
        !singleOrNeither(limits.endpoint) || !consistentLimits(limits) ||
        (limits.rawOpen && limits.rawClosed))
        return reject(BlockReason::LimitsUnavailable);
    if (status_.fault == Fault::DriverLost && !status_.driverAvailable)
        return reject(BlockReason::DriverUnavailable);
    status_.fault = Fault::None;
    stop(nowMs, true);
    status_.position = Endpoint::Unknown;
    updateEndpoint();
    status_.blockReason = BlockReason::StopHold;
    return Result::Accepted;
}

void CurtainLogic::setClockVerified(std::uint32_t nowMs, bool verified) {
    evaluateSafety(nowMs);
    status_.clockVerified = status_.initialized && verified;
    if (!verified && moving() && status_.source == Source::Schedule) {
        stop(nowMs, true);
        status_.blockReason = BlockReason::ClockUnverified;
    }
}
Result CurtainLogic::submitSchedule(std::uint32_t nowMs, ScheduleEvent event) {
    evaluateSafety(nowMs);
    if (!status_.initialized) return reject(BlockReason::Uninitialized);
    if (!status_.clockVerified) return reject(BlockReason::ClockUnverified);
    if ((event.action != Command::Open && event.action != Command::Close) || event.sequence == 0)
        return reject(BlockReason::InvalidSchedule);
    if (event.ageMs > config_.scheduleMaxAgeMs) return reject(BlockReason::StaleSchedule);
    if (event.sequence <= status_.lastScheduleSequence) return reject(BlockReason::DuplicateSchedule);
    // Consume trusted valid event IDs even if a mode/fault/STOP restriction blocks it.
    status_.lastScheduleSequence = event.sequence;
    if (status_.mode != Mode::Automatic) return reject(BlockReason::WrongMode);
    if (status_.fault != Fault::None) return reject(BlockReason::FaultLatched);
    if (status_.stopHold) return reject(BlockReason::StopHold);
    return requestMovement(nowMs, event.action == Command::Open ? Direction::Opening : Direction::Closing,
                           Source::Schedule, false);
}
void CurtainLogic::reportStepBudgetExceeded(std::uint32_t nowMs) {
    evaluateSafety(nowMs);
    if (moving()) latchFault(nowMs, Fault::StepBudgetExceeded);
}

void CurtainLogic::serviceAutomatic(std::uint32_t nowMs) {
    if (status_.mode != Mode::Automatic || status_.stopHold || status_.fault != Fault::None ||
        (moving() && status_.source == Source::Schedule)) return;
    if (!status_.light.available || !status_.light.valid || !status_.light.fresh) {
        resetDwell();
        status_.blockReason = BlockReason::LightUnavailable;
        return;
    }
    if (haveMoved_ && !moving() && !cooldownComplete_) {
        resetDwell();
        status_.blockReason = BlockReason::Cooldown;
        return;
    }
    if (!permission_ || !permission_->canStartMotion()) {
        resetDwell(); status_.blockReason=BlockReason::ResourceBusy; return;
    }
    Direction desired = dwellDirection_;
    if (status_.light.lux >= config_.openBrightLux)
        desired = config_.brightOpens ? Direction::Opening : Direction::Closing;
    else if (status_.light.lux <= config_.closeDarkLux)
        desired = config_.brightOpens ? Direction::Closing : Direction::Opening;
    if (desired == Direction::Stopped) return;
    if (!dwellActive_ || desired != dwellDirection_) {
        dwellDirection_ = desired;
        dwellStartedMs_ = nowMs;
        dwellActive_ = true;
        dwellMature_ = false;
    }
    if (!dwellMature_ && static_cast<std::uint32_t>(nowMs - dwellStartedMs_) >= config_.autoStableMs)
        dwellMature_ = true;
    if (!dwellMature_) return;
    if (!moving() && status_.position == target(desired)) return;
    requestMovement(nowMs, desired, Source::Light, false);
}
void CurtainLogic::tick(std::uint32_t nowMs) {
    evaluateSafety(nowMs);
    if (status_.initialized && status_.fault == Fault::None) serviceAutomatic(nowMs);
}
const Status& CurtainLogic::status() const { return status_; }
const Config& CurtainLogic::config() const { return config_; }
bool CurtainLogic::setAutomaticConfig(std::uint32_t nowMs, float darkLux, float brightLux,
                                      std::uint32_t stableMs, std::uint32_t cooldownMs) {
    evaluateSafety(nowMs);
    if (!status_.initialized) return false;
    Config next=config_;
    next.closeDarkLux=darkLux; next.openBrightLux=brightLux;
    next.autoStableMs=stableMs; next.minMoveCooldownMs=cooldownMs;
    if (!valid(next)) return false;
    if (config_.closeDarkLux==darkLux && config_.openBrightLux==brightLux &&
        config_.autoStableMs==stableMs && config_.minMoveCooldownMs==cooldownMs) return true;
    if (moving() && status_.source==Source::Light) stop(nowMs,true);
    config_=next; resetDwell(); haveLight_=false; status_.light.fresh=false;
    return true;
}

void publishLimits(CurtainLogic& controller, std::uint32_t nowMs,
                   LimitSnapshot sample, bool newAcquisition) {
    if (newAcquisition || (!sample.fresh && controller.status().limits.fresh))
        controller.ingestLimits(nowMs, sample);
}
void publishLight(CurtainLogic& controller, std::uint32_t nowMs,
                  LightSnapshot sample, bool newAcquisition) {
    if (newAcquisition || (!sample.fresh && controller.status().light.fresh))
        controller.ingestLight(nowMs, sample);
}
}  // namespace m6
