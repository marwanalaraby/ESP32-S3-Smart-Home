#pragma once

#include "commands.h"
#include "../services/time/civil_time.h"
#include <ArduinoJson.h>
#include "../features/e2_hallway/e2_logic.h"
#include "../features/m2_lighting/m2_outputs.h"
#include "../features/m6_curtains/m6_motor.h"

namespace dashboard {
struct Snapshot {
    const services::ClockStatus* civilClock;
    const char* firmware;
    const char* resourceState;
    std::uint64_t uptimeMs;
    std::uint32_t freeHeap;
    std::uint32_t freePsram;
    std::uint32_t sequence;
    char session[33];
    char ip[16];
    const char* networkState;
    bool connected;
    std::uint32_t epoch;
    std::uint32_t retryMs;
    e2::Status hallway;
    std::uint32_t hallwayTimeout;
    bool hallwayHardware;
    m2::CoreStatus lighting;
    m2::Config lightingConfig;
    m2::OutputStatus lightingOutput;
    m6::Status curtains;
    m6::MotorOutputStatus motorOutput;
    Outcome outcomes[CommandQueue::kResults];
    std::size_t outcomeCount;
};
constexpr std::size_t kStatusBytes = 6144;
// Returns zero on an invalid snapshot, allocation/capacity problem or truncated
// output. Invalid/unavailable readings serialize as null, never measured zero.
class StatusEncoder {
public:
    std::size_t encode(const Snapshot&, char* output, std::size_t capacity);
private:
    // Per-owner fixed workspace, not a 6 KiB automatic variable on the control
    // loop stack. Native 64-bit JSON slots also fit the full eight-result case.
    StaticJsonDocument<6144> document_;
};
}  // namespace dashboard
