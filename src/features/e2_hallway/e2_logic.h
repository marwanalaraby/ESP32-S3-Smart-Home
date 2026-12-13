#pragma once

#include <cstdint>

namespace e2 {

enum class Phase { Uninitialized, WarmingUp, Ready };

struct TimingConfig {
    std::uint32_t inactivityTimeoutMs;
    std::uint32_t warmupMs;
};

struct Status {
    Phase phase;
    // Accepted motion sample; false until the warm-up interval has completed.
    bool motionHigh;
    bool lightOn;
};

// Pure timing/state logic. The caller supplies monotonic millis() samples and
// owns all GPIO, diagnostics and scheduling. No Arduino or network dependency.
class HallwayLogic {
public:
    HallwayLogic();

    // Every begin resets OFF. Timeout: 1..0x7fffffff; warm-up: 0..0x7fffffff.
    // Invalid configuration leaves the instance Uninitialized with timeout 0.
    bool begin(std::uint32_t nowMs, TimingConfig config);
    void update(std::uint32_t nowMs, bool high);

    // Retains the last HIGH timestamp; changed timing applies on next update.
    // Rejects uninitialized/invalid requests without changing configuration.
    bool setTimeoutMs(std::uint32_t timeoutMs);
    const Status& status() const;
    std::uint32_t timeoutMs() const;

private:
    Status status_;
    TimingConfig config_;
    std::uint32_t warmupStartedMs_;
    std::uint32_t lastHighMs_;
};

}  // namespace e2
