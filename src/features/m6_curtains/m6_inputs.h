#pragma once

#include <cstdint>

#include "m6_types.h"

namespace m6 {

struct LimitConfig {
    std::uint32_t debounceMs;
    std::uint32_t freshnessMs;
    bool openActiveHigh;
    bool closedActiveHigh;
    bool wiringVerified;
};

LimitConfig defaultLimitConfig();

// Raw assertions are immediate; stable endpoint confirmation/release is slower.
// valid means a fresh valid frame AND reviewed wiring, not a continuity test.
// Confirmation needs a matching frame at/after debounce, not ticking alone.
// Call tick regularly; once observed stale, only ingest can restore freshness.
class LimitInputs {
public:
    LimitInputs();
    bool begin(std::uint32_t nowMs, LimitConfig config);
    void ingest(std::uint32_t nowMs, LimitFrame frame);
    void tick(std::uint32_t nowMs);
    const LimitSnapshot& status() const;
    const LimitConfig& config() const;

private:
    void invalidate();
    void evaluate(std::uint32_t nowMs);

    LimitConfig config_;
    LimitSnapshot status_;
    bool initialized_;
    bool haveFrame_;
    bool frameValid_;
    bool haveCandidate_;
    bool candidateOpen_;
    bool candidateClosed_;
    bool candidateConfirmed_;
    std::uint32_t lastFrameMs_;
    std::uint32_t candidateSinceMs_;
};

struct LightConfig {
    std::uint32_t samplingIntervalMs;
    std::uint32_t freshnessMs;
    float maxLux;
};

LightConfig defaultLightConfig();

// Input qualification only: hysteresis, dwell and motion policy belong to the FSM.
class LightInputs {
public:
    LightInputs();
    bool begin(std::uint32_t nowMs, LightConfig config);
    void ingest(std::uint32_t nowMs, LightFrame frame);
    void tick(std::uint32_t nowMs);
    const LightSnapshot& status() const;
    const LightConfig& config() const;

private:
    LightConfig config_;
    LightSnapshot status_;
    bool initialized_;
    bool haveFrame_;
    bool frameValid_;
    std::uint32_t lastFrameMs_;
};

// One-time high-resolution mode, MTreg=69. Full-scale rejection is policy;
// 0xffff is saturation, not a documented transport-error sentinel. Zero is valid.
// A rejected sample leaves the caller's previous lux value unchanged.
bool decodeBh1750Sample(std::uint16_t raw, float& lux);

}  // namespace m6
