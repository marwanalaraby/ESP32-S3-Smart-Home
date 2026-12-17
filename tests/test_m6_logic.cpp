#include "test_movement_permission.h"
#include <cstdint>
#include <cstdio>
#include <limits>

#include "../src/features/m6_curtains/m6_logic.h"
#include "../src/features/m6_curtains/m6_inputs.h"
#include "../src/features/m6_curtains/m6_motor.h"
#include "../src/features/e2_hallway/e2_logic.h"
#include "../src/features/m2_lighting/m2_logic.h"

namespace {
bool check(bool value, const char* expression, int line) {
    if (!value) std::printf("  line %d: %s\n", line, expression);
    return value;
}
#define CHECK(expression) do { \
    if (!check((expression), #expression, __LINE__)) return false; \
} while (false)

m6::Config configured() {
    m6::Config c = m6::defaultConfig();
    c.directionVerified = true;
    c.homingDirection = m6::Direction::Closing;
    // Isolate control deadlines; dedicated cases below test short freshness.
    c.limitFreshnessMs = 100000;
    c.lightFreshnessMs = 100000;
    return c;
}
m6::LimitSnapshot limits(m6::Endpoint endpoint) {
    return {true, true, true, endpoint == m6::Endpoint::Open,
            endpoint == m6::Endpoint::Closed, true, endpoint};
}
m6::LightSnapshot light(float lux) { return {true, true, true, lux}; }
bool ready(m6::CurtainLogic& logic, m6::Endpoint endpoint = m6::Endpoint::Closed,
           m6::Config c = configured(), std::uint32_t now = 0) {
    if (!logic.begin(now, c)) return false;
    logic.ingestLimits(now, limits(endpoint));
    logic.setDriverAvailable(now, true); logic.bindMovementPermission(&testMovementPermission());
    return true;
}
void depart(m6::CurtainLogic& logic, std::uint32_t now) {
    logic.ingestLimits(now, limits(m6::Endpoint::Neither));
}
std::uint32_t after(std::uint32_t now, std::uint32_t elapsed) {
    return static_cast<std::uint32_t>(now + elapsed);
}
bool off(const m6::CurtainLogic& logic) {
    return !logic.status().motor.energize && logic.status().motor.direction == m6::Direction::Stopped;
}

bool startupIsUnknownAndNeverHomesAutomatically() {
    m6::CurtainLogic logic;
    CHECK(!logic.status().initialized && off(logic));
    CHECK(logic.status().position == m6::Endpoint::Unknown);
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Rejected);
    CHECK(logic.begin(0, m6::defaultConfig()));
    logic.tick(100000);
    CHECK(logic.status().mode == m6::Mode::Manual);
    CHECK(logic.status().state == m6::State::UnknownPosition);
    CHECK(logic.status().position == m6::Endpoint::Unknown && off(logic));
    CHECK(!logic.status().driverAvailable && !logic.config().directionVerified);
    CHECK(logic.config().homingDirection == m6::Direction::Stopped);
    CHECK(logic.command(100000, m6::Command::Home) == m6::Result::Rejected);
    return true;
}

bool credibleEndpointEvidenceEstablishesPosition() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.status().state == m6::State::Closed);
    CHECK(logic.status().position == m6::Endpoint::Closed && off(logic));
    logic.ingestLimits(1, limits(m6::Endpoint::Open));
    CHECK(logic.status().state == m6::State::Open);
    CHECK(logic.status().position == m6::Endpoint::Open);
    depart(logic, 2);
    CHECK(logic.status().position == m6::Endpoint::Unknown);
    CHECK(off(logic));
    return true;
}

bool manualOpenAndCloseHaveCorrectDirectionRequests() {
    m6::CurtainLogic opening;
    CHECK(ready(opening));
    CHECK(opening.command(0, m6::Command::Open) == m6::Result::Accepted);
    CHECK(opening.status().state == m6::State::Opening);
    CHECK(opening.status().motor.direction == m6::Direction::Opening);
    CHECK(opening.status().motor.energize && opening.status().source == m6::Source::Manual);
    CHECK(opening.status().position == m6::Endpoint::Unknown);
    m6::CurtainLogic closing;
    CHECK(ready(closing, m6::Endpoint::Open));
    CHECK(closing.command(0, m6::Command::Close) == m6::Result::Accepted);
    CHECK(closing.status().state == m6::State::Closing);
    CHECK(closing.status().motor.direction == m6::Direction::Closing);
    return true;
}

bool commandsAtEndpointAreIdempotentWithoutDriver() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    logic.setDriverAvailable(0, false); logic.bindMovementPermission(&testMovementPermission());
    CHECK(logic.command(0, m6::Command::Close) == m6::Result::AlreadyAtTarget);
    CHECK(logic.command(1, m6::Command::Close) == m6::Result::AlreadyAtTarget);
    CHECK(off(logic) && logic.status().position == m6::Endpoint::Closed);
    return true;
}

bool unknownPositionOnlyAllowsExplicitReviewedManualSeek() {
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Neither));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    CHECK(logic.status().state == m6::State::Opening);
    m6::Config c = configured();
    c.directionVerified = false;
    CHECK(ready(logic, m6::Endpoint::Neither, c));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Rejected);
    CHECK(logic.status().lastReject == m6::BlockReason::DirectionUnverified && off(logic));
    return true;
}

bool unavailableDriverNeverReportsMovingOrResumesOnRecovery() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    logic.setDriverAvailable(0, false); logic.bindMovementPermission(&testMovementPermission());
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Rejected);
    CHECK(logic.status().lastReject == m6::BlockReason::DriverUnavailable && off(logic));
    logic.setDriverAvailable(1, true); logic.bindMovementPermission(&testMovementPermission());
    logic.tick(2);
    CHECK(off(logic));
    CHECK(logic.command(2, m6::Command::Open) == m6::Result::Accepted);
    return true;
}

bool repeatedMovementDoesNotExtendMotionDeadline() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    CHECK(logic.command(29999, m6::Command::Open) == m6::Result::Accepted);
    CHECK(logic.status().motor.energize);
    logic.tick(30000);
    CHECK(logic.status().fault == m6::Fault::MotionTimeout);
    CHECK(logic.status().state == m6::State::Fault && off(logic));
    return true;
}

bool stopIsStickyAndManualRestartNeedsSettling() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    depart(logic, 1);
    CHECK(logic.command(100, m6::Command::Stop) == m6::Result::Accepted);
    CHECK(logic.status().stopHold && off(logic));
    logic.tick(200);
    CHECK(off(logic));
    CHECK(logic.command(349, m6::Command::Close) == m6::Result::Rejected);
    CHECK(logic.status().lastReject == m6::BlockReason::RequiresSettling);
    CHECK(logic.command(350, m6::Command::Close) == m6::Result::Accepted);
    CHECK(logic.status().motor.direction == m6::Direction::Closing);
    return true;
}

bool reversalStopsAndNeverQueuesAutomaticResume() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    depart(logic, 1);
    CHECK(logic.command(100, m6::Command::Close) == m6::Result::RequiresSettling);
    CHECK(off(logic) && logic.status().stopHold);
    logic.tick(350);
    CHECK(off(logic));
    CHECK(logic.command(350, m6::Command::Close) == m6::Result::Accepted);
    return true;
}

bool rawDestinationImmediatelyStopsThenStableEvidenceFinalizes() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    depart(logic, 1);
    logic.ingestLimits(100, {true, true, true, true, false, false, m6::Endpoint::Unknown});
    CHECK(off(logic) && logic.status().position == m6::Endpoint::Unknown);
    logic.ingestLimits(130, limits(m6::Endpoint::Open));
    CHECK(off(logic) && logic.status().position == m6::Endpoint::Open);
    CHECK(logic.status().state == m6::State::Open && !logic.status().stopHold);
    return true;
}

bool bouncingDestinationDoesNotResumeOrAssumeEndpoint() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    depart(logic, 1);
    logic.ingestLimits(100, {true, true, true, true, false, false, m6::Endpoint::Unknown});
    depart(logic, 101);
    logic.tick(1000);
    CHECK(off(logic) && logic.status().stopHold);
    CHECK(logic.status().position == m6::Endpoint::Unknown);
    return true;
}

bool closedDestinationAlsoStopsImmediately() {
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Open));
    CHECK(logic.command(0, m6::Command::Close) == m6::Result::Accepted);
    depart(logic, 1);
    logic.ingestLimits(100, {true, true, true, false, true, false, m6::Endpoint::Unknown});
    CHECK(off(logic));
    logic.ingestLimits(130, limits(m6::Endpoint::Closed));
    CHECK(logic.status().position == m6::Endpoint::Closed);
    CHECK(logic.status().state == m6::State::Closed);
    return true;
}

bool contradictoryAndInvalidLimitsLatchEvenWhileIdle() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    logic.ingestLimits(1, {true, true, true, true, true, false, m6::Endpoint::Unknown});
    CHECK(logic.status().fault == m6::Fault::ContradictoryLimits && off(logic));
    CHECK(logic.setMode(2, m6::Mode::Automatic) == m6::Result::Rejected);
    CHECK(logic.command(2, m6::Command::Open) == m6::Result::Rejected);
    CHECK(logic.command(2, m6::Command::Stop) == m6::Result::Accepted);
    CHECK(logic.status().fault == m6::Fault::ContradictoryLimits);
    CHECK(logic.clearFault(2) == m6::Result::Rejected);
    CHECK(ready(logic));
    logic.ingestLimits(1, {true, false, true, false, false, false, m6::Endpoint::Unknown});
    CHECK(logic.status().fault == m6::Fault::InvalidLimits && off(logic));
    return true;
}

bool inconsistentQualifiedEndpointIsAnInvalidLimitFault() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    logic.ingestLimits(1, {true, true, true, false, false, true, m6::Endpoint::Open});
    CHECK(logic.status().fault == m6::Fault::InvalidLimits && off(logic));
    CHECK(ready(logic));
    logic.ingestLimits(1, {true, true, true, false, false, true, static_cast<m6::Endpoint>(99)});
    CHECK(logic.status().fault == m6::Fault::InvalidLimits && off(logic));
    return true;
}

bool releasedSourceLimitReassertionLatchesUnexpectedLimit() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    logic.ingestLimits(1, limits(m6::Endpoint::Closed));  // Initial departure is allowed.
    CHECK(logic.status().fault == m6::Fault::None);
    depart(logic, 2);
    logic.ingestLimits(3, limits(m6::Endpoint::Closed));
    CHECK(logic.status().fault == m6::Fault::UnexpectedLimit && off(logic));
    return true;
}

bool unavailableLimitsBlockIdleAndLatchWhenMoving() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    const m6::LimitSnapshot unavailable = {false, false, false, false, false, false, m6::Endpoint::Unknown};
    logic.ingestLimits(1, unavailable);
    CHECK(logic.status().fault == m6::Fault::None && off(logic));
    CHECK(logic.status().position == m6::Endpoint::Unknown);
    CHECK(logic.command(1, m6::Command::Open) == m6::Result::Rejected);
    CHECK(ready(logic));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    logic.ingestLimits(1, unavailable);
    CHECK(logic.status().fault == m6::Fault::LimitsLost && off(logic));
    return true;
}

bool limitFreshnessLossStopsAtExactBoundary() {
    m6::Config c = configured();
    c.limitFreshnessMs = 100;
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Closed, c));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    logic.tick(99);
    CHECK(logic.status().motor.energize);
    logic.tick(100);
    CHECK(logic.status().fault == m6::Fault::LimitsLost && off(logic));
    return true;
}

bool driverLossRequiresResolvedCauseAndExplicitRecovery() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    depart(logic, 1);
    logic.setDriverAvailable(2, false); logic.bindMovementPermission(&testMovementPermission());
    CHECK(logic.status().fault == m6::Fault::DriverLost && off(logic));
    CHECK(logic.clearFault(2) == m6::Result::Rejected);
    logic.setDriverAvailable(3, true); logic.bindMovementPermission(&testMovementPermission());
    CHECK(logic.status().fault == m6::Fault::DriverLost);
    CHECK(logic.clearFault(3) == m6::Result::Accepted);
    CHECK(logic.status().fault == m6::Fault::None && logic.status().stopHold && off(logic));
    logic.tick(10000);
    CHECK(off(logic));
    return true;
}

bool explicitHomingIsBoundedAndStopCancelsIt() {
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Neither));
    CHECK(logic.command(0, m6::Command::Home) == m6::Result::Accepted);
    CHECK(logic.status().state == m6::State::Homing);
    CHECK(logic.status().motor.direction == m6::Direction::Closing);
    CHECK(logic.status().source == m6::Source::Homing);
    logic.tick(14999);
    CHECK(logic.status().motor.energize);
    logic.tick(15000);
    CHECK(logic.status().fault == m6::Fault::HomingTimeout && off(logic));
    CHECK(ready(logic, m6::Endpoint::Neither));
    CHECK(logic.command(0, m6::Command::Home) == m6::Result::Accepted);
    CHECK(logic.command(1, m6::Command::Stop) == m6::Result::Accepted);
    logic.tick(20000);
    CHECK(logic.status().fault == m6::Fault::None && off(logic));
    CHECK(logic.status().position == m6::Endpoint::Unknown && logic.status().stopHold);
    return true;
}

bool homingCanOnlyEstablishPositionThroughEndpointEvidence() {
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Neither));
    CHECK(logic.command(0, m6::Command::Home) == m6::Result::Accepted);
    logic.tick(1000);
    CHECK(logic.status().position == m6::Endpoint::Unknown);
    logic.ingestLimits(1001, limits(m6::Endpoint::Closed));
    CHECK(off(logic) && logic.status().position == m6::Endpoint::Closed);
    CHECK(logic.status().state == m6::State::Closed);
    return true;
}

bool invalidCommandsAndModesDoNotClearFaultOrChangeMotion() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.command(0, static_cast<m6::Command>(99)) == m6::Result::Rejected);
    CHECK(logic.status().lastReject == m6::BlockReason::InvalidCommand);
    CHECK(logic.status().fault == m6::Fault::None && off(logic));
    CHECK(logic.setMode(0, static_cast<m6::Mode>(99)) == m6::Result::Rejected);
    CHECK(logic.status().mode == m6::Mode::Manual);
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    CHECK(logic.command(1, static_cast<m6::Command>(99)) == m6::Result::Rejected);
    CHECK(logic.status().motor.direction == m6::Direction::Opening);
    return true;
}

bool reinitializationNeverRestoresMovementOrPosition() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    CHECK(logic.begin(1, configured()));
    CHECK(logic.status().position == m6::Endpoint::Unknown && off(logic));
    CHECK(!logic.status().driverAvailable && !logic.status().clockVerified);
    CHECK(logic.status().state == m6::State::UnknownPosition);
    return true;
}

bool brightAndDarkAutomaticDirectionsRequireStableDuration() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    logic.ingestLight(0, light(500));
    logic.tick(0);
    logic.tick(1999);
    CHECK(off(logic));
    logic.tick(2000);
    CHECK(logic.status().motor.direction == m6::Direction::Opening);
    CHECK(logic.status().source == m6::Source::Light);
    CHECK(ready(logic, m6::Endpoint::Open));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    logic.ingestLight(0, light(100));
    logic.tick(0);
    logic.tick(2000);
    CHECK(logic.status().motor.direction == m6::Direction::Closing);
    return true;
}

bool automaticMappingCanBeReversed() {
    m6::Config c = configured();
    c.brightOpens = false;
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Open, c));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    logic.ingestLight(0, light(500));
    logic.tick(0);
    logic.tick(2000);
    CHECK(logic.status().motor.direction == m6::Direction::Closing);
    return true;
}

bool lightHysteresisAndConditionChangesResetDwell() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    logic.ingestLight(0, light(300));
    logic.tick(0);
    logic.tick(3000);
    CHECK(off(logic));  // Initial band is not classified as bright or dark.
    logic.ingestLight(3001, light(500));
    logic.tick(3001);
    logic.ingestLight(4000, light(300));
    logic.tick(5000);
    CHECK(off(logic));
    logic.tick(5001);
    CHECK(logic.status().motor.direction == m6::Direction::Opening);
    CHECK(ready(logic));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    logic.ingestLight(0, light(500)); logic.tick(0);
    logic.ingestLight(1999, light(100)); logic.tick(1999);
    logic.ingestLight(2000, light(500)); logic.tick(2000);
    logic.tick(3999);
    CHECK(off(logic));
    logic.tick(4000);
    CHECK(logic.status().motor.direction == m6::Direction::Opening);
    return true;
}

bool automaticAtEndpointDoesNotStartRepeatedMovement() {
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Open));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    logic.ingestLight(0, light(1000));
    logic.tick(0); logic.tick(2000); logic.tick(10000);
    CHECK(off(logic) && logic.status().position == m6::Endpoint::Open);
    CHECK(logic.status().fault == m6::Fault::None);
    return true;
}

bool automaticUnknownPositionRequiresRecovery() {
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Neither));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    logic.ingestLight(0, light(1000)); logic.tick(0); logic.tick(2000);
    CHECK(off(logic) && logic.status().lastReject == m6::BlockReason::HomeRequired);
    CHECK(logic.command(2000, m6::Command::Home) == m6::Result::Rejected);
    return true;
}

bool invalidLuxAndDisconnectionNeverMeanDarkness() {
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Open));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    const float bad[] = {-1.0F, 60000.0F, std::numeric_limits<float>::quiet_NaN(),
                         std::numeric_limits<float>::infinity()};
    std::uint32_t now = 0;
    for (float lux : bad) {
        logic.ingestLight(now, light(lux));
        logic.tick(now); logic.tick(now + 3000U);
        CHECK(!logic.status().light.valid && off(logic));
        now += 4000;
    }
    logic.ingestLight(now, {false, false, false, 0});
    logic.tick(now + 3000U);
    CHECK(off(logic));
    return true;
}

bool lightFailureStopsOnlyLightSourcedMovementAndRequiresRearm() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    logic.ingestLight(0, light(1000)); logic.tick(0); logic.tick(2000);
    CHECK(logic.status().motor.energize);
    depart(logic, 2001);
    logic.ingestLight(2002, {false, false, false, 0});
    CHECK(off(logic) && logic.status().stopHold);
    logic.ingestLight(2003, light(1000)); logic.tick(10000);
    CHECK(off(logic));
    CHECK(ready(logic));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    logic.ingestLight(1, {false, false, false, 0});
    CHECK(logic.status().motor.energize);  // Manual does not depend on ambient light.
    return true;
}

bool staleLightStopsAtDeadlineAndCannotReviveOnClockWrap() {
    m6::Config c = configured();
    c.autoStableMs = 1;
    c.lightFreshnessMs = 100;
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Closed, c));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    logic.ingestLight(250, light(1000)); logic.tick(250); logic.tick(251);
    CHECK(logic.status().motor.energize);
    logic.tick(349);
    CHECK(logic.status().motor.energize);
    logic.tick(350);
    CHECK(off(logic) && logic.status().stopHold && !logic.status().light.fresh);
    logic.tick(0x70000000U); logic.tick(0xe0000000U); logic.tick(250);
    CHECK(off(logic) && !logic.status().light.fresh);
    return true;
}

bool automaticReversalStopsWithoutQueuedDirection() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    logic.ingestLight(0, light(1000)); logic.tick(0); logic.tick(2000);
    depart(logic, 2001);
    logic.ingestLight(2002, light(0)); logic.tick(2002); logic.tick(4002);
    CHECK(off(logic) && logic.status().stopHold);
    logic.tick(10000);
    CHECK(off(logic));
    return true;
}

bool cooldownRequiresNewStableConditionAfterEndpoint() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    logic.ingestLight(0, light(1000)); logic.tick(0); logic.tick(2000);
    depart(logic, 2001);
    logic.ingestLimits(2100, limits(m6::Endpoint::Open));
    CHECK(off(logic) && logic.status().position == m6::Endpoint::Open);
    logic.ingestLight(2101, light(0)); logic.tick(2101); logic.tick(7099);
    CHECK(off(logic));
    logic.tick(7100);
    logic.tick(9099);
    CHECK(off(logic));
    logic.tick(9100);
    CHECK(logic.status().motor.direction == m6::Direction::Closing);
    return true;
}

bool modeTransitionsStopAndStopDominatesAutomaticRequests() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    depart(logic, 1);
    CHECK(logic.setMode(2, m6::Mode::Automatic) == m6::Result::Accepted);
    CHECK(off(logic) && !logic.status().light.fresh);
    CHECK(logic.command(3, m6::Command::Stop) == m6::Result::Accepted);
    logic.ingestLight(4, light(1000)); logic.tick(10000);
    CHECK(off(logic) && logic.status().stopHold);
    CHECK(logic.setMode(10000, m6::Mode::Manual) == m6::Result::Accepted);
    CHECK(off(logic));
    return true;
}

bool scheduleRequiresClockValidActionFreshnessAndSequence() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    CHECK(logic.submitSchedule(250, {m6::Command::Open, 1, 0}) == m6::Result::Rejected);
    CHECK(logic.status().lastScheduleSequence == 0);
    logic.setClockVerified(250, true);
    CHECK(logic.submitSchedule(250, {m6::Command::Stop, 1, 0}) == m6::Result::Rejected);
    CHECK(logic.submitSchedule(250, {m6::Command::Home, 1, 0}) == m6::Result::Rejected);
    CHECK(logic.submitSchedule(250, {m6::Command::Open, 0, 0}) == m6::Result::Rejected);
    CHECK(logic.submitSchedule(250, {m6::Command::Open, 1, 2001}) == m6::Result::Rejected);
    CHECK(logic.status().lastScheduleSequence == 0 && off(logic));
    CHECK(logic.submitSchedule(250, {m6::Command::Open, 1, 2000}) == m6::Result::Accepted);
    CHECK(logic.status().source == m6::Source::Schedule);
    CHECK(logic.submitSchedule(251, {m6::Command::Open, 1, 0}) == m6::Result::Rejected);
    CHECK(logic.status().lastReject == m6::BlockReason::DuplicateSchedule);
    return true;
}

bool consumedScheduleIdsSurviveModeAndStopRestrictions() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    logic.setClockVerified(0, true);
    CHECK(logic.submitSchedule(0, {m6::Command::Open, 1, 0}) == m6::Result::Rejected);
    CHECK(logic.status().lastScheduleSequence == 1);
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    CHECK(logic.submitSchedule(250, {m6::Command::Open, 1, 0}) == m6::Result::Rejected);
    CHECK(logic.submitSchedule(250, {m6::Command::Close, 2, 0}) == m6::Result::AlreadyAtTarget);
    CHECK(logic.command(250, m6::Command::Stop) == m6::Result::Accepted);
    CHECK(logic.submitSchedule(300, {m6::Command::Close, 3, 0}) == m6::Result::Rejected);
    CHECK(logic.status().lastScheduleSequence == 3 && off(logic));
    CHECK(logic.setMode(500, m6::Mode::Automatic) == m6::Result::Accepted);
    CHECK(logic.submitSchedule(750, {m6::Command::Close, 3, 0}) == m6::Result::Rejected);
    CHECK(logic.submitSchedule(750, {m6::Command::Close, 4, 0}) == m6::Result::AlreadyAtTarget);
    return true;
}

bool clockLossStopsScheduledMotionWithoutReplayingOnRestore() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    logic.setClockVerified(250, true);
    CHECK(logic.submitSchedule(250, {m6::Command::Open, 1, 0}) == m6::Result::Accepted);
    depart(logic, 251);
    logic.setClockVerified(300, false);
    CHECK(off(logic) && logic.status().stopHold);
    logic.setClockVerified(301, true); logic.tick(10000);
    CHECK(off(logic));
    CHECK(logic.submitSchedule(10000, {m6::Command::Open, 2, 0}) == m6::Result::Rejected);
    CHECK(logic.status().lastScheduleSequence == 2);
    return true;
}

bool scheduleSuppressesLightButNeverBypassesFaultRestrictions() {
    m6::CurtainLogic logic;
    CHECK(ready(logic));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    logic.setClockVerified(250, true);
    CHECK(logic.submitSchedule(250, {m6::Command::Open, 1, 0}) == m6::Result::Accepted);
    depart(logic, 251);
    logic.ingestLight(252, light(0)); logic.tick(252); logic.tick(3000);
    CHECK(logic.status().source == m6::Source::Schedule);
    CHECK(logic.status().motor.direction == m6::Direction::Opening);
    logic.ingestLimits(3001, {true, true, true, true, true, false, m6::Endpoint::Unknown});
    CHECK(off(logic) && logic.status().fault == m6::Fault::ContradictoryLimits);
    CHECK(logic.submitSchedule(3002, {m6::Command::Open, 2, 0}) == m6::Result::Rejected);
    CHECK(logic.status().lastScheduleSequence == 2);
    return true;
}

bool actualLimitDebouncerStopsPlannerBeforeEndpointConfirmation() {
    m6::LimitInputs input;
    CHECK(input.begin(0, {30, 250, true, true, true}));
    input.ingest(0, {true, true, false, true});
    input.ingest(30, {true, true, false, true});
    CHECK(input.status().debounced);
    m6::CurtainLogic logic;
    CHECK(logic.begin(30, configured()));
    logic.ingestLimits(30, input.status()); logic.setDriverAvailable(30, true); logic.bindMovementPermission(&testMovementPermission());
    CHECK(logic.command(30, m6::Command::Open) == m6::Result::Accepted);
    m6::StepPlanner planner; planner.begin(30); planner.update(30, logic.status().motor);
    planner.update(33, logic.status().motor);
    CHECK(planner.status().stepDue && planner.status().mask != 0);
    input.ingest(40, {true, true, false, false}); logic.ingestLimits(40, input.status());
    input.ingest(70, {true, true, false, false}); logic.ingestLimits(70, input.status());
    input.ingest(80, {true, true, true, false}); logic.ingestLimits(80, input.status());
    CHECK(!input.status().debounced && off(logic));
    planner.update(80, logic.status().motor);
    CHECK(planner.status().mask == 0 && !planner.status().stepDue);
    CHECK(logic.status().position == m6::Endpoint::Unknown);
    input.ingest(110, {true, true, true, false}); logic.ingestLimits(110, input.status());
    CHECK(logic.status().position == m6::Endpoint::Open && off(logic));
    return true;
}

bool actualStepBudgetFaultAndInhibitedMotorRemainLogical() {
    m6::Config c = configured(); c.maxSteps = 2;
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Closed, c));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    m6::StepPlanner planner; m6::MotorOutputs output;
    planner.begin(0); planner.update(0, logic.status().motor);
    planner.update(3, logic.status().motor); output.apply(planner.status());
    CHECK(planner.status().logicalSteps == 1 && planner.status().stepDue);
    planner.update(6, logic.status().motor); planner.update(7, logic.status().motor);
    CHECK(planner.status().budgetExhausted && planner.status().mask == 0);
    logic.reportStepBudgetExceeded(7);
    CHECK(logic.status().fault == m6::Fault::StepBudgetExceeded && off(logic));
    planner.update(7, logic.status().motor); output.apply(planner.status());
    CHECK(!output.status().hardwareEnabled && output.status().driverImplemented);
    CHECK(!output.status().physicalStateKnown && !output.status().transmissionAttempted);
    CHECK(output.status().lastLogicalMask == 0);
    CHECK(logic.status().position == m6::Endpoint::Unknown);
    return true;
}

bool motionAndHomingDeadlinesHandleMillisRollover() {
    const std::uint32_t start = UINT32_MAX - 100U;
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Closed, configured(), start));
    CHECK(logic.command(start, m6::Command::Open) == m6::Result::Accepted);
    logic.tick(after(start, 29999)); CHECK(logic.status().motor.energize);
    logic.tick(after(start, 30000)); CHECK(logic.status().fault == m6::Fault::MotionTimeout);
    CHECK(ready(logic, m6::Endpoint::Neither, configured(), start));
    CHECK(logic.command(start, m6::Command::Home) == m6::Result::Accepted);
    logic.tick(after(start, 14999)); CHECK(logic.status().motor.energize);
    logic.tick(after(start, 15000)); CHECK(logic.status().fault == m6::Fault::HomingTimeout);
    return true;
}

bool dwellAndSettlingHandleMillisRollover() {
    const std::uint32_t start = UINT32_MAX - 100U;
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Closed, configured(), start));
    CHECK(logic.setMode(start, m6::Mode::Automatic) == m6::Result::Accepted);
    logic.ingestLight(start, light(1000)); logic.tick(start);
    logic.tick(after(start, 1999)); CHECK(off(logic));
    logic.tick(after(start, 2000)); CHECK(logic.status().motor.energize);
    CHECK(ready(logic, m6::Endpoint::Closed, configured(), start));
    CHECK(logic.command(start, m6::Command::Open) == m6::Result::Accepted);
    depart(logic, after(start, 1));
    CHECK(logic.command(after(start, 2), m6::Command::Close) == m6::Result::RequiresSettling);
    CHECK(logic.command(after(start, 251), m6::Command::Close) == m6::Result::Rejected);
    CHECK(logic.command(after(start, 252), m6::Command::Close) == m6::Result::Accepted);
    return true;
}

bool invalidConfigurationFailsSafeAndDoesNotRetainOldMotion() {
    m6::CurtainLogic logic;
    m6::Config c = configured();
    CHECK(ready(logic)); CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    c.motionTimeoutMs = 0; CHECK(!logic.begin(1, c)); CHECK(off(logic) && !logic.status().initialized);
    c = configured(); c.homingTimeoutMs = 0x80000000U; CHECK(!logic.begin(0, c));
    c = configured(); c.maxSteps = 0; CHECK(!logic.begin(0, c));
    c = configured(); c.stepIntervalMs = 0; CHECK(!logic.begin(0, c));
    c = configured(); c.limitFreshnessMs = 0; CHECK(!logic.begin(0, c));
    c = configured(); c.lightFreshnessMs = 0; CHECK(!logic.begin(0, c));
    c = configured(); c.autoStableMs = 0; CHECK(!logic.begin(0, c));
    c = configured(); c.reversalSettlingMs = 0; CHECK(!logic.begin(0, c));
    c = configured(); c.minMoveCooldownMs = 0; CHECK(!logic.begin(0, c));
    c = configured(); c.scheduleMaxAgeMs = 0; CHECK(!logic.begin(0, c));
    c = configured(); c.closeDarkLux = -1; CHECK(!logic.begin(0, c));
    c = configured(); c.closeDarkLux = c.openBrightLux; CHECK(!logic.begin(0, c));
    c = configured(); c.openBrightLux = std::numeric_limits<float>::infinity(); CHECK(!logic.begin(0, c));
    c = configured(); c.maxLux = std::numeric_limits<float>::quiet_NaN(); CHECK(!logic.begin(0, c));
    c = configured(); c.homingDirection = static_cast<m6::Direction>(99); CHECK(!logic.begin(0, c));
    CHECK(off(logic));
    return true;
}

bool longRunningIdleDoesNotRevalidateStaleEndpoints() {
    m6::Config c = configured(); c.limitFreshnessMs = 100;
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Closed, c));
    logic.tick(100);
    CHECK(logic.status().position == m6::Endpoint::Unknown);
    logic.tick(0x70000000U); logic.tick(0xe0000000U); logic.tick(0);
    CHECK(!logic.status().limits.fresh && logic.status().position == m6::Endpoint::Unknown);
    CHECK(off(logic));
    logic.ingestLimits(1, limits(m6::Endpoint::Closed));
    CHECK(logic.status().position == m6::Endpoint::Closed && off(logic));
    return true;
}

bool productionE2M2AndM6StatesRemainIndependent() {
    e2::HallwayLogic hallway;
    m2::LightingLogic room;
    m6::CurtainLogic curtains;
    CHECK(hallway.begin(0, {10000, 0}));
    CHECK(room.begin(0, m2::defaultConfig()));
    CHECK(room.setMaster(1));
    CHECK(ready(curtains));
    CHECK(curtains.command(0, m6::Command::Open) == m6::Result::Accepted);
    CHECK(!hallway.status().lightOn && room.status().computed.relay1On);
    hallway.update(1, true);
    curtains.ingestLimits(1, {true, false, true, false, false, false, m6::Endpoint::Unknown});
    CHECK(curtains.status().fault == m6::Fault::InvalidLimits && off(curtains));
    CHECK(hallway.status().lightOn && room.status().computed.relay1On);
    CHECK(room.setMaster(0));
    CHECK(curtains.status().fault == m6::Fault::InvalidLimits);
    CHECK(hallway.status().lightOn && hallway.timeoutMs() == 10000);
    return true;
}

bool cachedQualifiedLimitPublicationCannotRenewCoreFreshness() {
    m6::LimitInputs input;
    CHECK(input.begin(0, {1, 1000, true, true, true}));
    input.ingest(0, {true, true, false, true});
    input.ingest(1, {true, true, false, true});
    CHECK(input.status().valid && input.status().debounced);
    m6::Config c = configured();
    c.limitFreshnessMs = 100;
    m6::CurtainLogic logic;
    CHECK(logic.begin(1, c));
    m6::publishLimits(logic, 1, input.status(), true);
    logic.setDriverAvailable(1, true); logic.bindMovementPermission(&testMovementPermission());
    CHECK(logic.command(1, m6::Command::Open) == m6::Result::Accepted);
    input.tick(50);
    m6::publishLimits(logic, 50, input.status(), false);
    logic.tick(50);
    CHECK(logic.status().motor.energize);
    input.tick(100);
    m6::publishLimits(logic, 100, input.status(), false);
    logic.tick(100);
    CHECK(logic.status().motor.energize);
    input.tick(101);
    CHECK(input.status().fresh && input.status().valid);
    m6::publishLimits(logic, 101, input.status(), false);
    logic.tick(101);
    CHECK(!logic.status().limits.fresh);
    CHECK(logic.status().fault == m6::Fault::LimitsLost && off(logic));
    return true;
}

bool cachedQualifiedLightPublicationCannotRenewCoreFreshness() {
    m6::LightInputs input;
    CHECK(input.begin(0, {1, 1000, 54612.0F}));
    m6::Config c = configured();
    c.autoStableMs = 1;
    c.lightFreshnessMs = 100;
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Closed, c));
    CHECK(logic.setMode(0, m6::Mode::Automatic) == m6::Result::Accepted);
    input.ingest(250, {true, true, 1000.0F});
    m6::publishLight(logic, 250, input.status(), true);
    logic.tick(250); logic.tick(251);
    CHECK(logic.status().source == m6::Source::Light && logic.status().motor.energize);
    input.tick(300);
    m6::publishLight(logic, 300, input.status(), false);
    logic.tick(300);
    CHECK(logic.status().motor.energize);
    input.tick(349);
    m6::publishLight(logic, 349, input.status(), false);
    logic.tick(349);
    CHECK(logic.status().motor.energize);
    input.tick(350);
    CHECK(input.status().fresh && input.status().valid);
    m6::publishLight(logic, 350, input.status(), false);
    logic.tick(350);
    CHECK(!logic.status().light.fresh && logic.status().stopHold && off(logic));
    CHECK(logic.status().blockReason == m6::BlockReason::LightUnavailable);
    return true;
}

bool postTransactionClockStopsExpiredMotionBeforePlannerPhase() {
    m6::Config c = configured();
    c.motionTimeoutMs = 10;
    m6::CurtainLogic logic;
    CHECK(ready(logic, m6::Endpoint::Closed, c));
    CHECK(logic.command(0, m6::Command::Open) == m6::Result::Accepted);
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, logic.status().motor);
    logic.tick(3); planner.update(3, logic.status().motor);
    CHECK(planner.status().stepDue && planner.status().logicalSteps == 1);

    // A real limit acquisition precedes a bounded I2C transaction. Its return
    // crosses the motion deadline; the post-I/O service must use the new clock.
    const std::uint32_t beforeTransaction = 9;
    m6::publishLimits(logic, beforeTransaction, limits(m6::Endpoint::Neither), true);
    CHECK(logic.status().motor.energize);
    const std::uint32_t transactionCompleted = 11;
    m6::publishLight(logic, transactionCompleted, {false, false, false, 0.0F}, false);
    logic.tick(transactionCompleted);
    CHECK(logic.status().fault == m6::Fault::MotionTimeout && off(logic));
    planner.update(transactionCompleted, logic.status().motor);
    CHECK(!planner.status().stepDue && planner.status().mask == 0);
    CHECK(planner.status().logicalSteps == 1);  // No overdue physical intent phase.
    return true;
}

struct TestCase { const char* name; bool (*run)(); };
}  // namespace

int main() {
    const TestCase tests[] = {
        {"startup is unknown and never automatically homes", startupIsUnknownAndNeverHomesAutomatically},
        {"credible endpoints alone establish known position", credibleEndpointEvidenceEstablishesPosition},
        {"manual Open and Close have correct logical direction", manualOpenAndCloseHaveCorrectDirectionRequests},
        {"endpoint commands are idempotent without driver", commandsAtEndpointAreIdempotentWithoutDriver},
        {"unknown position permits only reviewed explicit manual seek", unknownPositionOnlyAllowsExplicitReviewedManualSeek},
        {"driver unavailable blocks without automatic replay", unavailableDriverNeverReportsMovingOrResumesOnRecovery},
        {"repeated movement cannot extend motion deadline", repeatedMovementDoesNotExtendMotionDeadline},
        {"STOP is sticky and restart needs settling", stopIsStickyAndManualRestartNeedsSettling},
        {"reversal stops and never queues a resume", reversalStopsAndNeverQueuesAutomaticResume},
        {"raw OPEN limit stops before stable endpoint confirmation", rawDestinationImmediatelyStopsThenStableEvidenceFinalizes},
        {"bouncing destination never resumes or assumes endpoint", bouncingDestinationDoesNotResumeOrAssumeEndpoint},
        {"raw CLOSED limit also stops immediately", closedDestinationAlsoStopsImmediately},
        {"contradictory and invalid limits latch even idle", contradictoryAndInvalidLimitsLatchEvenWhileIdle},
        {"inconsistent qualified endpoint is an invalid-limit fault", inconsistentQualifiedEndpointIsAnInvalidLimitFault},
        {"released source reassertion faults while departing", releasedSourceLimitReassertionLatchesUnexpectedLimit},
        {"unavailable limits block idle and fault during motion", unavailableLimitsBlockIdleAndLatchWhenMoving},
        {"limit freshness loss stops at exact boundary", limitFreshnessLossStopsAtExactBoundary},
        {"driver loss needs resolved cause and explicit recovery", driverLossRequiresResolvedCauseAndExplicitRecovery},
        {"explicit homing has separate deadline and STOP cancels", explicitHomingIsBoundedAndStopCancelsIt},
        {"homing position comes only from endpoint evidence", homingCanOnlyEstablishPositionThroughEndpointEvidence},
        {"invalid commands and modes cannot change motion", invalidCommandsAndModesDoNotClearFaultOrChangeMotion},
        {"reinitialization never restores movement or position", reinitializationNeverRestoresMovementOrPosition},
        {"bright and dark auto decisions require stable duration", brightAndDarkAutomaticDirectionsRequireStableDuration},
        {"automatic bright/dark mapping is configurable", automaticMappingCanBeReversed},
        {"hysteresis and changed conditions govern stable dwell", lightHysteresisAndConditionChangesResetDwell},
        {"automatic endpoint does not repeat movements", automaticAtEndpointDoesNotStartRepeatedMovement},
        {"automatic unknown position requires recovery", automaticUnknownPositionRequiresRecovery},
        {"invalid lux and disconnection never mean darkness", invalidLuxAndDisconnectionNeverMeanDarkness},
        {"light failure stops only light motion and needs rearm", lightFailureStopsOnlyLightSourcedMovementAndRequiresRearm},
        {"stale light stops exactly and cannot revive after wrap", staleLightStopsAtDeadlineAndCannotReviveOnClockWrap},
        {"automatic reversal stops without queued direction", automaticReversalStopsWithoutQueuedDirection},
        {"endpoint cooldown precedes a new stable dwell", cooldownRequiresNewStableConditionAfterEndpoint},
        {"mode changes stop and STOP dominates automatic requests", modeTransitionsStopAndStopDominatesAutomaticRequests},
        {"schedules require clock action freshness and sequence", scheduleRequiresClockValidActionFreshnessAndSequence},
        {"consumed schedule IDs survive mode and STOP blocks", consumedScheduleIdsSurviveModeAndStopRestrictions},
        {"clock loss stops scheduled motion without restoration replay", clockLossStopsScheduledMotionWithoutReplayingOnRestore},
        {"schedule suppresses light but cannot bypass faults", scheduleSuppressesLightButNeverBypassesFaultRestrictions},
        {"actual debounce inhibits planner before position confirmation", actualLimitDebouncerStopsPlannerBeforeEndpointConfirmation},
        {"actual step budget faults and output remains inhibited", actualStepBudgetFaultAndInhibitedMotorRemainLogical},
        {"motion and homing deadlines cross millis rollover", motionAndHomingDeadlinesHandleMillisRollover},
        {"dwell and settling cross millis rollover", dwellAndSettlingHandleMillisRollover},
        {"invalid configuration clears old motion safely", invalidConfigurationFailsSafeAndDoesNotRetainOldMotion},
        {"long-running idle cannot revalidate stale endpoints", longRunningIdleDoesNotRevalidateStaleEndpoints},
        {"actual E2 M2 and M6 production states stay independent", productionE2M2AndM6StatesRemainIndependent},
        {"cached qualified limits cannot renew core freshness", cachedQualifiedLimitPublicationCannotRenewCoreFreshness},
        {"cached qualified light cannot renew core freshness", cachedQualifiedLightPublicationCannotRenewCoreFreshness},
        {"post-transaction clock stops expired motion before next phase", postTransactionClockStopsExpiredMotionBeforePlannerPhase}
    };
    unsigned passed = 0;
    unsigned failed = 0;
    for (const TestCase& test : tests) {
        const bool ok = test.run();
        std::printf("%s: %s\n", ok ? "PASS" : "FAIL", test.name);
        if (ok) ++passed;
        else ++failed;
    }
    std::printf("M6 FSM results: %u passed, %u failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
