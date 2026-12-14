#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "../src/features/m6_curtains/m6_motor.h"

namespace {
bool check(bool condition, const char* expression, int line) {
    if (!condition) std::printf("  line %d: %s\n", line, expression);
    return condition;
}
#define CHECK(expression) \
    do { \
        if (!check((expression), #expression, __LINE__)) return false; \
    } while (false)

m6::MotorRequest run(m6::Direction direction = m6::Direction::Opening,
                     std::uint32_t interval = 5, std::uint32_t budget = 100) {
    return {direction, true, interval, budget};
}
m6::MotorRequest stopRequest() {
    return {m6::Direction::Stopped, false, 0, 0};
}
std::uint32_t after(std::uint32_t start, std::uint32_t elapsed) {
    return static_cast<std::uint32_t>(start + elapsed);
}

bool startupAndInitialization() {
    m6::StepPlanner planner;
    CHECK(planner.status().mask == 0 && !planner.status().stepDue);
    CHECK(planner.status().logicalSteps == 0);
    CHECK(planner.status().direction == m6::Direction::Stopped);
    CHECK(!planner.status().budgetExhausted && !planner.status().invalidRequest);
    planner.update(0, run());
    CHECK(planner.status().invalidRequest && planner.status().mask == 0);
    planner.begin(10);
    CHECK(!planner.status().invalidRequest && planner.status().logicalSteps == 0);
    planner.update(10, run());
    CHECK(planner.status().mask == 0 && !planner.status().stepDue);
    return true;
}

bool firstStepWaitsFromFirstActiveRequest() {
    m6::StepPlanner planner;
    planner.begin(100);
    planner.update(10000, run());
    CHECK(planner.status().mask == 0);
    planner.update(10004, run());
    CHECK(!planner.status().stepDue && planner.status().logicalSteps == 0);
    planner.update(10005, run());
    CHECK(planner.status().stepDue && planner.status().mask == 1);
    CHECK(planner.status().logicalSteps == 1);
    CHECK(planner.status().direction == m6::Direction::Opening);
    return true;
}

bool openingSequenceAndCycle() {
    const std::uint8_t expected[] = {1, 3, 2, 6, 4, 12, 8, 9};
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, run());
    for (std::uint32_t index = 0; index < 16; ++index) {
        planner.update((index + 1U) * 5U, run());
        CHECK(planner.status().stepDue);
        CHECK(planner.status().mask == expected[index % 8U]);
        CHECK(planner.status().logicalSteps == index + 1U);
        CHECK(!planner.status().invalidRequest && !planner.status().budgetExhausted);
    }
    return true;
}

bool closingSequenceAndCycle() {
    const std::uint8_t expected[] = {9, 8, 12, 4, 6, 2, 3, 1};
    const m6::MotorRequest request = run(m6::Direction::Closing);
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, request);
    for (std::uint32_t index = 0; index < 16; ++index) {
        planner.update((index + 1U) * 5U, request);
        CHECK(planner.status().stepDue);
        CHECK(planner.status().mask == expected[index % 8U]);
        CHECK(planner.status().direction == m6::Direction::Closing);
    }
    return true;
}

bool lateCallEmitsOneAndDoesNotCatchUp() {
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, run());
    planner.update(250000, run());
    CHECK(planner.status().logicalSteps == 1 && planner.status().mask == 1);
    planner.update(250000, run());
    CHECK(!planner.status().stepDue && planner.status().logicalSteps == 1);
    planner.update(250004, run());
    CHECK(!planner.status().stepDue && planner.status().mask == 1);
    planner.update(250005, run());
    CHECK(planner.status().stepDue && planner.status().logicalSteps == 2);
    CHECK(planner.status().mask == 3);
    return true;
}

bool repeatedRequestsPreserveDeadline() {
    m6::StepPlanner planner;
    const m6::MotorRequest request = run(m6::Direction::Opening, 10);
    planner.begin(0);
    planner.update(0, request);
    for (std::uint32_t now = 1; now <= 20; ++now) {
        planner.update(now, request);
        CHECK(planner.status().logicalSteps == now / 10U);
        CHECK(planner.status().stepDue == (now % 10U == 0));
    }
    return true;
}

bool budgetStopsOnUpdateAfterLastEmission() {
    const m6::MotorRequest request = run(m6::Direction::Opening, 5, 1);
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, request);
    planner.update(5, request);
    CHECK(planner.status().logicalSteps == 1 && planner.status().stepDue);
    CHECK(planner.status().mask == 1 && !planner.status().budgetExhausted);
    // The final logical phase is observable; the next call inhibits immediately,
    // even at the same timestamp. No physical pulse/holding time is asserted.
    planner.update(5, request);
    CHECK(planner.status().budgetExhausted && planner.status().mask == 0);
    CHECK(!planner.status().stepDue && planner.status().logicalSteps == 1);
    CHECK(planner.status().direction == m6::Direction::Stopped);
    return true;
}

bool exhaustedBudgetCannotBeReplayed() {
    const m6::MotorRequest request = run(m6::Direction::Opening, 5, 3);
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, request);
    planner.update(5, request);
    planner.update(10, request);
    planner.update(15, request);
    planner.update(16, request);
    CHECK(planner.status().budgetExhausted && planner.status().logicalSteps == 3);
    const std::uint32_t later[] = {1000, 0x7fffffffU, 0xffffffffU, 0, 20};
    for (std::size_t index = 0; index < sizeof(later) / sizeof(later[0]); ++index) {
        planner.update(later[index], request);
        CHECK(planner.status().budgetExhausted && !planner.status().stepDue);
        CHECK(planner.status().logicalSteps == 3 && planner.status().mask == 0);
    }
    return true;
}

bool stopIsImmediateAndNewRunGetsNewBudget() {
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, run());
    planner.update(5, run());
    planner.update(6, stopRequest());
    CHECK(planner.status().mask == 0 && !planner.status().stepDue);
    CHECK(planner.status().logicalSteps == 1);
    CHECK(planner.status().direction == m6::Direction::Stopped);
    planner.update(20, run(m6::Direction::Closing, 5, 1));
    CHECK(planner.status().logicalSteps == 0 && planner.status().mask == 0);
    planner.update(24, run(m6::Direction::Closing, 5, 1));
    CHECK(!planner.status().stepDue);
    planner.update(25, run(m6::Direction::Closing, 5, 1));
    CHECK(planner.status().stepDue && planner.status().mask == 9);
    return true;
}

bool stoppedDirectionOverridesEnergize() {
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, run());
    planner.update(5, run());
    planner.update(6, {m6::Direction::Stopped, true, 0, 0});
    CHECK(planner.status().mask == 0 && !planner.status().invalidRequest);
    CHECK(planner.status().direction == m6::Direction::Stopped);
    return true;
}

bool disabledRequestIsStopNotPause() {
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, run());
    planner.update(5, run());
    planner.update(6, {m6::Direction::Opening, false, 0, 0});
    planner.update(1000, {m6::Direction::Opening, false, 0, 0});
    CHECK(planner.status().mask == 0 && !planner.status().invalidRequest);
    planner.update(1001, run());
    CHECK(planner.status().logicalSteps == 0 && !planner.status().stepDue);
    planner.update(1006, run());
    CHECK(planner.status().logicalSteps == 1 && planner.status().mask == 1);
    return true;
}

bool directReversalLatchesUntilStop() {
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, run());
    planner.update(5, run());
    planner.update(6, run(m6::Direction::Closing));
    CHECK(planner.status().invalidRequest && planner.status().mask == 0);
    CHECK(planner.status().logicalSteps == 1 && !planner.status().stepDue);
    planner.update(1000, run());
    CHECK(planner.status().invalidRequest && planner.status().mask == 0);
    planner.update(1001, stopRequest());
    CHECK(!planner.status().invalidRequest);
    planner.update(1002, run(m6::Direction::Closing));
    planner.update(1007, run(m6::Direction::Closing));
    CHECK(planner.status().stepDue && planner.status().mask == 9);
    return true;
}

bool intervalMutationCannotResetRunTiming() {
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, run());
    planner.update(2, run(m6::Direction::Opening, 6));
    CHECK(planner.status().invalidRequest && planner.status().mask == 0);
    planner.update(5, run());
    CHECK(planner.status().invalidRequest && planner.status().logicalSteps == 0);
    return true;
}

bool budgetMutationCannotExtendRun() {
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, run(m6::Direction::Opening, 5, 1));
    planner.update(5, run(m6::Direction::Opening, 5, 1));
    planner.update(6, run(m6::Direction::Opening, 5, 100));
    CHECK(planner.status().invalidRequest && planner.status().logicalSteps == 1);
    CHECK(planner.status().mask == 0);
    return true;
}

bool invalidDirectionCannotEmitEvenWhenDisabled() {
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, {static_cast<m6::Direction>(99), false, 5, 100});
    CHECK(planner.status().invalidRequest && planner.status().mask == 0);
    planner.update(100, run());
    CHECK(planner.status().invalidRequest && planner.status().logicalSteps == 0);
    planner.update(101, stopRequest());
    CHECK(!planner.status().invalidRequest);
    return true;
}

bool invalidIntervalsAndBudgetsFailOff() {
    const m6::MotorRequest invalid[] = {
        run(m6::Direction::Opening, 0, 100),
        run(m6::Direction::Opening, 5, 0),
        run(m6::Direction::Opening, 0x80000000U, 100),
        run(m6::Direction::Opening, 5, 0x80000000U),
        run(m6::Direction::Opening, 0xffffffffU, 100),
        run(m6::Direction::Opening, 5, 0xffffffffU),
    };
    for (std::size_t index = 0; index < sizeof(invalid) / sizeof(invalid[0]); ++index) {
        m6::StepPlanner planner;
        planner.begin(0);
        planner.update(0, run());
        planner.update(5, run());
        planner.update(6, invalid[index]);
        CHECK(planner.status().invalidRequest && planner.status().mask == 0);
        CHECK(planner.status().logicalSteps == 1);
        planner.update(100, run());
        CHECK(planner.status().invalidRequest && !planner.status().stepDue);
    }
    return true;
}

bool maximumIntervalAndBudgetAreAccepted() {
    const std::uint32_t start = 0xfffffff0U;
    const m6::MotorRequest request = run(m6::Direction::Opening, 0x7fffffffU,
                                          0x7fffffffU);
    m6::StepPlanner planner;
    planner.begin(start);
    planner.update(start, request);
    planner.update(after(start, 0x7ffffffeU), request);
    CHECK(!planner.status().stepDue && !planner.status().invalidRequest);
    planner.update(after(start, 0x7fffffffU), request);
    CHECK(planner.status().stepDue && planner.status().logicalSteps == 1);
    return true;
}

bool minimumIntervalAndSameTimestampCalls() {
    const m6::MotorRequest request = run(m6::Direction::Opening, 1);
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, request);
    planner.update(0, request);
    CHECK(!planner.status().stepDue);
    planner.update(1, request);
    CHECK(planner.status().logicalSteps == 1 && planner.status().stepDue);
    planner.update(1, request);
    CHECK(planner.status().logicalSteps == 1 && !planner.status().stepDue);
    planner.update(2, request);
    CHECK(planner.status().logicalSteps == 2 && planner.status().stepDue);
    return true;
}

bool intervalCrossesMillisRollover() {
    const std::uint32_t start = 0xfffffffcU;
    m6::StepPlanner planner;
    planner.begin(start);
    planner.update(start, run());
    planner.update(0, run());
    CHECK(!planner.status().stepDue);
    planner.update(1, run());
    CHECK(planner.status().stepDue && planner.status().mask == 1);
    planner.update(5, run());
    CHECK(!planner.status().stepDue);
    planner.update(6, run());
    CHECK(planner.status().stepDue && planner.status().mask == 3);
    return true;
}

bool reinitializeClearsActiveAndFaultedRun() {
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, run());
    planner.update(5, run());
    planner.update(6, run(m6::Direction::Closing));
    CHECK(planner.status().invalidRequest);
    planner.begin(100);
    CHECK(planner.status().logicalSteps == 0 && planner.status().mask == 0);
    CHECK(!planner.status().invalidRequest && !planner.status().budgetExhausted);
    planner.update(1000, run());
    CHECK(!planner.status().stepDue);
    planner.update(1005, run());
    CHECK(planner.status().mask == 1 && planner.status().logicalSteps == 1);
    return true;
}

bool plannerInstancesAreIndependent() {
    m6::StepPlanner opening;
    m6::StepPlanner closing;
    const m6::MotorRequest reverse = run(m6::Direction::Closing, 7);
    opening.begin(0);
    closing.begin(0);
    opening.update(0, run());
    closing.update(0, reverse);
    opening.update(5, run());
    closing.update(5, reverse);
    CHECK(opening.status().logicalSteps == 1 && closing.status().logicalSteps == 0);
    opening.update(6, stopRequest());
    closing.update(7, reverse);
    CHECK(opening.status().mask == 0 && closing.status().mask == 9);
    CHECK(closing.status().logicalSteps == 1 && closing.status().stepDue);
    return true;
}

bool invalidLatchCannotReviveAtRollover() {
    m6::StepPlanner planner;
    planner.begin(0);
    planner.update(0, run());
    planner.update(1, run(m6::Direction::Closing));
    planner.update(0x7fffffffU, run());
    planner.update(0xffffffffU, run());
    planner.update(0, run());
    CHECK(planner.status().invalidRequest && planner.status().mask == 0);
    CHECK(planner.status().logicalSteps == 0 && !planner.status().stepDue);
    return true;
}

bool inhibitedBoundaryNeverClaimsPhysicalState() {
    m6::InhibitedMotor output;
    CHECK(!output.status().hardwareEnabled && !output.status().driverImplemented);
    CHECK(!output.status().physicalStateKnown && !output.status().transmissionAttempted);
    const m6::StepStatus logical = {12, true, false, false, 6, m6::Direction::Opening};
    output.apply(logical);
    CHECK(output.status().lastLogicalMask == 12);
    CHECK(!output.status().physicalStateKnown && !output.status().transmissionAttempted);
    output.apply({0, false, true, false, 6, m6::Direction::Stopped});
    CHECK(output.status().lastLogicalMask == 0);
    CHECK(!output.status().hardwareEnabled && !output.status().driverImplemented);
    CHECK(!output.status().physicalStateKnown && !output.status().transmissionAttempted);
    return true;
}

bool inhibitedBoundaryReinitializesWithoutTransmission() {
    m6::InhibitedMotor output;
    output.apply({9, true, false, false, 1, m6::Direction::Closing});
    output.begin();
    CHECK(output.status().lastLogicalMask == 0);
    CHECK(!output.status().hardwareEnabled && !output.status().driverImplemented);
    CHECK(!output.status().physicalStateKnown && !output.status().transmissionAttempted);
    return true;
}
}  // namespace

int main() {
    struct TestCase { const char* name; bool (*run)(); };
    const TestCase cases[] = {
        {"Startup and required initialization fail OFF", startupAndInitialization},
        {"First active request waits an exact interval", firstStepWaitsFromFirstActiveRequest},
        {"Opening half-step sequence repeats in order", openingSequenceAndCycle},
        {"Closing half-step sequence walks reverse order", closingSequenceAndCycle},
        {"Late updates emit one step with no catch-up", lateCallEmitsOneAndDoesNotCatchUp},
        {"Repeated requests retain the step deadline", repeatedRequestsPreserveDeadline},
        {"Budget inhibits on update after final emission", budgetStopsOnUpdateAfterLastEmission},
        {"Exhausted budget stays latched across clock wrap", exhaustedBudgetCannotBeReplayed},
        {"STOP is immediate and new run resets budget", stopIsImmediateAndNewRunGetsNewBudget},
        {"Stopped direction overrides energize flag", stoppedDirectionOverridesEnergize},
        {"Disabled request stops rather than pauses", disabledRequestIsStopNotPause},
        {"Direct reversal requires explicit STOP", directReversalLatchesUntilStop},
        {"Mid-run interval changes cannot reset timing", intervalMutationCannotResetRunTiming},
        {"Mid-run budget changes cannot extend movement", budgetMutationCannotExtendRun},
        {"Invalid direction fails OFF even disabled", invalidDirectionCannotEmitEvenWhenDisabled},
        {"Invalid intervals and budgets latch OFF", invalidIntervalsAndBudgetsFailOff},
        {"Maximum interval and budget accepted", maximumIntervalAndBudgetAreAccepted},
        {"Minimum interval allows one step per timestamp", minimumIntervalAndSameTimestampCalls},
        {"Step timing crosses millis rollover", intervalCrossesMillisRollover},
        {"Reinitialization clears active and invalid state", reinitializeClearsActiveAndFaultedRun},
        {"Planner instances own independent timing", plannerInstancesAreIndependent},
        {"Invalid latch cannot revive at clock wrap", invalidLatchCannotReviveAtRollover},
        {"Inhibited boundary keeps physical state unknown", inhibitedBoundaryNeverClaimsPhysicalState},
        {"Inhibited boundary reset performs no transmission", inhibitedBoundaryReinitializesWithoutTransmission},
    };
    unsigned passed = 0;
    unsigned failed = 0;
    for (std::size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index) {
        const bool ok = cases[index].run();
        std::printf("%s: %s\n", ok ? "PASS" : "FAIL", cases[index].name);
        if (ok) ++passed;
        else ++failed;
    }
    std::printf("M6 motor results: %u passed, %u failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
