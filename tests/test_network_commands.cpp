#include "test_movement_permission.h"
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "../src/network/commands.h"
#include "../src/features/e2_hallway/e2_logic.h"

namespace {
bool check(bool value, const char* expression, int line) {
    if (!value) std::printf("  line %d: %s\n", line, expression);
    return value;
}
#define CHECK(expression) do { \
    if (!check((expression), #expression, __LINE__)) return false; \
} while (false)

bool text(const char* actual, const char* expected) {
    return actual && std::strcmp(actual, expected) == 0;
}
dashboard::ParseResult parse(const char* json, dashboard::Command& out) {
    return dashboard::parseCommand(json, std::strlen(json), out);
}
bool accepts(const char* json, dashboard::Action action, std::int32_t a = 0,
             std::int32_t b = 0, std::int32_t c = 0) {
    dashboard::Command out = {dashboard::Action::Invalid, -1, -1, -1};
    return parse(json, out) == dashboard::ParseResult::Ok &&
           out.action == action && out.a == a && out.b == b && out.c == c;
}
bool rejects(const char* json) {
    dashboard::Command out = {dashboard::Action::M6Open, 1, 2, 3};
    return parse(json, out) != dashboard::ParseResult::Ok &&
           out.action == dashboard::Action::Invalid && out.a == 0 && out.b == 0 && out.c == 0;
}
dashboard::Command command(dashboard::Action action, std::int32_t a = 0,
                           std::int32_t b = 0, std::int32_t c = 0) {
    return {action, a, b, c};
}
struct Features {
    e2::HallwayLogic hallway;
    m2::LightingLogic lighting;
    m6::CurtainLogic curtains;
};
bool initialize(Features& features) {
    return features.hallway.begin(0, {10000, 0}) &&
           features.lighting.begin(0, m2::defaultConfig()) &&
           features.curtains.begin(0, m6::defaultConfig());
}
bool reviewedCurtains(Features& features, bool driver = true,
                      m6::Endpoint endpoint = m6::Endpoint::Closed) {
    m6::Config config = m6::defaultConfig();
    config.directionVerified = true;
    config.limitFreshnessMs = 100000;
    if (!features.curtains.begin(0, config)) return false;
    features.curtains.ingestLimits(0, {true, true, true,
        endpoint == m6::Endpoint::Open, endpoint == m6::Endpoint::Closed, true, endpoint});
    features.curtains.setDriverAvailable(0, driver); features.curtains.bindMovementPermission(&testMovementPermission());
    return true;
}
dashboard::DispatchResult dispatch(Features& features, dashboard::Command request,
                                   std::uint32_t now = 0) {
    return dashboard::dispatch(request, now, features.hallway, features.lighting, features.curtains);
}
bool enqueue(dashboard::CommandQueue& queue, std::uint32_t now,
             dashboard::Command request, std::uint32_t& id) {
    return queue.enqueue(now, request, id) == dashboard::EnqueueResult::Queued;
}

bool parsesE2TimeoutBounds() {
    CHECK(accepts(R"({"feature":"e2","action":"timeout","value":1})", dashboard::Action::E2Timeout, 1));
    CHECK(accepts(R"({"feature":"e2","action":"timeout","value":3600000})", dashboard::Action::E2Timeout, 3600000));
    return true;
}
bool parsesBothFeatureModes() {
    CHECK(accepts(R"({"feature":"m2","action":"mode","value":"manual"})", dashboard::Action::M2Mode, 0));
    CHECK(accepts(R"({"feature":"m2","action":"mode","value":"automatic"})", dashboard::Action::M2Mode, 1));
    CHECK(accepts(R"({"feature":"m6","action":"mode","value":"manual"})", dashboard::Action::M6Mode, 0));
    CHECK(accepts(R"({"feature":"m6","action":"mode","value":"automatic"})", dashboard::Action::M6Mode, 1));
    return true;
}
bool parsesBooleanLightingActions() {
    CHECK(accepts(R"({"feature":"m2","action":"master","value":true})", dashboard::Action::M2Master, 1));
    CHECK(accepts(R"({"feature":"m2","action":"master","value":false})", dashboard::Action::M2Master, 0));
    CHECK(accepts(R"({"feature":"m2","action":"strip","value":true})", dashboard::Action::M2Strip, 1));
    CHECK(accepts(R"({"feature":"m2","action":"strip","value":false})", dashboard::Action::M2Strip, 0));
    CHECK(accepts(R"({"feature":"m2","action":"relay","channel":1,"value":true})", dashboard::Action::M2Relay, 1, 1));
    CHECK(accepts(R"({"feature":"m2","action":"relay","channel":2,"value":false})", dashboard::Action::M2Relay, 2, 0));
    return true;
}
bool parsesRgbBrightnessAndCurtainActions() {
    CHECK(accepts(R"({"feature":"m2","action":"color","red":0,"green":128,"blue":255})", dashboard::Action::M2Color, 0, 128, 255));
    CHECK(accepts(R"({"feature":"m2","action":"brightness","value":0})", dashboard::Action::M2Brightness, 0));
    CHECK(accepts(R"({"feature":"m2","action":"brightness","value":255})", dashboard::Action::M2Brightness, 255));
    CHECK(accepts(R"({"feature":"m6","action":"open"})", dashboard::Action::M6Open));
    CHECK(accepts(R"({"feature":"m6","action":"close"})", dashboard::Action::M6Close));
    CHECK(accepts(R"({"feature":"m6","action":"stop"})", dashboard::Action::M6Stop));
    CHECK(accepts(R"({"feature":"m6","action":"clear_fault"})", dashboard::Action::M6ClearFault));
    return true;
}
bool whitespaceOrderAndExplicitLengthAreSupported() {
    CHECK(accepts(" \t\r\n{ \"action\" : \"relay\", \"value\" : false, \"feature\" : \"m2\", \"channel\" : 2 }\n", dashboard::Action::M2Relay, 2, 0));
    char body[] = R"({"feature":"m6","action":"stop"})";
    const std::size_t length = sizeof(body) - 1;
    body[length] = 'X';  // No terminator inside the supplied span.
    dashboard::Command out;
    CHECK(dashboard::parseCommand(body, length, out) == dashboard::ParseResult::Ok);
    CHECK(out.action == dashboard::Action::M6Stop);
    return true;
}
bool exactPayloadLimitAndOverflow() {
    char body[257];
    const char* base = R"({"feature":"m6","action":"stop"})";
    const std::size_t length = std::strlen(base);
    std::memcpy(body, base, length);
    for (std::size_t index = length; index < sizeof(body); ++index) body[index] = ' ';
    dashboard::Command out;
    CHECK(dashboard::parseCommand(body, 256, out) == dashboard::ParseResult::Ok);
    CHECK(dashboard::parseCommand(body, 257, out) == dashboard::ParseResult::TooLarge);
    CHECK(out.action == dashboard::Action::Invalid);
    return true;
}
bool nullEmptyAndTruncatedBodiesFailClosed() {
    dashboard::Command out;
    CHECK(dashboard::parseCommand(nullptr, 1, out) == dashboard::ParseResult::InvalidJson);
    CHECK(dashboard::parseCommand("", 0, out) == dashboard::ParseResult::InvalidJson);
    const char* invalid[] = {" ", "{", "}", "{\"feature\":", "[]", "null", "true", "42"};
    for (const char* body : invalid) CHECK(rejects(body));
    return true;
}
bool malformedJsonGrammarIsRejected() {
    const char* invalid[] = {
        R"({'feature':'m6','action':'stop'})", R"({feature:"m6",action:"stop"})",
        R"({"feature":"m6" "action":"stop"})", R"({"feature":"m6","action":"stop",})",
        R"({"feature":"m6",,"action":"stop"})", R"({"feature"="m6","action":"stop"})",
        R"(/*comment*/{"feature":"m6","action":"stop"})",
    };
    for (const char* body : invalid) CHECK(rejects(body));
    return true;
}
bool nestingEscapesAndNonAsciiAreRejected() {
    const char* invalid[] = {
        R"({"feature":"m2","action":"master","value":{"on":true}})",
        R"({"feature":"m2","action":"color","red":[1],"green":2,"blue":3})",
        R"({"feature":"m\u0036","action":"stop"})",
        R"({"fea\u0074ure":"m6","action":"stop"})",
        R"({"feature":"m6","action":"st\op"})",
        "{\"feature\":\"m6\",\"action\":\"st\xC3\xB6p\"}",
    };
    for (const char* body : invalid) CHECK(rejects(body));
    return true;
}
bool duplicatesTrailingInputAndEmbeddedNullFail() {
    const char* invalid[] = {
        R"({"feature":"m6","feature":"m2","action":"stop"})",
        R"({"feature":"m2","action":"brightness","value":1,"value":2})",
        R"({"feature":"m6","action":"stop"}{})",
        R"({"feature":"m6","action":"stop"} garbage)",
        R"({"feature":"m6","action":"stop"};)",
    };
    for (const char* body : invalid) CHECK(rejects(body));
    char body[] = R"({"feature":"m6","action":"stop"})";
    body[4] = '\0';
    dashboard::Command out;
    CHECK(dashboard::parseCommand(body, sizeof(body) - 1, out) == dashboard::ParseResult::InvalidJson);
    return true;
}
bool missingRequiredAndUnknownFieldsFail() {
    const char* invalid[] = {
        "{}", R"({"feature":"m6"})", R"({"action":"stop"})",
        R"({"feature":"m2","action":"master"})",
        R"({"feature":"m2","action":"relay","value":true})",
        R"({"feature":"m2","action":"color","red":1,"green":2})",
        R"({"feature":"m6","action":"stop","value":false})",
        R"({"feature":"m2","action":"brightness","value":1,"unused":0})",
        R"({"feature":"m2","action":"color","red":1,"green":2,"blue":3,"value":4})",
    };
    for (const char* body : invalid) CHECK(rejects(body));
    return true;
}
bool unsupportedFeaturesActionsAndSafetyOverridesFail() {
    const char* invalid[] = {
        R"({"feature":"gpio","action":"write","value":true})",
        R"({"feature":"M6","action":"stop"})", R"({"feature":"m6","action":"STOP"})",
        R"({"feature":"e2","action":"master","value":true})",
        R"({"feature":"m6","action":"home"})", R"({"feature":"m6","action":"schedule"})",
        R"({"feature":"m6","action":"open","driver_available":true})",
        R"({"feature":"m6","action":"open","clock_verified":true})",
        R"({"feature":"m6","action":"open","bypass_fault":true})",
        R"({"feature":"m2","action":"master","value":true,"gpio":21})",
    };
    for (const char* body : invalid) CHECK(rejects(body));
    return true;
}
bool booleansStringsAndIntegerTypesCannotCoerce() {
    const char* invalid[] = {
        R"({"feature":"m2","action":"master","value":1})",
        R"({"feature":"m2","action":"strip","value":0})",
        R"({"feature":"m2","action":"relay","channel":1,"value":"true"})",
        R"({"feature":"m2","action":"relay","channel":true,"value":true})",
        R"({"feature":"m2","action":"brightness","value":true})",
        R"({"feature":"e2","action":"timeout","value":"1000"})",
        R"({"feature":"m2","action":"color","red":false,"green":2,"blue":3})",
        R"({"feature":"m2","action":"mode","value":1})",
        R"({"feature":"m2","action":"mode","value":"auto"})",
        R"({"feature":"m6","action":"mode","value":"Automatic"})",
    };
    for (const char* body : invalid) CHECK(rejects(body));
    return true;
}
bool nonIntegerAndOverflowNumericTokensFail() {
    const char* invalid[] = {
        R"({"feature":"m2","action":"brightness","value":1.0})",
        R"({"feature":"m2","action":"brightness","value":1e2})",
        R"({"feature":"m2","action":"brightness","value":01})",
        R"({"feature":"m2","action":"brightness","value":+1})",
        R"({"feature":"m2","action":"brightness","value":0x10})",
        R"({"feature":"m2","action":"brightness","value":NaN})",
        R"({"feature":"m2","action":"brightness","value":null})",
        R"({"feature":"e2","action":"timeout","value":2147483648})",
        R"({"feature":"e2","action":"timeout","value":-2147483649})",
        R"({"feature":"e2","action":"timeout","value":999999999999999999999999999})",
    };
    for (const char* body : invalid) CHECK(rejects(body));
    return true;
}
bool rangeFailuresAreDistinctFromMalformedJson() {
    const char* invalid[] = {
        R"({"feature":"e2","action":"timeout","value":0})",
        R"({"feature":"e2","action":"timeout","value":3600001})",
        R"({"feature":"e2","action":"timeout","value":-1})",
        R"({"feature":"m2","action":"brightness","value":256})",
        R"({"feature":"m2","action":"brightness","value":-1})",
        R"({"feature":"m2","action":"relay","channel":0,"value":true})",
        R"({"feature":"m2","action":"relay","channel":3,"value":true})",
        R"({"feature":"m2","action":"color","red":-1,"green":0,"blue":0})",
        R"({"feature":"m2","action":"color","red":0,"green":256,"blue":0})",
        R"({"feature":"m2","action":"color","red":0,"green":0,"blue":256})",
    };
    for (const char* body : invalid) {
        dashboard::Command out;
        CHECK(parse(body, out) == dashboard::ParseResult::OutOfRange);
        CHECK(out.action == dashboard::Action::Invalid);
    }
    return true;
}
bool directCommandValidationRejectsForgedArguments() {
    const dashboard::Command invalid[] = {
        command(dashboard::Action::Invalid), command(static_cast<dashboard::Action>(99)),
        command(dashboard::Action::M6Open, 1), command(dashboard::Action::M6Stop, 0, 1),
        command(dashboard::Action::M2Mode, 2), command(dashboard::Action::M6Mode, -1),
        command(dashboard::Action::M2Master, 1, 1), command(dashboard::Action::M2Relay, 1, 2),
        command(dashboard::Action::M2Color, 255, 255, 256),
        command(dashboard::Action::M2Brightness, 255, 0, 1),
        command(dashboard::Action::E2Timeout, 3600001),
    };
    for (const dashboard::Command& request : invalid) CHECK(!dashboard::validCommand(request));
    return true;
}
bool classificationAndErrorNamesAreBounded() {
    CHECK(dashboard::isStop(command(dashboard::Action::M6Stop)));
    CHECK(!dashboard::isStop(command(dashboard::Action::M6Open)));
    CHECK(dashboard::isM6(command(dashboard::Action::M6ClearFault)));
    CHECK(!dashboard::isM6(command(dashboard::Action::M2Mode)));
    CHECK(text(dashboard::featureName(command(dashboard::Action::E2Timeout)), "e2"));
    CHECK(text(dashboard::featureName(command(dashboard::Action::M2Strip)), "m2"));
    CHECK(text(dashboard::featureName(command(dashboard::Action::M6Stop)), "m6"));
    CHECK(text(dashboard::parseError(dashboard::ParseResult::TooLarge), "payload_too_large"));
    CHECK(text(dashboard::parseError(dashboard::ParseResult::InvalidJson), "invalid_json"));
    CHECK(text(dashboard::parseError(dashboard::ParseResult::InvalidSchema), "invalid_schema"));
    CHECK(text(dashboard::parseError(dashboard::ParseResult::OutOfRange), "out_of_range"));
    return true;
}
bool authorizationRemainsBoundToItsOriginalNetworkEpoch() {
    CHECK(dashboard::authorizedEpochCurrent(7, 7, 7, true, true));
    // Authentication at epoch 7 cannot authorize enqueue after the worker and
    // session rotated to 8, even though their newer observations agree.
    CHECK(!dashboard::authorizedEpochCurrent(7, 8, 8, true, true));
    CHECK(!dashboard::authorizedEpochCurrent(7, 7, 8, true, true));
    CHECK(!dashboard::authorizedEpochCurrent(7, 8, 7, true, true));
    CHECK(!dashboard::authorizedEpochCurrent(7, 7, 7, false, true));
    CHECK(!dashboard::authorizedEpochCurrent(7, 7, 7, true, false));
    return true;
}

bool queueStartsOfflineAndValidatesAgain() {
    dashboard::CommandQueue queue;
    std::uint32_t id = 999;
    CHECK(queue.enqueue(0, command(dashboard::Action::M2Master, 1), id) == dashboard::EnqueueResult::Offline && id == 0);
    queue.connection(1, true);
    CHECK(queue.enqueue(0, command(dashboard::Action::M6Open, 1), id) == dashboard::EnqueueResult::Invalid && id == 0);
    CHECK(queue.pendingCount() == 0 && queue.outcomeCount() == 0);
    return true;
}
bool queueCapacityOverflowDoesNotConsumeIds() {
    dashboard::CommandQueue queue; queue.connection(1, true);
    std::uint32_t id;
    for (std::uint32_t index = 1; index <= 4; ++index) {
        CHECK(enqueue(queue, 0, command(dashboard::Action::M2Master, 1), id) && id == index);
    }
    CHECK(queue.pendingCount() == dashboard::CommandQueue::kCapacity);
    CHECK(queue.enqueue(0, command(dashboard::Action::M2Strip, 1), id) == dashboard::EnqueueResult::Full && id == 0);
    dashboard::Pending pending;
    CHECK(queue.take(0, pending) && pending.id == 1);
    CHECK(enqueue(queue, 0, command(dashboard::Action::M2Strip, 1), id) && id == 5);
    return true;
}
bool normalCommandsRemainFifo() {
    dashboard::CommandQueue queue; queue.connection(7, true);
    std::uint32_t id;
    CHECK(enqueue(queue, 10, command(dashboard::Action::M2Master, 1), id));
    CHECK(enqueue(queue, 11, command(dashboard::Action::M2Brightness, 7), id));
    dashboard::Pending pending;
    CHECK(queue.take(12, pending) && pending.id == 1 && pending.epoch == 7);
    CHECK(pending.command.action == dashboard::Action::M2Master && pending.queuedMs == 10);
    CHECK(queue.take(12, pending) && pending.id == 2 && pending.command.a == 7);
    CHECK(!queue.take(12, pending));
    return true;
}
bool priorityStopHasReservedCapacity() {
    dashboard::CommandQueue queue; queue.connection(1, true);
    std::uint32_t id;
    for (unsigned index = 0; index < 4; ++index) CHECK(enqueue(queue, 0, command(dashboard::Action::M2Master, 1), id));
    CHECK(enqueue(queue, 1, command(dashboard::Action::M6Stop), id) && id == 5);
    CHECK(queue.pendingCount() == 5);
    dashboard::Pending pending;
    CHECK(queue.take(1, pending) && pending.command.action == dashboard::Action::M6Stop);
    CHECK(queue.pendingCount() == 4);
    CHECK(queue.take(1, pending) && pending.id == 1);
    return true;
}
bool stopCancelsQueuedM6ButPreservesOtherFeatures() {
    dashboard::CommandQueue queue; queue.connection(1, true);
    std::uint32_t id;
    CHECK(enqueue(queue, 0, command(dashboard::Action::M6Open), id));
    CHECK(enqueue(queue, 0, command(dashboard::Action::M2Master, 1), id));
    CHECK(enqueue(queue, 0, command(dashboard::Action::M6Mode, 1), id));
    CHECK(enqueue(queue, 0, command(dashboard::Action::E2Timeout, 1000), id));
    CHECK(enqueue(queue, 1, command(dashboard::Action::M6Stop), id));
    CHECK(queue.pendingCount() == 3 && queue.outcomeCount() == 2);
    CHECK(queue.outcome(0).id == 1 && text(queue.outcome(0).reason, "stop_priority"));
    CHECK(queue.outcome(1).id == 3 && text(queue.outcome(1).result, "cancelled"));
    dashboard::Pending pending;
    CHECK(queue.take(2, pending) && dashboard::isStop(pending.command));
    CHECK(queue.take(2, pending) && pending.id == 2);
    CHECK(queue.take(2, pending) && pending.id == 4);
    return true;
}
bool stopAlsoCancelsM6ArrivingBeforeItsDispatch() {
    dashboard::CommandQueue queue; queue.connection(1, true);
    std::uint32_t id;
    CHECK(enqueue(queue, 0, command(dashboard::Action::M6Stop), id));
    CHECK(enqueue(queue, 1, command(dashboard::Action::M6Open), id));
    CHECK(enqueue(queue, 2, command(dashboard::Action::M6ClearFault), id));
    dashboard::Pending pending;
    CHECK(queue.take(3, pending) && dashboard::isStop(pending.command));
    CHECK(queue.pendingCount() == 0 && queue.outcomeCount() == 2);
    CHECK(!queue.take(3, pending));
    return true;
}
bool repeatedStopsSupersedeWithoutGrowingQueue() {
    dashboard::CommandQueue queue; queue.connection(1, true);
    std::uint32_t id;
    CHECK(enqueue(queue, 0, command(dashboard::Action::M6Stop), id));
    CHECK(enqueue(queue, 1, command(dashboard::Action::M6Stop), id) && id == 2);
    CHECK(queue.pendingCount() == 1 && queue.outcomeCount() == 1);
    CHECK(queue.outcome(0).id == 1 && text(queue.outcome(0).reason, "superseded_stop"));
    dashboard::Pending pending;
    CHECK(queue.take(1, pending) && pending.id == 2);
    return true;
}
bool commandAgeExpiresAtExactBoundary() {
    dashboard::CommandQueue queue; queue.connection(1, true);
    std::uint32_t id;
    dashboard::Pending pending;
    CHECK(enqueue(queue, 10, command(dashboard::Action::M2Master, 1), id));
    CHECK(queue.take(1009, pending));
    CHECK(enqueue(queue, 10, command(dashboard::Action::M2Master, 1), id));
    CHECK(!queue.take(1010, pending));
    CHECK(queue.outcomeCount() == 1 && text(queue.outcome(0).result, "expired"));
    return true;
}
bool stopAgeAndExpiredQueueRemovalAreBounded() {
    dashboard::CommandQueue queue; queue.connection(1, true);
    std::uint32_t id;
    for (unsigned index = 0; index < 4; ++index) CHECK(enqueue(queue, 0, command(dashboard::Action::M2Master, 1), id));
    CHECK(enqueue(queue, 0, command(dashboard::Action::M6Stop), id));
    dashboard::Pending pending;
    CHECK(!queue.take(1000, pending));
    CHECK(queue.pendingCount() == 0 && queue.outcomeCount() == 5);
    for (std::size_t index = 0; index < queue.outcomeCount(); ++index) CHECK(text(queue.outcome(index).reason, "command_expired"));
    return true;
}
bool queueTtlCrossesMillisRollover() {
    const std::uint32_t start = UINT32_MAX - 499U;
    dashboard::CommandQueue queue; queue.connection(1, true);
    std::uint32_t id;
    dashboard::Pending pending;
    CHECK(enqueue(queue, start, command(dashboard::Action::M6Stop), id));
    CHECK(queue.take(start + 999U, pending));
    CHECK(enqueue(queue, start, command(dashboard::Action::M2Master, 1), id));
    CHECK(!queue.take(start + 1000U, pending));
    CHECK(text(queue.outcome(0).reason, "command_expired"));
    return true;
}
bool staleHeadIsDiscardedBeforeFreshCommand() {
    dashboard::CommandQueue queue; queue.connection(1, true);
    std::uint32_t id;
    CHECK(enqueue(queue, 0, command(dashboard::Action::M2Master, 1), id));
    CHECK(enqueue(queue, 999, command(dashboard::Action::M2Brightness, 50), id));
    dashboard::Pending pending;
    CHECK(queue.take(1000, pending) && pending.id == 2);
    CHECK(queue.outcomeCount() == 1 && queue.outcome(0).id == 1);
    return true;
}
bool disconnectFlushesCommandsStopsAndOutcomes() {
    dashboard::CommandQueue queue; queue.connection(1, true);
    std::uint32_t id;
    CHECK(enqueue(queue, 0, command(dashboard::Action::M2Master, 1), id));
    dashboard::Pending taken;
    CHECK(queue.take(0, taken));
    queue.finish(taken, {"accepted", "controller_accepted"});
    CHECK(enqueue(queue, 0, command(dashboard::Action::M6Stop), id));
    CHECK(enqueue(queue, 0, command(dashboard::Action::M2Master, 0), id));
    queue.connection(2, false);
    CHECK(queue.pendingCount() == 0 && queue.outcomeCount() == 0);
    CHECK(!queue.take(1, taken));
    CHECK(queue.enqueue(1, command(dashboard::Action::M6Stop), id) == dashboard::EnqueueResult::Offline);
    queue.connection(3, true);
    CHECK(!queue.take(2, taken));
    CHECK(enqueue(queue, 2, command(dashboard::Action::M2Master, 1), id) && id == 1);
    return true;
}
bool sameEpochPublicationPreservesPendingState() {
    dashboard::CommandQueue queue; queue.connection(10, true);
    std::uint32_t id;
    CHECK(enqueue(queue, 0, command(dashboard::Action::M2Master, 1), id));
    queue.connection(10, true);
    CHECK(queue.pendingCount() == 1);
    dashboard::Pending pending;
    CHECK(queue.take(1, pending) && pending.id == 1);
    queue.finish(pending, {"accepted", "controller_accepted"});
    queue.connection(10, true);
    CHECK(queue.outcomeCount() == 1);
    return true;
}
bool lateOldEpochOutcomeCannotPolluteNewSession() {
    dashboard::CommandQueue queue; queue.connection(1, true);
    std::uint32_t id;
    CHECK(enqueue(queue, 0, command(dashboard::Action::M6Open), id));
    dashboard::Pending old;
    CHECK(queue.take(0, old));
    queue.connection(2, true);
    queue.finish(old, {"accepted", "controller_accepted"});
    CHECK(queue.outcomeCount() == 0 && queue.pendingCount() == 0);
    CHECK(enqueue(queue, 1, command(dashboard::Action::M6Stop), id) && id == 1);
    CHECK(queue.take(1, old) && old.epoch == 2);
    return true;
}
bool outcomeRingRetainsLatestEightInOrder() {
    dashboard::CommandQueue queue; queue.connection(1, true);
    std::uint32_t id;
    for (std::uint32_t index = 1; index <= 10; ++index) {
        CHECK(enqueue(queue, index, command(dashboard::Action::M2Brightness, 100), id));
        dashboard::Pending pending;
        CHECK(queue.take(index, pending));
        queue.finish(pending, {"accepted", "controller_accepted"});
    }
    CHECK(queue.outcomeCount() == dashboard::CommandQueue::kResults);
    for (std::size_t index = 0; index < 8; ++index) {
        CHECK(queue.outcome(index).id == static_cast<std::uint32_t>(index) + 3U);
        CHECK(text(queue.outcome(index).feature, "m2"));
        CHECK(text(queue.outcome(index).result, "accepted"));
    }
    return true;
}

bool dispatchUsesActualE2TimeoutAndMotionHistory() {
    Features features; CHECK(initialize(features));
    features.hallway.update(0, true);
    CHECK(text(dispatch(features, command(dashboard::Action::E2Timeout, 100), 50).result, "accepted"));
    CHECK(features.hallway.timeoutMs() == 100);
    features.hallway.update(99, false); CHECK(features.hallway.status().lightOn);
    features.hallway.update(100, false); CHECK(!features.hallway.status().lightOn);
    CHECK(!features.lighting.status().computed.relay1On);
    return true;
}
bool invalidAndUninitializedDispatchCannotMutateFeatures() {
    Features features;
    CHECK(text(dispatch(features, command(dashboard::Action::E2Timeout, 1)).reason, "uninitialized"));
    CHECK(text(dispatch(features, command(dashboard::Action::M2Master, 1)).result, "rejected"));
    CHECK(initialize(features));
    CHECK(text(dispatch(features, command(dashboard::Action::M2Master, 2)).reason, "invalid_command"));
    CHECK(!features.lighting.status().computed.relay1On && features.hallway.timeoutMs() == 10000);
    CHECK(!features.curtains.status().motor.energize);
    return true;
}
bool m2DispatchRoutesEveryManualSettingToProductionCore() {
    Features features; CHECK(initialize(features));
    CHECK(text(dispatch(features, command(dashboard::Action::M2Master, 1)).result, "accepted"));
    CHECK(features.lighting.status().computed.relay1On && features.lighting.status().computed.relay2On);
    CHECK(text(dispatch(features, command(dashboard::Action::M2Relay, 1, 0)).result, "accepted"));
    CHECK(!features.lighting.status().computed.relay1On && features.lighting.status().computed.relay2On);
    CHECK(text(dispatch(features, command(dashboard::Action::M2Relay, 2, 0)).result, "accepted"));
    CHECK(!features.lighting.status().computed.relay2On);
    CHECK(text(dispatch(features, command(dashboard::Action::M2Strip, 0)).result, "accepted"));
    CHECK(!features.lighting.status().computed.stripOn);
    CHECK(text(dispatch(features, command(dashboard::Action::M2Color, 5, 6, 7)).result, "accepted"));
    CHECK(text(dispatch(features, command(dashboard::Action::M2Brightness, 42)).result, "accepted"));
    const m2::LightingState& state = features.lighting.status().computed;
    CHECK(state.red == 5 && state.green == 6 && state.blue == 7 && state.brightness == 42);
    return true;
}
bool m2ModesProtectAutomaticRulesFromManualCommands() {
    Features features; CHECK(initialize(features));
    CHECK(text(dispatch(features, command(dashboard::Action::M2Master, 1)).result, "accepted"));
    CHECK(text(dispatch(features, command(dashboard::Action::M2Mode, 1)).result, "accepted"));
    CHECK(features.lighting.status().mode == m2::Mode::Automatic);
    CHECK(!features.lighting.status().computed.relay1On);
    CHECK(text(dispatch(features, command(dashboard::Action::M2Master, 1)).result, "rejected"));
    CHECK(!features.lighting.status().requestedManual.relay1On);
    CHECK(text(dispatch(features, command(dashboard::Action::M2Mode, 0)).result, "accepted"));
    CHECK(!features.lighting.status().computed.relay1On);
    return true;
}
bool m6DispatchCannotAssertDriverPositionOrHomingSafety() {
    Features features; CHECK(initialize(features));
    CHECK(text(dispatch(features, command(dashboard::Action::M6Open)).result, "rejected"));
    CHECK(features.curtains.status().position == m6::Endpoint::Unknown);
    CHECK(reviewedCurtains(features, false));
    CHECK(text(dispatch(features, command(dashboard::Action::M6Open)).reason, "driver_unavailable"));
    CHECK(!features.curtains.status().motor.energize && !features.curtains.status().driverAvailable);
    CHECK(!features.curtains.status().clockVerified);
    return true;
}
bool m6DirectionsRepeatedCommandsAndDeadlineUseRealCore() {
    Features features; CHECK(initialize(features)); CHECK(reviewedCurtains(features));
    CHECK(text(dispatch(features, command(dashboard::Action::M6Close)).result, "already_at_target"));
    CHECK(text(dispatch(features, command(dashboard::Action::M6Open)).result, "accepted"));
    CHECK(features.curtains.status().motor.direction == m6::Direction::Opening);
    CHECK(text(dispatch(features, command(dashboard::Action::M6Open), 29999).result, "accepted"));
    features.curtains.tick(30000);
    CHECK(features.curtains.status().fault == m6::Fault::MotionTimeout);
    CHECK(!features.curtains.status().motor.energize);
    CHECK(reviewedCurtains(features, true, m6::Endpoint::Open));
    CHECK(text(dispatch(features, command(dashboard::Action::M6Close)).result, "accepted"));
    CHECK(features.curtains.status().motor.direction == m6::Direction::Closing);
    return true;
}
bool m6ReversalAndModesCannotBypassSettling() {
    Features features; CHECK(initialize(features)); CHECK(reviewedCurtains(features));
    CHECK(text(dispatch(features, command(dashboard::Action::M6Open)).result, "accepted"));
    features.curtains.ingestLimits(1, {true, true, true, false, false, true, m6::Endpoint::Neither});
    CHECK(text(dispatch(features, command(dashboard::Action::M6Close), 2).result, "requires_settling"));
    CHECK(!features.curtains.status().motor.energize);
    CHECK(text(dispatch(features, command(dashboard::Action::M6Close), 251).reason, "requires_settling"));
    CHECK(text(dispatch(features, command(dashboard::Action::M6Close), 252).result, "accepted"));
    CHECK(text(dispatch(features, command(dashboard::Action::M6Mode, 1), 253).result, "accepted"));
    CHECK(!features.curtains.status().motor.energize && features.curtains.status().mode == m6::Mode::Automatic);
    CHECK(text(dispatch(features, command(dashboard::Action::M6Open), 254).reason, "wrong_mode"));
    return true;
}
bool m6StopRemainsAcceptedWhileFaultCannotBeBypassed() {
    Features features; CHECK(initialize(features)); CHECK(reviewedCurtains(features));
    features.curtains.ingestLimits(1, {true, true, true, true, true, false, m6::Endpoint::Contradictory});
    CHECK(features.curtains.status().fault == m6::Fault::ContradictoryLimits);
    CHECK(text(dispatch(features, command(dashboard::Action::M6Open), 1).reason, "fault_latched"));
    CHECK(text(dispatch(features, command(dashboard::Action::M6Mode, 1), 1).reason, "fault_latched"));
    CHECK(text(dispatch(features, command(dashboard::Action::M6Stop), 1).result, "accepted"));
    CHECK(features.curtains.status().fault == m6::Fault::ContradictoryLimits);
    CHECK(!features.curtains.status().motor.energize);
    CHECK(text(dispatch(features, command(dashboard::Action::M6ClearFault), 1).reason, "limits_unavailable"));
    return true;
}
bool faultRecoveryRequiresCredibleInputsAndNeverResumes() {
    Features features; CHECK(initialize(features)); CHECK(reviewedCurtains(features));
    features.curtains.ingestLimits(1, {true, true, true, true, true, false, m6::Endpoint::Contradictory});
    features.curtains.ingestLimits(2, {true, true, true, false, true, true, m6::Endpoint::Closed});
    CHECK(text(dispatch(features, command(dashboard::Action::M6ClearFault), 2).result, "accepted"));
    CHECK(features.curtains.status().fault == m6::Fault::None && features.curtains.status().stopHold);
    CHECK(!features.curtains.status().motor.energize);
    features.curtains.tick(10000);
    CHECK(!features.curtains.status().motor.energize);
    return true;
}
bool queuedStopCannotBeFollowedByCancelledMovement() {
    Features features; CHECK(initialize(features)); CHECK(reviewedCurtains(features));
    CHECK(text(dispatch(features, command(dashboard::Action::M6Open)).result, "accepted"));
    dashboard::CommandQueue queue; queue.connection(1, true);
    std::uint32_t id;
    CHECK(enqueue(queue, 1, command(dashboard::Action::M6Open), id));
    CHECK(enqueue(queue, 1, command(dashboard::Action::M2Master, 1), id));
    CHECK(enqueue(queue, 1, command(dashboard::Action::M6Stop), id));
    dashboard::Pending pending;
    CHECK(queue.take(2, pending) && dashboard::isStop(pending.command));
    queue.finish(pending, dispatch(features, pending.command, 2));
    CHECK(!features.curtains.status().motor.energize && features.curtains.status().stopHold);
    CHECK(queue.take(2, pending) && pending.command.action == dashboard::Action::M2Master);
    queue.finish(pending, dispatch(features, pending.command, 2));
    CHECK(!queue.take(2, pending));
    CHECK(features.lighting.status().computed.relay1On && !features.curtains.status().motor.energize);
    CHECK(features.hallway.timeoutMs() == 10000);
    return true;
}
bool expiredAndDisconnectedWorkNeverReachesControllers() {
    Features features; CHECK(initialize(features));
    dashboard::CommandQueue queue; queue.connection(1, true);
    std::uint32_t id;
    CHECK(enqueue(queue, 0, command(dashboard::Action::M2Master, 1), id));
    dashboard::Pending pending;
    CHECK(!queue.take(1000, pending));
    CHECK(!features.lighting.status().computed.relay1On);
    CHECK(enqueue(queue, 1000, command(dashboard::Action::M2Master, 1), id));
    queue.connection(2, false); queue.connection(3, true);
    CHECK(!queue.take(1001, pending));
    CHECK(!features.lighting.status().computed.relay1On && !features.curtains.status().motor.energize);
    return true;
}
bool enumReportingHasSafeUnknownFallbacks() {
    CHECK(text(dashboard::curtainReason(static_cast<m6::BlockReason>(99)), "unknown"));
    CHECK(text(dashboard::curtainFault(static_cast<m6::Fault>(99)), "unknown"));
    CHECK(text(dashboard::curtainState(static_cast<m6::State>(99)), "unknown"));
    CHECK(text(dashboard::endpointName(static_cast<m6::Endpoint>(99)), "unknown"));
    CHECK(text(dashboard::curtainFault(m6::Fault::DriverLost), "driver_lost"));
    CHECK(text(dashboard::curtainState(m6::State::Homing), "homing"));
    CHECK(text(dashboard::directionName(m6::Direction::Closing), "closing"));
    return true;
}
}  // namespace

int main() {
    struct TestCase { const char* name; bool (*run)(); };
    const TestCase tests[] = {
        {"parse E2 timeout bounds", parsesE2TimeoutBounds},
        {"parse both feature mode choices", parsesBothFeatureModes},
        {"parse bool-only relay master and strip actions", parsesBooleanLightingActions},
        {"parse RGB brightness and all curtain actions", parsesRgbBrightnessAndCurtainActions},
        {"whitespace order and explicit byte length", whitespaceOrderAndExplicitLengthAreSupported},
        {"exact 256-byte limit and oversized rejection", exactPayloadLimitAndOverflow},
        {"null empty truncated and nonobject bodies rejected", nullEmptyAndTruncatedBodiesFailClosed},
        {"malformed JSON grammar rejected", malformedJsonGrammarIsRejected},
        {"nested escaped and non-ASCII payloads rejected", nestingEscapesAndNonAsciiAreRejected},
        {"duplicates trailing input and embedded NUL rejected", duplicatesTrailingInputAndEmbeddedNullFail},
        {"missing and extra schema fields rejected", missingRequiredAndUnknownFieldsFail},
        {"unknown features actions and safety overrides rejected", unsupportedFeaturesActionsAndSafetyOverridesFail},
        {"JSON types cannot coerce command values", booleansStringsAndIntegerTypesCannotCoerce},
        {"noninteger and overflow numeric forms rejected", nonIntegerAndOverflowNumericTokensFail},
        {"out-of-range values return range errors", rangeFailuresAreDistinctFromMalformedJson},
        {"direct forged commands fail validation", directCommandValidationRejectsForgedArguments},
        {"command classifications and parse error names", classificationAndErrorNamesAreBounded},
        {"authorization remains bound to its original network epoch", authorizationRemainsBoundToItsOriginalNetworkEpoch},
        {"queue offline and repeated validation", queueStartsOfflineAndValidatesAgain},
        {"four-command capacity and stable IDs on overflow", queueCapacityOverflowDoesNotConsumeIds},
        {"normal commands remain FIFO", normalCommandsRemainFifo},
        {"STOP has reserved capacity above full normal queue", priorityStopHasReservedCapacity},
        {"STOP cancels M6 but preserves E2 and M2 work", stopCancelsQueuedM6ButPreservesOtherFeatures},
        {"STOP cancels M6 queued before its dispatch", stopAlsoCancelsM6ArrivingBeforeItsDispatch},
        {"repeated STOP supersedes without queue growth", repeatedStopsSupersedeWithoutGrowingQueue},
        {"command age expires at exactly 1000 ms", commandAgeExpiresAtExactBoundary},
        {"expired STOP and normal work drain boundedly", stopAgeAndExpiredQueueRemovalAreBounded},
        {"queue TTL handles millis rollover", queueTtlCrossesMillisRollover},
        {"stale queue head cannot block fresh work", staleHeadIsDiscardedBeforeFreshCommand},
        {"disconnect flushes queue STOP and results", disconnectFlushesCommandsStopsAndOutcomes},
        {"same epoch observation preserves pending work", sameEpochPublicationPreservesPendingState},
        {"old-epoch result cannot enter new session", lateOldEpochOutcomeCannotPolluteNewSession},
        {"outcomes retain latest eight in order", outcomeRingRetainsLatestEightInOrder},
        {"dispatch uses real E2 timeout and activity history", dispatchUsesActualE2TimeoutAndMotionHistory},
        {"invalid or uninitialized dispatch changes no feature", invalidAndUninitializedDispatchCannotMutateFeatures},
        {"M2 manual settings dispatch through real core", m2DispatchRoutesEveryManualSettingToProductionCore},
        {"M2 automatic mode rejects manual overrides", m2ModesProtectAutomaticRulesFromManualCommands},
        {"M6 API cannot assert safety or driver capability", m6DispatchCannotAssertDriverPositionOrHomingSafety},
        {"M6 actual directions repeated requests and deadline", m6DirectionsRepeatedCommandsAndDeadlineUseRealCore},
        {"M6 reversal and modes retain settling guards", m6ReversalAndModesCannotBypassSettling},
        {"M6 STOP works without clearing critical faults", m6StopRemainsAcceptedWhileFaultCannotBeBypassed},
        {"fault recovery needs credible inputs and never resumes", faultRecoveryRequiresCredibleInputsAndNeverResumes},
        {"queued STOP cannot replay cancelled M6 movement", queuedStopCannotBeFollowedByCancelledMovement},
        {"expired and disconnected commands never dispatch", expiredAndDisconnectedWorkNeverReachesControllers},
        {"enum report helpers provide bounded fallbacks", enumReportingHasSafeUnknownFallbacks},
    };
    unsigned passed = 0;
    unsigned failed = 0;
    for (const TestCase& test : tests) {
        const bool ok = test.run();
        std::printf("%s: %s\n", ok ? "PASS" : "FAIL", test.name);
        if (ok) ++passed;
        else ++failed;
    }
    std::printf("Network command results: %u passed, %u failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
