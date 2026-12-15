#pragma once

#include <cstddef>
#include <cstdint>
#include "../features/m2_lighting/m2_logic.h"
#include "../features/m6_curtains/m6_logic.h"

namespace dashboard {
enum class Action { Invalid, E2Timeout, M2Mode, M2Master, M2Relay, M2Strip,
                    M2Color, M2Brightness, M6Mode, M6Open, M6Close, M6Stop, M6ClearFault };
struct Command { Action action; std::int32_t a; std::int32_t b; std::int32_t c; };
enum class ParseResult { Ok, TooLarge, InvalidJson, InvalidSchema, OutOfRange };
ParseResult parseCommand(const char* body, std::size_t length, Command& out);
bool validCommand(const Command& command);
bool isStop(const Command& command);
bool isM6(const Command& command);
const char* featureName(const Command& command);
const char* parseError(ParseResult result);
bool authorizedEpochCurrent(std::uint32_t authorized, std::uint32_t active,
                            std::uint32_t observed, bool linkUp, bool sessionValid);
struct DispatchResult { const char* result; const char* reason; };
DispatchResult dispatchFeature(const Command&, std::uint32_t nowMs,
                               m2::LightingLogic&, m6::CurtainLogic&);
const char* curtainReason(m6::BlockReason);
const char* curtainFault(m6::Fault);
const char* curtainState(m6::State);
const char* endpointName(m6::Endpoint);
const char* directionName(m6::Direction);

// E2 already exposes the same validated setter in its production adapter/core.
// This small structural interface lets native tests exercise the exact dispatch
// function with the actual core; production passes Hallway, without GPIO access.
template <typename HallwayTimeoutOwner>
DispatchResult dispatch(const Command& command, std::uint32_t nowMs,
                        HallwayTimeoutOwner& hallway, m2::LightingLogic& lighting,
                        m6::CurtainLogic& curtains) {
    if (!validCommand(command)) return {"rejected", "invalid_command"};
    if (command.action == Action::E2Timeout) {
        return hallway.setTimeoutMs(static_cast<std::uint32_t>(command.a)) ?
            DispatchResult{"accepted", "timeout_updated"} :
            DispatchResult{"rejected", "uninitialized"};
    }
    return dispatchFeature(command, nowMs, lighting, curtains);
}

struct Pending { Command command; std::uint32_t id; std::uint32_t epoch; std::uint32_t queuedMs; };
struct Outcome { std::uint32_t id; const char* feature; const char* result; const char* reason; };
enum class EnqueueResult { Queued, Offline, Invalid, Full, IdExhausted };

// No OS/thread primitives: the embedded owner serializes every call under its
// short mutex. The application loop always uses a zero-wait acquisition.
class CommandQueue {
public:
    static constexpr std::size_t kCapacity = 4;
    static constexpr std::size_t kResults = 8;
    static constexpr std::uint32_t kMaxAgeMs = 1000;
    void connection(std::uint32_t epoch, bool connected);
    EnqueueResult enqueue(std::uint32_t nowMs, const Command&, std::uint32_t& id);
    bool take(std::uint32_t nowMs, Pending& out);
    void finish(const Pending&, DispatchResult);
    std::size_t outcomeCount() const { return outcomeCount_; }
    const Outcome& outcome(std::size_t index) const { return outcomes_[index]; }
    std::size_t pendingCount() const { return count_ + (haveStop_ ? 1U : 0U); }
private:
    void cancelM6();
    void record(const Pending&, const char* result, const char* reason);
    Pending pending_[kCapacity] = {};
    Pending stop_ = {};
    Outcome outcomes_[kResults] = {};
    std::size_t count_ = 0;
    std::size_t outcomeCount_ = 0;
    std::uint32_t epoch_ = 0;
    std::uint32_t nextId_ = 0;
    bool connected_ = false;
    bool haveStop_ = false;
};
}  // namespace dashboard
