#include "m6_bh1750.h"
#include "m6_inputs.h"

namespace {
constexpr std::uint8_t kCommands[] = {0x01, 0x07, 0x42, 0x65, 0x20};
bool bounded(std::uint32_t n) { return n > 0 && n <= 0x7fffffffU; }
}  // namespace

namespace m6 {
BhConfig defaultBhConfig() { return {1000, 180, 1000, 25}; }
Bh1750Protocol::Bh1750Protocol()
    : config_(defaultBhConfig()), status_{false, false, BhPhase::Disabled, BhError::Disabled},
      pending_{BhActionKind::None, 0}, frame_{false, false, -1.0F}, haveFrame_(false),
      commandIndex_(0), waitSinceMs_(0), actionSinceMs_(0) {}

bool Bh1750Protocol::begin(std::uint32_t nowMs, BhConfig config, bool enabled) {
    *this = Bh1750Protocol();
    if (!bounded(config.samplingIntervalMs) || !bounded(config.conversionWaitMs) ||
        config.conversionWaitMs < 180 || !bounded(config.retryBackoffMs) ||
        !bounded(config.operationTimeoutMs)) {
        status_.error = BhError::InvalidConfiguration;
        return false;
    }
    config_ = config;
    status_.enabled = enabled;
    status_.phase = enabled ? BhPhase::BeginBus : BhPhase::Disabled;
    status_.error = enabled ? BhError::None : BhError::Disabled;
    waitSinceMs_ = nowMs;
    frame_ = {false, false, -1.0F};
    haveFrame_ = true;
    return true;
}

void Bh1750Protocol::fail(std::uint32_t nowMs, BhError error, bool available) {
    pending_ = {BhActionKind::None, 0};
    status_.initialized = false;
    status_.phase = BhPhase::Backoff;
    status_.error = error;
    waitSinceMs_ = nowMs;
    frame_ = {available, false, -1.0F};
    haveFrame_ = true;
}

BhAction Bh1750Protocol::next(std::uint32_t nowMs) {
    const BhAction none = {BhActionKind::None, 0};
    if (!status_.enabled) return none;
    if (pending_.kind != BhActionKind::None) {
        if (static_cast<std::uint32_t>(nowMs - actionSinceMs_) >= config_.operationTimeoutMs)
            fail(nowMs, BhError::CompletionTimeout);
        return none;
    }
    if (status_.phase == BhPhase::Backoff) {
        if (static_cast<std::uint32_t>(nowMs - waitSinceMs_) < config_.retryBackoffMs) return none;
        status_.phase = BhPhase::BeginBus;
    }
    if (status_.phase == BhPhase::SamplingWait) {
        if (static_cast<std::uint32_t>(nowMs - waitSinceMs_) < config_.samplingIntervalMs) return none;
        commandIndex_ = 4;  // One-time measurement; MTreg remains explicitly configured.
        status_.phase = BhPhase::Commands;
    }
    if (status_.phase == BhPhase::Converting) {
        if (static_cast<std::uint32_t>(nowMs - waitSinceMs_) < config_.conversionWaitMs) return none;
        status_.phase = BhPhase::Read;
    }
    if (status_.phase == BhPhase::BeginBus) pending_ = {BhActionKind::BeginBus, 0};
    else if (status_.phase == BhPhase::Commands)
        pending_ = {BhActionKind::WriteCommand, kCommands[commandIndex_]};
    else if (status_.phase == BhPhase::Read) pending_ = {BhActionKind::ReadSample, 0};
    if (pending_.kind != BhActionKind::None) actionSinceMs_ = nowMs;
    return pending_;
}

bool Bh1750Protocol::complete(std::uint32_t nowMs, bool success, std::uint16_t raw) {
    const BhAction action = pending_;
    if (action.kind == BhActionKind::None) return false;
    if (static_cast<std::uint32_t>(nowMs - actionSinceMs_) >= config_.operationTimeoutMs) {
        fail(nowMs, BhError::CompletionTimeout);
        return false;
    }
    pending_ = {BhActionKind::None, 0};
    if (!success) {
        fail(nowMs, action.kind == BhActionKind::BeginBus ? BhError::Initialization :
                    action.kind == BhActionKind::WriteCommand ? BhError::Write : BhError::Read);
        return true;
    }
    if (action.kind == BhActionKind::BeginBus) {
        commandIndex_ = 0;
        status_.phase = BhPhase::Commands;
    } else if (action.kind == BhActionKind::WriteCommand) {
        if (commandIndex_ < 4) ++commandIndex_;
        else {
            status_.initialized = true;
            status_.phase = BhPhase::Converting;
            waitSinceMs_ = nowMs;
        }
    } else {
        float lux = -1.0F;
        if (!decodeBh1750Sample(raw, lux)) {
            fail(nowMs, BhError::Saturation, true);
            return true;
        }
        frame_ = {true, true, lux};
        haveFrame_ = true;
        waitSinceMs_ = nowMs;
        status_.phase = BhPhase::SamplingWait;
    }
    status_.error = BhError::None;
    return true;
}

bool Bh1750Protocol::takeFrame(LightFrame& frame) {
    if (!haveFrame_) return false;
    frame = frame_;
    haveFrame_ = false;
    return true;
}
}  // namespace m6
