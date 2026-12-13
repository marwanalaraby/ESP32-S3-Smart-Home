#include "e2_logic.h"

namespace {
constexpr std::uint32_t kMaxDurationMs = 0x7fffffffU;

bool validTimeout(std::uint32_t timeoutMs) {
    return timeoutMs > 0 && timeoutMs <= kMaxDurationMs;
}
}  // namespace

namespace e2 {

HallwayLogic::HallwayLogic()
    : status_{Phase::Uninitialized, false, false},
      config_{0, 0},
      warmupStartedMs_(0),
      lastHighMs_(0) {}

bool HallwayLogic::begin(std::uint32_t nowMs, TimingConfig config) {
    status_ = {Phase::Uninitialized, false, false};
    config_ = {0, 0};
    warmupStartedMs_ = nowMs;
    lastHighMs_ = nowMs;
    if (!validTimeout(config.inactivityTimeoutMs) ||
        config.warmupMs > kMaxDurationMs) {
        return false;
    }

    config_ = config;
    status_.phase = config.warmupMs == 0 ? Phase::Ready : Phase::WarmingUp;
    return true;
}

void HallwayLogic::update(std::uint32_t nowMs, bool high) {
    if (status_.phase == Phase::Uninitialized) {
        return;
    }

    if (status_.phase == Phase::WarmingUp) {
        if (static_cast<std::uint32_t>(nowMs - warmupStartedMs_) <
            config_.warmupMs) {
            return;
        }
        status_.phase = Phase::Ready;
    }

    status_.motionHigh = high;
    if (high) {
        // Refresh on every HIGH, not just its edge: sustained motion stays lit.
        lastHighMs_ = nowMs;
        status_.lightOn = true;
    } else if (status_.lightOn &&
               static_cast<std::uint32_t>(nowMs - lastHighMs_) >=
                   config_.inactivityTimeoutMs) {
        status_.lightOn = false;
    }
}

bool HallwayLogic::setTimeoutMs(std::uint32_t timeoutMs) {
    if (status_.phase == Phase::Uninitialized || !validTimeout(timeoutMs)) {
        return false;
    }
    config_.inactivityTimeoutMs = timeoutMs;
    return true;
}

const Status& HallwayLogic::status() const {
    return status_;
}

std::uint32_t HallwayLogic::timeoutMs() const {
    return config_.inactivityTimeoutMs;
}

}  // namespace e2
