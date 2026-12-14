#pragma once

#include "m6_types.h"

namespace m6 {
enum class BhActionKind { None, BeginBus, WriteCommand, ReadSample };
struct BhAction { BhActionKind kind; std::uint8_t command; };
enum class BhPhase { Disabled, BeginBus, Commands, Converting, Read, SamplingWait, Backoff };
enum class BhError { None, Disabled, InvalidConfiguration, Initialization, Write, Read, Saturation, CompletionTimeout };
struct BhConfig {
    std::uint32_t samplingIntervalMs;
    std::uint32_t conversionWaitMs;
    std::uint32_t retryBackoffMs;
    std::uint32_t operationTimeoutMs;
};
BhConfig defaultBhConfig();
struct BhStatus { bool enabled; bool initialized; BhPhase phase; BhError error; };

// Dedicated, hardware-independent BH1750 acquisition protocol. One action at a
// time; its owner must execute/complete it in the same serialized loop context.
class Bh1750Protocol {
public:
    Bh1750Protocol();
    bool begin(std::uint32_t nowMs, BhConfig config, bool enabled);
    BhAction next(std::uint32_t nowMs);
    bool complete(std::uint32_t nowMs, bool success, std::uint16_t raw = 0);
    bool takeFrame(LightFrame& frame);
    const BhStatus& status() const { return status_; }
private:
    void fail(std::uint32_t nowMs, BhError error, bool available = false);
    BhConfig config_;
    BhStatus status_;
    BhAction pending_;
    LightFrame frame_;
    bool haveFrame_;
    std::uint8_t commandIndex_;
    std::uint32_t waitSinceMs_;
    std::uint32_t actionSinceMs_;
};
}  // namespace m6
