#include <cstdint>
#include <cstdio>

#include "../src/features/e2_hallway/e2_logic.h"

namespace {
constexpr std::uint32_t kTimeoutMs = 10000U;
constexpr std::uint32_t kMaxDurationMs = 0x7fffffffU;

bool check(bool condition, const char* expression, int line) {
    if (!condition) {
        std::printf("  line %d: %s\n", line, expression);
    }
    return condition;
}

#define CHECK(expression) \
    do { \
        if (!check((expression), #expression, __LINE__)) return false; \
    } while (false)

std::uint32_t after(std::uint32_t start, std::uint32_t elapsed) {
    return static_cast<std::uint32_t>(start + elapsed);
}

bool defaultAndUninitializedStayOff() {
    e2::HallwayLogic logic;
    CHECK(logic.status().phase == e2::Phase::Uninitialized);
    CHECK(!logic.status().motionHigh);
    CHECK(!logic.status().lightOn);
    CHECK(logic.timeoutMs() == 0);
    logic.update(0, true);
    logic.update(100000, true);
    CHECK(logic.status().phase == e2::Phase::Uninitialized);
    CHECK(!logic.status().motionHigh);
    CHECK(!logic.status().lightOn);
    CHECK(!logic.setTimeoutMs(kTimeoutMs));
    return true;
}

bool noMotionStaysOff() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(100, {kTimeoutMs, 0}));
    CHECK(logic.status().phase == e2::Phase::Ready);
    CHECK(!logic.status().lightOn);
    logic.update(100, false);
    logic.update(10100, false);
    logic.update(1000000, false);
    CHECK(!logic.status().lightOn);
    CHECK(!logic.status().motionHigh);
    return true;
}

bool motionTurnsOnAndTimeoutBoundaryTurnsOff() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(0, {kTimeoutMs, 0}));
    logic.update(100, true);
    CHECK(logic.status().motionHigh);
    CHECK(logic.status().lightOn);
    logic.update(101, false);
    CHECK(!logic.status().motionHigh);
    CHECK(logic.status().lightOn);
    logic.update(10099, false);
    CHECK(logic.status().lightOn);
    logic.update(10100, false);
    CHECK(!logic.status().lightOn);
    return true;
}

bool repeatedMotionExtendsTimeout() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(0, {kTimeoutMs, 0}));
    logic.update(0, true);
    logic.update(8000, false);
    logic.update(9000, true);
    logic.update(10000, false);  // Original deadline must no longer apply.
    CHECK(logic.status().lightOn);
    logic.update(18999, false);
    CHECK(logic.status().lightOn);
    logic.update(19000, false);
    CHECK(!logic.status().lightOn);
    logic.update(19001, true);  // Motion after timeout can turn the light on again.
    CHECK(logic.status().lightOn);
    return true;
}

bool continuousHighKeepsLightOn() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(0, {kTimeoutMs, 0}));
    const std::uint32_t highSamples[] = {0, 10000, 30000, 40000};
    for (std::uint32_t time : highSamples) {
        logic.update(time, true);
        CHECK(logic.status().motionHigh);
        CHECK(logic.status().lightOn);
    }
    logic.update(49999, false);
    CHECK(logic.status().lightOn);
    logic.update(50000, false);
    CHECK(!logic.status().lightOn);
    return true;
}

bool highAtOldDeadlineWins() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(0, {kTimeoutMs, 0}));
    logic.update(10, true);
    logic.update(10010, true);
    CHECK(logic.status().lightOn);
    CHECK(logic.status().motionHigh);
    logic.update(20009, false);
    CHECK(logic.status().lightOn);
    logic.update(20010, false);
    CHECK(!logic.status().lightOn);
    return true;
}

bool activityAtTimestampZeroIsValid() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(0, {kTimeoutMs, 0}));
    CHECK(!logic.status().lightOn);
    logic.update(0, true);
    CHECK(logic.status().lightOn);
    logic.update(9999, false);
    CHECK(logic.status().lightOn);
    logic.update(10000, false);
    CHECK(!logic.status().lightOn);
    return true;
}

bool warmupIgnoresPulsesWithoutCarryingMotionForward() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(100, {kTimeoutMs, 1000}));
    CHECK(logic.status().phase == e2::Phase::WarmingUp);
    CHECK(!logic.status().lightOn);
    logic.update(100, true);
    logic.update(1099, true);
    CHECK(logic.status().phase == e2::Phase::WarmingUp);
    CHECK(!logic.status().motionHigh);
    CHECK(!logic.status().lightOn);
    logic.update(1100, false);
    CHECK(logic.status().phase == e2::Phase::Ready);
    CHECK(!logic.status().motionHigh);
    CHECK(!logic.status().lightOn);
    logic.update(50000, false);
    CHECK(!logic.status().lightOn);
    return true;
}

bool warmupAcceptsCurrentHighAtExactExpiry() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(100, {kTimeoutMs, 1000}));
    logic.update(1099, true);
    CHECK(!logic.status().lightOn);
    logic.update(1100, true);
    CHECK(logic.status().phase == e2::Phase::Ready);
    CHECK(logic.status().motionHigh);
    CHECK(logic.status().lightOn);
    logic.update(11099, false);
    CHECK(logic.status().lightOn);
    logic.update(11100, false);
    CHECK(!logic.status().lightOn);
    return true;
}

bool inactivityTimeoutCrossesMillisRollover() {
    const std::uint32_t start = UINT32_MAX - 5000U;
    const std::uint32_t lastHigh = UINT32_MAX - 5U;
    e2::HallwayLogic logic;
    CHECK(logic.begin(start, {kTimeoutMs, 0}));
    logic.update(lastHigh, true);
    logic.update(after(lastHigh, kTimeoutMs - 1U), false);
    CHECK(logic.status().lightOn);
    logic.update(after(lastHigh, kTimeoutMs), false);
    CHECK(!logic.status().lightOn);
    return true;
}

bool warmupCrossesMillisRollover() {
    const std::uint32_t start = UINT32_MAX - 500U;
    e2::HallwayLogic logic;
    CHECK(logic.begin(start, {kTimeoutMs, 1000}));
    logic.update(start, true);
    logic.update(after(start, 999), true);
    CHECK(logic.status().phase == e2::Phase::WarmingUp);
    CHECK(!logic.status().lightOn);
    logic.update(after(start, 1000), true);
    CHECK(logic.status().phase == e2::Phase::Ready);
    CHECK(logic.status().lightOn);
    return true;
}

bool repeatedHighAcrossRolloverRefreshesTimeout() {
    const std::uint32_t start = UINT32_MAX - 100U;
    e2::HallwayLogic logic;
    CHECK(logic.begin(start, {kTimeoutMs, 0}));
    logic.update(start, true);
    const std::uint32_t refreshed = after(start, 5000);
    logic.update(refreshed, true);
    logic.update(after(start, 10000), false);
    CHECK(logic.status().lightOn);
    logic.update(after(refreshed, 9999), false);
    CHECK(logic.status().lightOn);
    logic.update(after(refreshed, 10000), false);
    CHECK(!logic.status().lightOn);
    return true;
}

bool beginAgainResetsActiveLightAndWarmup() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(0, {kTimeoutMs, 0}));
    logic.update(0, true);
    CHECK(logic.status().lightOn);
    CHECK(logic.begin(4000, {kTimeoutMs, 1000}));
    CHECK(logic.status().phase == e2::Phase::WarmingUp);
    CHECK(!logic.status().motionHigh);
    CHECK(!logic.status().lightOn);
    logic.update(4999, true);
    CHECK(!logic.status().lightOn);
    logic.update(5000, false);
    CHECK(logic.status().phase == e2::Phase::Ready);
    CHECK(!logic.status().lightOn);
    logic.update(5001, true);
    CHECK(logic.status().lightOn);
    return true;
}

bool invalidBeginClearsPreviouslyActiveState() {
    const e2::TimingConfig invalid[] = {
        {0, 0}, {0x80000000U, 0}, {UINT32_MAX, 0},
        {1, 0x80000000U}, {1, UINT32_MAX}
    };
    for (e2::TimingConfig config : invalid) {
        e2::HallwayLogic logic;
        CHECK(logic.begin(0, {kTimeoutMs, 0}));
        logic.update(0, true);
        CHECK(logic.status().lightOn);
        CHECK(!logic.begin(100, config));
        CHECK(logic.status().phase == e2::Phase::Uninitialized);
        CHECK(!logic.status().motionHigh);
        CHECK(!logic.status().lightOn);
        CHECK(logic.timeoutMs() == 0);
        logic.update(100000, true);
        CHECK(!logic.status().lightOn);
        CHECK(!logic.setTimeoutMs(kTimeoutMs));
    }
    return true;
}

bool minimumTimeoutAndZeroWarmupAreAccepted() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(0, {1, 0}));
    CHECK(logic.status().phase == e2::Phase::Ready);
    logic.update(0, true);
    logic.update(0, false);
    CHECK(logic.status().lightOn);
    logic.update(1, false);
    CHECK(!logic.status().lightOn);
    return true;
}

bool maximumTimeoutIsAcceptedAtExactBoundary() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(0, {kMaxDurationMs, 0}));
    CHECK(logic.timeoutMs() == kMaxDurationMs);
    logic.update(0, true);
    logic.update(kMaxDurationMs - 1U, false);
    CHECK(logic.status().lightOn);
    logic.update(kMaxDurationMs, false);
    CHECK(!logic.status().lightOn);
    return true;
}

bool maximumWarmupIsAcceptedAtExactBoundary() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(0, {1, kMaxDurationMs}));
    logic.update(kMaxDurationMs - 1U, true);
    CHECK(logic.status().phase == e2::Phase::WarmingUp);
    CHECK(!logic.status().lightOn);
    logic.update(kMaxDurationMs, true);
    CHECK(logic.status().phase == e2::Phase::Ready);
    CHECK(logic.status().lightOn);
    return true;
}

bool extendingTimeoutRetainsLastHighTimestamp() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(0, {kTimeoutMs, 0}));
    logic.update(100, true);
    logic.update(5100, false);
    CHECK(logic.setTimeoutMs(20000));
    CHECK(logic.timeoutMs() == 20000);
    logic.update(20099, false);
    CHECK(logic.status().lightOn);
    logic.update(20100, false);
    CHECK(!logic.status().lightOn);
    return true;
}

bool shorteningTimeoutAppliesOnNextUpdate() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(0, {kTimeoutMs, 0}));
    logic.update(100, true);
    logic.update(5100, false);
    CHECK(logic.setTimeoutMs(1000));
    CHECK(logic.status().lightOn);  // Setter must not mutate output state.
    logic.update(5100, false);
    CHECK(!logic.status().lightOn);
    return true;
}

bool invalidTimeoutChangePreservesConfigurationAndState() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(0, {kTimeoutMs, 0}));
    logic.update(0, true);
    CHECK(!logic.setTimeoutMs(0));
    CHECK(!logic.setTimeoutMs(0x80000000U));
    CHECK(!logic.setTimeoutMs(UINT32_MAX));
    CHECK(logic.timeoutMs() == kTimeoutMs);
    CHECK(logic.status().lightOn);
    logic.update(9999, false);
    CHECK(logic.status().lightOn);
    logic.update(10000, false);
    CHECK(!logic.status().lightOn);
    return true;
}

bool timeoutCanChangeDuringWarmup() {
    e2::HallwayLogic logic;
    CHECK(logic.begin(0, {kTimeoutMs, 1000}));
    CHECK(logic.setTimeoutMs(20000));
    CHECK(logic.status().phase == e2::Phase::WarmingUp);
    CHECK(!logic.status().lightOn);
    logic.update(1000, true);
    logic.update(20999, false);
    CHECK(logic.status().lightOn);
    logic.update(21000, false);
    CHECK(!logic.status().lightOn);
    return true;
}

bool instancesHaveIndependentMotionAndConfiguration() {
    e2::HallwayLogic first;
    e2::HallwayLogic second;
    CHECK(first.begin(0, {kTimeoutMs, 0}));
    CHECK(second.begin(0, {1000, 0}));
    first.update(0, true);
    second.update(0, false);
    CHECK(first.status().lightOn);
    CHECK(!second.status().lightOn);
    second.update(500, true);
    first.update(1000, false);
    CHECK(first.status().lightOn);
    CHECK(second.status().lightOn);
    CHECK(second.setTimeoutMs(2000));
    CHECK(first.timeoutMs() == kTimeoutMs);
    second.update(2500, false);
    CHECK(!second.status().lightOn);
    CHECK(first.status().lightOn);
    first.update(10000, false);
    CHECK(!first.status().lightOn);
    return true;
}

struct TestCase {
    const char* name;
    bool (*run)();
};
}  // namespace

int main() {
    // This executable links the actual state component with only standard C++.
    // No Arduino simulation, Wi-Fi object or networking library participates.
    const TestCase tests[] = {
        {"startup and update before initialization remain OFF", defaultAndUninitializedStayOff},
        {"no motion remains OFF beyond timeout", noMotionStaysOff},
        {"motion ON and exact inactivity deadline OFF", motionTurnsOnAndTimeoutBoundaryTurnsOff},
        {"repeated motion extends timeout and can restart", repeatedMotionExtendsTimeout},
        {"continuous HIGH remains ON beyond multiple timeouts", continuousHighKeepsLightOn},
        {"HIGH at old deadline refreshes without turning OFF", highAtOldDeadlineWins},
        {"motion timestamp zero is valid", activityAtTimestampZeroIsValid},
        {"warm-up ignores pulses without carrying motion forward", warmupIgnoresPulsesWithoutCarryingMotionForward},
        {"warm-up accepts current HIGH at exact expiry", warmupAcceptsCurrentHighAtExactExpiry},
        {"inactivity timeout crosses millis rollover", inactivityTimeoutCrossesMillisRollover},
        {"warm-up crosses millis rollover", warmupCrossesMillisRollover},
        {"repeated HIGH across rollover refreshes timeout", repeatedHighAcrossRolloverRefreshesTimeout},
        {"begin again resets active light and warm-up", beginAgainResetsActiveLightAndWarmup},
        {"invalid begin clears active state and remains uninitialized", invalidBeginClearsPreviouslyActiveState},
        {"minimum timeout and zero warm-up accepted", minimumTimeoutAndZeroWarmupAreAccepted},
        {"maximum timeout accepted at exact boundary", maximumTimeoutIsAcceptedAtExactBoundary},
        {"maximum warm-up accepted at exact boundary", maximumWarmupIsAcceptedAtExactBoundary},
        {"extending timeout retains last HIGH timestamp", extendingTimeoutRetainsLastHighTimestamp},
        {"shortening timeout applies on next update", shorteningTimeoutAppliesOnNextUpdate},
        {"invalid timeout change preserves configuration and state", invalidTimeoutChangePreservesConfigurationAndState},
        {"timeout can change during warm-up", timeoutCanChangeDuringWarmup},
        {"instances have independent motion and configuration", instancesHaveIndependentMotionAndConfiguration}
    };

    unsigned passed = 0;
    unsigned failed = 0;
    for (const TestCase& test : tests) {
        const bool ok = test.run();
        std::printf("%s: %s\n", ok ? "PASS" : "FAIL", test.name);
        if (ok) {
            ++passed;
        } else {
            ++failed;
        }
    }
    std::printf("Results: %u passed, %u failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
