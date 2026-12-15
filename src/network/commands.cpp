#include "commands.h"

#include <ArduinoJson.h>
#include <cstring>

namespace {
bool equal(const char* a, const char* b) { return a && std::strcmp(a, b) == 0; }
bool white(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
bool alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                            (c >= '0' && c <= '9') || c == '_'; }
bool digit(char c) { return c >= '0' && c <= '9'; }

// Restrict the wire grammar before the library parser: one flat JSON object of
// ASCII identifiers, integer values and booleans. Reject duplicate/escaped keys,
// trailing input, relaxed JSON, nesting and numeric coercion. No general JSON
// parser or string-unescaping implementation is introduced here.
bool strictFlat(const char* s, std::size_t n) {
    std::size_t i = 0, keys = 0;
    char names[7][33] = {};
    auto space = [&]() { while (i < n && white(s[i])) ++i; };
    auto identifier = [&](char* destination) {
        if (i >= n || s[i++] != '"') return false;
        std::size_t length = 0;
        while (i < n && alpha(s[i]) && length < 32) {
            if (destination) destination[length] = s[i];
            ++length; ++i;
        }
        if (i >= n || s[i++] != '"') return false;
        if (destination) destination[length] = '\0';
        return length > 0;
    };
    space();
    if (i >= n || s[i++] != '{') return false;
    space();
    if (i < n && s[i] == '}') { ++i; space(); return i == n; }
    for (;;) {
        if (keys >= 7 || !identifier(names[keys])) return false;
        for (std::size_t k = 0; k < keys; ++k)
            if (equal(names[k], names[keys])) return false;
        ++keys; space();
        if (i >= n || s[i++] != ':') return false;
        space();
        if (i < n && s[i] == '"') {
            if (!identifier(nullptr)) return false;
        } else if (i + 4 <= n && std::memcmp(s + i, "true", 4) == 0) i += 4;
        else if (i + 5 <= n && std::memcmp(s + i, "false", 5) == 0) i += 5;
        else {
            if (i < n && s[i] == '-') ++i;
            if (i >= n || !digit(s[i])) return false;
            if (s[i] == '0') ++i;
            else while (i < n && digit(s[i])) ++i;
        }
        space();
        if (i >= n) return false;
        if (s[i] == '}') { ++i; space(); return i == n; }
        if (s[i++] != ',') return false;
        space();
    }
}
bool validByte(std::int32_t n) { return n >= 0 && n <= 255; }
bool flag(std::int32_t n) { return n == 0 || n == 1; }
}  // namespace

namespace dashboard {
bool authorizedEpochCurrent(std::uint32_t authorized, std::uint32_t active,
                            std::uint32_t observed, bool linkUp, bool sessionValid) {
    return authorized != 0 && authorized == active && active == observed && linkUp && sessionValid;
}
bool validCommand(const Command& c) {
    switch (c.action) {
    case Action::E2Timeout: return c.a >= 1 && c.a <= 3600000 && c.b == 0 && c.c == 0;
    case Action::M2Mode: case Action::M6Mode:
    case Action::M2Master: case Action::M2Strip:
        return flag(c.a) && c.b == 0 && c.c == 0;
    case Action::M2Relay: return (c.a == 1 || c.a == 2) && flag(c.b) && c.c == 0;
    case Action::M2Color: return validByte(c.a) && validByte(c.b) && validByte(c.c);
    case Action::M2Brightness: return validByte(c.a) && c.b == 0 && c.c == 0;
    case Action::M6Open: case Action::M6Close: case Action::M6Stop: case Action::M6ClearFault:
        return c.a == 0 && c.b == 0 && c.c == 0;
    default: return false;
    }
}
bool isStop(const Command& c) { return c.action == Action::M6Stop; }
bool isM6(const Command& c) { return c.action >= Action::M6Mode && c.action <= Action::M6ClearFault; }
const char* featureName(const Command& c) {
    if (c.action == Action::E2Timeout) return "e2";
    return isM6(c) ? "m6" : "m2";
}
const char* parseError(ParseResult r) {
    switch (r) {
    case ParseResult::Ok: return "ok";
    case ParseResult::TooLarge: return "payload_too_large";
    case ParseResult::InvalidJson: return "invalid_json";
    case ParseResult::OutOfRange: return "out_of_range";
    default: return "invalid_schema";
    }
}
ParseResult parseCommand(const char* body, std::size_t length, Command& out) {
    out = {Action::Invalid, 0, 0, 0};
    if (length > 256) return ParseResult::TooLarge;
    if (!body || !length || !strictFlat(body, length)) return ParseResult::InvalidJson;
    StaticJsonDocument<512> doc;
    if (deserializeJson(doc, body, length, DeserializationOption::NestingLimit(1)))
        return ParseResult::InvalidJson;
    const JsonObjectConst object = doc.as<JsonObjectConst>();
    const char* feature = object["feature"];
    const char* action = object["action"];
    if (!feature || !action) return ParseResult::InvalidSchema;
    const auto value = object["value"];
    Command c = {Action::Invalid, 0, 0, 0};
    std::size_t expected = 2;
    if (equal(feature, "e2") && equal(action, "timeout")) {
        c.action = Action::E2Timeout; expected = 3;
        if (!value.is<std::int32_t>()) return ParseResult::InvalidSchema;
        c.a = value.as<std::int32_t>();
    } else if ((equal(feature, "m2") || equal(feature, "m6")) && equal(action, "mode")) {
        c.action = equal(feature, "m2") ? Action::M2Mode : Action::M6Mode; expected = 3;
        const char* mode = value.as<const char*>();
        if (!equal(mode, "manual") && !equal(mode, "automatic")) return ParseResult::InvalidSchema;
        c.a = equal(mode, "automatic") ? 1 : 0;
    } else if (equal(feature, "m2")) {
        if (equal(action, "master") || equal(action, "strip") || equal(action, "relay")) {
            if (!value.is<bool>()) return ParseResult::InvalidSchema;
            c.a = value.as<bool>() ? 1 : 0; expected = 3;
            c.action = equal(action, "master") ? Action::M2Master : Action::M2Strip;
            if (equal(action, "relay")) {
                c.action = Action::M2Relay; expected = 4;
                if (!object["channel"].is<std::int32_t>()) return ParseResult::InvalidSchema;
                c.b = c.a; c.a = object["channel"].as<std::int32_t>();
            }
        } else if (equal(action, "brightness")) {
            c.action = Action::M2Brightness; expected = 3;
            if (!value.is<std::int32_t>()) return ParseResult::InvalidSchema;
            c.a = value.as<std::int32_t>();
        } else if (equal(action, "color")) {
            c.action = Action::M2Color; expected = 5;
            if (!object["red"].is<std::int32_t>() || !object["green"].is<std::int32_t>() ||
                !object["blue"].is<std::int32_t>()) return ParseResult::InvalidSchema;
            c.a = object["red"].as<std::int32_t>(); c.b = object["green"].as<std::int32_t>();
            c.c = object["blue"].as<std::int32_t>();
        }
    } else if (equal(feature, "m6")) {
        if (equal(action, "open")) c.action = Action::M6Open;
        else if (equal(action, "close")) c.action = Action::M6Close;
        else if (equal(action, "stop")) c.action = Action::M6Stop;
        else if (equal(action, "clear_fault")) c.action = Action::M6ClearFault;
    }
    // Exact key set, not just count: no GPIO/clock/safety override fields.
    for (JsonPairConst pair : object) {
        const char* k = pair.key().c_str();
        const bool common = equal(k, "feature") || equal(k, "action");
        const bool v = equal(k, "value") && expected >= 3 && c.action != Action::M2Color;
        const bool channel = equal(k, "channel") && c.action == Action::M2Relay;
        const bool rgb = c.action == Action::M2Color && (equal(k, "red") || equal(k, "green") || equal(k, "blue"));
        if (!common && !v && !channel && !rgb) return ParseResult::InvalidSchema;
    }
    if (object.size() != expected || c.action == Action::Invalid) return ParseResult::InvalidSchema;
    if (!validCommand(c)) return ParseResult::OutOfRange;
    out = c;
    return ParseResult::Ok;
}

const char* curtainReason(m6::BlockReason v) {
    static const char* const names[] = {"none", "uninitialized", "invalid_configuration", "invalid_command",
        "wrong_mode", "fault_latched", "limits_unavailable", "limits_unsettled", "driver_unavailable",
        "direction_unverified", "homing_direction_unconfigured", "home_required", "requires_settling",
        "cooldown", "stop_hold", "light_unavailable", "clock_unverified", "invalid_schedule",
        "stale_schedule", "duplicate_schedule"};
    const auto n = static_cast<unsigned>(v);
    return n < sizeof(names)/sizeof(names[0]) ? names[n] : "unknown";
}
const char* curtainFault(m6::Fault v) {
    static const char* const names[] = {"none", "invalid_limits", "contradictory_limits", "limits_lost",
        "driver_lost", "motion_timeout", "homing_timeout", "step_budget_exceeded", "unexpected_limit"};
    const auto n = static_cast<unsigned>(v);
    return n < sizeof(names)/sizeof(names[0]) ? names[n] : "unknown";
}
const char* curtainState(m6::State v) {
    static const char* const names[] = {"unknown_position", "open", "closed", "opening", "closing", "stopped", "homing", "fault"};
    const auto n = static_cast<unsigned>(v);
    return n < sizeof(names)/sizeof(names[0]) ? names[n] : "unknown";
}
const char* endpointName(m6::Endpoint v) {
    static const char* const names[] = {"unknown", "neither", "open", "closed", "contradictory"};
    const auto n = static_cast<unsigned>(v);
    return n < sizeof(names)/sizeof(names[0]) ? names[n] : "unknown";
}
const char* directionName(m6::Direction v) {
    return v == m6::Direction::Opening ? "opening" : v == m6::Direction::Closing ? "closing" : "stopped";
}
DispatchResult dispatchFeature(const Command& c, std::uint32_t nowMs,
                               m2::LightingLogic& lighting, m6::CurtainLogic& curtains) {
    if (!validCommand(c)) return {"rejected", "invalid_command"};
    bool accepted = false;
    switch (c.action) {
    case Action::M2Mode: accepted = lighting.setMode(c.a ? m2::Mode::Automatic : m2::Mode::Manual); break;
    case Action::M2Master: accepted = lighting.setMaster(c.a); break;
    case Action::M2Relay: accepted = lighting.setRelay(c.a - 1, c.b); break;
    case Action::M2Strip: accepted = lighting.setStrip(c.a); break;
    case Action::M2Color: accepted = lighting.setColor(c.a, c.b, c.c); break;
    case Action::M2Brightness: accepted = lighting.setBrightness(c.a); break;
    default:
        if (!isM6(c)) return {"rejected", "invalid_command"};
        m6::Result result;
        if (c.action == Action::M6Mode) result = curtains.setMode(nowMs, c.a ? m6::Mode::Automatic : m6::Mode::Manual);
        else if (c.action == Action::M6ClearFault) result = curtains.clearFault(nowMs);
        else result = curtains.command(nowMs, c.action == Action::M6Open ? m6::Command::Open :
                     c.action == Action::M6Close ? m6::Command::Close : m6::Command::Stop);
        if (result == m6::Result::AlreadyAtTarget) return {"already_at_target", "endpoint_evidence"};
        if (result == m6::Result::RequiresSettling) return {"requires_settling", "requires_settling"};
        return result == m6::Result::Accepted ? DispatchResult{"accepted", "controller_accepted"} :
            DispatchResult{"rejected", curtainReason(curtains.status().lastReject)};
    }
    return accepted ? DispatchResult{"accepted", "controller_accepted"} : DispatchResult{"rejected", "wrong_mode_or_uninitialized"};
}

void CommandQueue::connection(std::uint32_t epoch, bool connected) {
    if (epoch != epoch_ || !connected) {
        count_ = 0; haveStop_ = false; outcomeCount_ = 0;
        if (epoch != epoch_) nextId_ = 0;
    }
    epoch_ = epoch; connected_ = connected;
}
void CommandQueue::record(const Pending& p, const char* result, const char* reason) {
    if (outcomeCount_ == kResults) {
        for (std::size_t i = 1; i < outcomeCount_; ++i) outcomes_[i-1] = outcomes_[i];
        --outcomeCount_;
    }
    outcomes_[outcomeCount_++] = {p.id, featureName(p.command), result, reason};
}
void CommandQueue::cancelM6() {
    std::size_t kept = 0;
    for (std::size_t i = 0; i < count_; ++i) {
        if (isM6(pending_[i].command)) record(pending_[i], "cancelled", "stop_priority");
        else pending_[kept++] = pending_[i];
    }
    count_ = kept;
}
EnqueueResult CommandQueue::enqueue(std::uint32_t nowMs, const Command& c, std::uint32_t& id) {
    id = 0;
    if (!connected_) return EnqueueResult::Offline;
    if (!validCommand(c)) return EnqueueResult::Invalid;
    if (!isStop(c) && count_ == kCapacity) return EnqueueResult::Full;
    if (nextId_ == 0xffffffffU) return EnqueueResult::IdExhausted;
    Pending p = {c, ++nextId_, epoch_, nowMs}; id = p.id;
    if (isStop(c)) {
        cancelM6();
        if (haveStop_) record(stop_, "cancelled", "superseded_stop");
        stop_ = p; haveStop_ = true;
    } else pending_[count_++] = p;
    return EnqueueResult::Queued;
}
bool CommandQueue::take(std::uint32_t nowMs, Pending& out) {
    if (!connected_) return false;
    if (haveStop_) {
        const Pending p = stop_; haveStop_ = false; cancelM6();
        if (static_cast<std::uint32_t>(nowMs-p.queuedMs) < kMaxAgeMs) { out = p; return true; }
        record(p, "expired", "command_expired");
    }
    // Four-entry maximum, including stale removal. No unbounded queue drain.
    while (count_) {
        const Pending p = pending_[0];
        for (std::size_t i = 1; i < count_; ++i) pending_[i-1] = pending_[i];
        --count_;
        if (p.epoch == epoch_ && static_cast<std::uint32_t>(nowMs-p.queuedMs) < kMaxAgeMs) { out = p; return true; }
        record(p, "expired", "command_expired");
    }
    return false;
}
void CommandQueue::finish(const Pending& p, DispatchResult result) {
    if (connected_ && p.epoch == epoch_) record(p, result.result, result.reason);
}
}  // namespace dashboard
