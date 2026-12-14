#include "m6_inputs.h"

#include <cmath>

namespace {
constexpr std::uint32_t kMaxDurationMs = 0x7fffffffU;

bool validDuration(std::uint32_t duration) {
    return duration > 0 && duration <= kMaxDurationMs;
}

bool validLimitConfig(const m6::LimitConfig& config) {
    return config.debounceMs <= kMaxDurationMs &&
           validDuration(config.freshnessMs) &&
           config.freshnessMs >= config.debounceMs;
}

bool validLightConfig(const m6::LightConfig& config) {
    return validDuration(config.samplingIntervalMs) &&
           validDuration(config.freshnessMs) &&
           config.freshnessMs >= config.samplingIntervalMs &&
           std::isfinite(config.maxLux) && config.maxLux > 0.0F;
}

m6::LimitSnapshot emptyLimits() {
    return {false, false, false, false, false, false, m6::Endpoint::Unknown};
}

m6::LightSnapshot emptyLight() {
    return {false, false, false, -1.0F};
}
}  // namespace

namespace m6 {

LimitConfig defaultLimitConfig() {
    return {30, 250, true, true, false};
}

LimitInputs::LimitInputs()
    : config_(defaultLimitConfig()), status_(emptyLimits()),
      initialized_(false), haveFrame_(false), frameValid_(false),
      haveCandidate_(false), candidateOpen_(false), candidateClosed_(false),
      candidateConfirmed_(false), lastFrameMs_(0), candidateSinceMs_(0) {}

bool LimitInputs::begin(std::uint32_t nowMs, LimitConfig config) {
    // A failed reconfiguration must not leave the former valid endpoint alive.
    *this = LimitInputs();
    lastFrameMs_ = nowMs;
    candidateSinceMs_ = nowMs;
    if (!validLimitConfig(config)) return false;
    config_ = config;
    initialized_ = true;
    return true;
}

void LimitInputs::invalidate() {
    haveFrame_ = false;
    frameValid_ = false;
    haveCandidate_ = false;
    candidateConfirmed_ = false;
    status_.fresh = false;
    status_.valid = false;
    status_.rawOpen = false;
    status_.rawClosed = false;
    status_.debounced = false;
    status_.endpoint = Endpoint::Unknown;
}

void LimitInputs::ingest(std::uint32_t nowMs, LimitFrame frame) {
    if (!initialized_) return;
    // A long gap breaks debounce continuity even if the arriving pair matches.
    evaluate(nowMs);
    status_.available = frame.available;
    if (!frame.available || !frame.valid) {
        invalidate();
        return;
    }

    const bool open = frame.openLevel == config_.openActiveHigh;
    const bool closed = frame.closedLevel == config_.closedActiveHigh;
    if (!haveCandidate_ || open != candidateOpen_ || closed != candidateClosed_) {
        haveCandidate_ = true;
        candidateOpen_ = open;
        candidateClosed_ = closed;
        candidateConfirmed_ = false;
        candidateSinceMs_ = nowMs;
    }
    if (static_cast<std::uint32_t>(nowMs - candidateSinceMs_) >= config_.debounceMs) {
        candidateConfirmed_ = true;
    }

    haveFrame_ = true;
    frameValid_ = true;
    lastFrameMs_ = nowMs;
    status_.rawOpen = open;
    status_.rawClosed = closed;
    evaluate(nowMs);
}

void LimitInputs::evaluate(std::uint32_t nowMs) {
    if (!initialized_ || !haveFrame_) return;
    if (static_cast<std::uint32_t>(nowMs - lastFrameMs_) >= config_.freshnessMs) {
        // Expiry is latched. A later uint32 wrap cannot revive the old sample.
        invalidate();
        return;
    }
    status_.fresh = true;
    status_.valid = frameValid_ && config_.wiringVerified;
    status_.debounced = status_.valid && candidateConfirmed_;
    if (status_.rawOpen && status_.rawClosed) {
        // Contradiction is exposed immediately, before stable confirmation.
        status_.endpoint = Endpoint::Contradictory;
    } else if (!status_.debounced) {
        status_.endpoint = Endpoint::Unknown;
    } else if (status_.rawOpen) {
        status_.endpoint = Endpoint::Open;
    } else if (status_.rawClosed) {
        status_.endpoint = Endpoint::Closed;
    } else {
        status_.endpoint = Endpoint::Neither;
    }
}

void LimitInputs::tick(std::uint32_t nowMs) {
    evaluate(nowMs);
}

const LimitSnapshot& LimitInputs::status() const {
    return status_;
}

const LimitConfig& LimitInputs::config() const {
    return config_;
}

LightConfig defaultLightConfig() {
    return {1000, 3000, 54612.0F};
}

LightInputs::LightInputs()
    : config_(defaultLightConfig()), status_(emptyLight()), initialized_(false),
      haveFrame_(false), frameValid_(false), lastFrameMs_(0) {}

bool LightInputs::begin(std::uint32_t nowMs, LightConfig config) {
    *this = LightInputs();
    lastFrameMs_ = nowMs;
    if (!validLightConfig(config)) return false;
    config_ = config;
    initialized_ = true;
    return true;
}

void LightInputs::ingest(std::uint32_t nowMs, LightFrame frame) {
    if (!initialized_) return;
    status_.available = frame.available;
    frameValid_ = frame.available && frame.valid && std::isfinite(frame.lux) &&
                  frame.lux >= 0.0F && frame.lux <= config_.maxLux;
    haveFrame_ = frameValid_;
    lastFrameMs_ = nowMs;
    status_.fresh = frameValid_;
    status_.valid = frameValid_;
    status_.lux = frameValid_ ? frame.lux : -1.0F;
}

void LightInputs::tick(std::uint32_t nowMs) {
    if (!initialized_ || !haveFrame_) return;
    if (static_cast<std::uint32_t>(nowMs - lastFrameMs_) >= config_.freshnessMs) {
        haveFrame_ = false;
        frameValid_ = false;
        status_.fresh = false;
        status_.valid = false;
        status_.lux = -1.0F;
    }
}

const LightSnapshot& LightInputs::status() const {
    return status_;
}

const LightConfig& LightInputs::config() const {
    return config_;
}

bool decodeBh1750Sample(std::uint16_t raw, float& lux) {
    if (raw == 0xffffU) return false;
    lux = static_cast<float>(raw) / 1.2F;
    return true;
}

}  // namespace m6
