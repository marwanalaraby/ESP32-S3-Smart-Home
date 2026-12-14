#include <cstdint>
#include <cstdio>

#include "../src/features/e2_hallway/e2_logic.h"
#include "../src/features/m2_lighting/m2_logic.h"
#include "../src/features/m2_lighting/m2_outputs.h"

namespace {
bool check(bool condition, const char* expression, int line) {
    if (!condition) std::printf("  line %d: %s\n", line, expression);
    return condition;
}
#define CHECK(expression) \
    do { \
        if (!check((expression), #expression, __LINE__)) return false; \
    } while (false)

m2::Config calibrated() {
    m2::Config config = m2::defaultConfig();
    config.pirWarmupMs = 0;
    config.sensorFreshnessMs = 20000;
    config.calibrationConfirmed = true;
    return config;
}
bool automatic(m2::LightingLogic& logic, m2::Config config = calibrated(),
               std::uint32_t now = 0) {
    return logic.begin(now, config) && logic.setMode(m2::Mode::Automatic);
}
m2::SensorFrame frame(bool motion, int raw = 2500) {
    return {true, motion, true, raw};
}
m2::LightingRequest request(int on) {
    return {on, on, on, 255, 255, 255, 64};
}
bool isOff(const m2::LightingState& state) {
    return !state.relay1On && !state.relay2On && !state.stripOn;
}
bool isOn(const m2::LightingState& state) {
    return state.relay1On && state.relay2On && state.stripOn;
}
bool same(const m2::LightingState& left, const m2::LightingState& right) {
    return left.relay1On == right.relay1On && left.relay2On == right.relay2On &&
           left.stripOn == right.stripOn && left.red == right.red &&
           left.green == right.green && left.blue == right.blue &&
           left.brightness == right.brightness;
}
std::uint32_t after(std::uint32_t start, std::uint32_t delta) {
    return static_cast<std::uint32_t>(start + delta);
}

bool startupDefaultsAndUninitializedSafety() {
    m2::LightingLogic logic;
    CHECK(!logic.status().initialized);
    CHECK(logic.status().mode == m2::Mode::Manual);
    CHECK(isOff(logic.status().computed));
    CHECK(isOff(logic.status().requestedManual));
    CHECK(logic.status().requestedManual.red == 255);
    CHECK(logic.status().requestedManual.green == 255);
    CHECK(logic.status().requestedManual.blue == 255);
    CHECK(logic.status().requestedManual.brightness == 64);
    CHECK(!logic.status().pirValid && !logic.status().ldrValid);
    CHECK(logic.status().ambientLight == m2::AmbientLight::Unknown);
    CHECK(logic.status().rawLight == -1);
    CHECK(!logic.setMaster(1));
    CHECK(!logic.setMode(m2::Mode::Automatic));
    CHECK(!logic.submitSchedule(request(1)));
    logic.setClockVerified(true);
    logic.ingestSensors(0, frame(true));
    logic.tick(100000);
    CHECK(!logic.status().clockVerified);
    CHECK(isOff(logic.status().computed));
    const m2::Config config = m2::defaultConfig();
    CHECK(config.inactivityTimeoutMs == 10000 && config.pirWarmupMs == 60000);
    CHECK(config.sensorPollIntervalMs == 100 && config.sensorFreshnessMs == 1000);
    CHECK(config.darkThreshold == 1800 && config.hysteresis == 200);
    CHECK(!config.calibrationConfirmed);
    CHECK(config.polarity == m2::LightPolarity::DarkWhenHigher);
    CHECK(logic.begin(0, config));
    CHECK(logic.status().initialized && logic.status().pirWarming);
    CHECK(isOff(logic.status().computed));
    return true;
}

bool manualOnIgnoresAutomaticSensorDecisions() {
    m2::LightingLogic logic;
    CHECK(logic.begin(0, calibrated()));
    CHECK(logic.setMaster(1));
    CHECK(isOn(logic.status().requestedManual));
    CHECK(isOn(logic.status().computed));
    logic.ingestSensors(0, frame(false, 0));
    logic.tick(50000);
    logic.ingestSensors(50001, {false, false, false, -1});
    CHECK(isOn(logic.status().computed));
    return true;
}

bool manualOffKeepsColorAndBrightness() {
    m2::LightingLogic logic;
    CHECK(logic.begin(0, calibrated()));
    CHECK(logic.setColor(12, 34, 56));
    CHECK(logic.setBrightness(89));
    CHECK(logic.setMaster(1));
    CHECK(logic.setMaster(0));
    CHECK(isOff(logic.status().computed));
    CHECK(logic.status().computed.red == 12 && logic.status().computed.green == 34);
    CHECK(logic.status().computed.blue == 56 && logic.status().computed.brightness == 89);
    logic.ingestSensors(0, frame(true));
    CHECK(isOff(logic.status().computed));
    return true;
}

bool relayChannelsAndStripAreIndependent() {
    m2::LightingLogic logic;
    CHECK(logic.begin(0, calibrated()));
    CHECK(logic.setRelay(0, 1));
    CHECK(logic.status().computed.relay1On);
    CHECK(!logic.status().computed.relay2On && !logic.status().computed.stripOn);
    CHECK(logic.setRelay(1, 1));
    CHECK(logic.setRelay(0, 0));
    CHECK(!logic.status().computed.relay1On && logic.status().computed.relay2On);
    CHECK(logic.setStrip(1));
    CHECK(logic.status().computed.stripOn);
    CHECK(logic.setStrip(0));
    CHECK(!logic.status().computed.stripOn && logic.status().computed.relay2On);
    return true;
}

bool manualColorChangesDoNotEnergizeOffRequests() {
    m2::LightingLogic logic;
    CHECK(logic.begin(0, calibrated()));
    CHECK(logic.setColor(0, 255, 128));
    CHECK(isOff(logic.status().computed));
    CHECK(logic.status().computed.red == 0 && logic.status().computed.green == 255);
    CHECK(logic.status().computed.blue == 128);
    CHECK(logic.setMaster(1));
    CHECK(logic.status().computed.blue == 128);
    return true;
}

bool manualBrightnessBoundsAndZeroAreValid() {
    m2::LightingLogic logic;
    CHECK(logic.begin(0, calibrated()));
    CHECK(logic.setStrip(1));
    CHECK(logic.setBrightness(0));
    CHECK(logic.status().computed.stripOn && logic.status().computed.brightness == 0);
    CHECK(logic.setBrightness(255));
    CHECK(logic.status().computed.brightness == 255);
    return true;
}

bool invalidManualRequestsAreAtomic() {
    m2::LightingLogic logic;
    CHECK(logic.begin(0, calibrated()));
    const m2::LightingRequest valid = {1, 0, 1, 17, 18, 19, 20};
    CHECK(logic.setManual(valid));
    const m2::LightingState before = logic.status().computed;
    const m2::LightingRequest invalid[] = {
        {-1, 0, 1, 17, 18, 19, 20}, {1, 2, 1, 17, 18, 19, 20},
        {1, 0, 2, 17, 18, 19, 20}, {1, 0, 1, -1, 18, 19, 20},
        {1, 0, 1, 256, 18, 19, 20}, {1, 0, 1, 17, -1, 19, 20},
        {1, 0, 1, 17, 256, 19, 20}, {1, 0, 1, 17, 18, -1, 20},
        {1, 0, 1, 17, 18, 256, 20}, {1, 0, 1, 17, 18, 19, -1},
        {1, 0, 1, 17, 18, 19, 256}
    };
    for (m2::LightingRequest value : invalid) {
        CHECK(!logic.setManual(value));
        CHECK(same(before, logic.status().computed));
        CHECK(same(before, logic.status().requestedManual));
    }
    return true;
}

bool invalidConvenienceCommandsAndEnumsDoNotMutate() {
    m2::LightingLogic logic;
    CHECK(logic.begin(0, calibrated()));
    CHECK(logic.setMaster(1));
    const m2::LightingState before = logic.status().computed;
    CHECK(!logic.setMaster(-1) && !logic.setMaster(2));
    CHECK(!logic.setRelay(-1, 1) && !logic.setRelay(2, 1));
    CHECK(!logic.setRelay(0, -1) && !logic.setRelay(1, 2));
    CHECK(!logic.setStrip(2) && !logic.setStrip(-1));
    CHECK(!logic.setColor(-1, 0, 0) && !logic.setColor(0, 256, 0));
    CHECK(!logic.setBrightness(-1) && !logic.setBrightness(256));
    CHECK(!logic.setMode(static_cast<m2::Mode>(99)));
    CHECK(logic.status().mode == m2::Mode::Manual);
    CHECK(same(before, logic.status().computed));
    return true;
}

bool automaticDarkMotionRequestsOn() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    CHECK(isOff(logic.status().computed));
    logic.ingestSensors(0, frame(true));
    CHECK(logic.status().pirValid && logic.status().ldrValid);
    CHECK(logic.status().motionHigh && logic.status().motionHeld);
    CHECK(logic.status().ambientLight == m2::AmbientLight::Dark);
    CHECK(isOn(logic.status().computed));
    CHECK(isOff(logic.status().requestedManual));
    CHECK(!logic.setMaster(0));
    CHECK(!logic.setManual(request(0)));
    CHECK(isOn(logic.status().computed));
    return true;
}

bool automaticDarkWithoutMotionStaysOff() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    logic.ingestSensors(0, frame(false));
    logic.ingestSensors(9000, frame(false));
    CHECK(logic.status().ambientLight == m2::AmbientLight::Dark);
    CHECK(!logic.status().motionHeld && isOff(logic.status().computed));
    return true;
}

bool brightMotionForcesOffAndClearsPriorHold() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    logic.ingestSensors(0, frame(true));
    CHECK(isOn(logic.status().computed));
    logic.ingestSensors(1, frame(true, 1000));
    CHECK(logic.status().ambientLight == m2::AmbientLight::Bright);
    CHECK(!logic.status().motionHeld && isOff(logic.status().computed));
    logic.ingestSensors(2, frame(false));
    CHECK(isOff(logic.status().computed));
    return true;
}

bool automaticInactivityExpiresAtExactDeadline() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    logic.ingestSensors(0, frame(true));
    logic.ingestSensors(9999, frame(false));
    CHECK(isOn(logic.status().computed));
    logic.ingestSensors(10000, frame(false));
    CHECK(isOff(logic.status().computed) && !logic.status().motionHeld);
    return true;
}

bool repeatedMotionExtendsAutomaticIllumination() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    logic.ingestSensors(0, frame(true));
    logic.ingestSensors(9000, frame(true));
    logic.ingestSensors(10000, frame(false));
    CHECK(isOn(logic.status().computed));
    logic.ingestSensors(18999, frame(false));
    CHECK(isOn(logic.status().computed));
    logic.ingestSensors(19000, frame(false));
    CHECK(isOff(logic.status().computed));
    return true;
}

bool continuousFreshHighSurvivesMultipleTimeouts() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    const std::uint32_t samples[] = {0, 10000, 30000, 40000};
    for (std::uint32_t now : samples) {
        logic.ingestSensors(now, frame(true));
        CHECK(isOn(logic.status().computed));
    }
    logic.ingestSensors(49999, frame(false));
    CHECK(isOn(logic.status().computed));
    logic.ingestSensors(50000, frame(false));
    CHECK(isOff(logic.status().computed));
    return true;
}

bool cachedValidHighHoldsUntilFreshnessWithoutRefreshingTimestamp() {
    m2::Config config = calibrated();
    config.inactivityTimeoutMs = 1;
    config.sensorFreshnessMs = 1000;
    m2::LightingLogic logic;
    CHECK(automatic(logic, config));
    logic.ingestSensors(0, frame(true));
    logic.tick(1);
    logic.tick(999);
    CHECK(logic.status().motionHigh && isOn(logic.status().computed));
    logic.tick(1000);
    CHECK(!logic.status().pirValid && isOff(logic.status().computed));

    CHECK(automatic(logic, config));
    logic.ingestSensors(0, frame(true));
    logic.tick(500);
    CHECK(isOn(logic.status().computed));
    logic.ingestSensors(500, frame(false));
    CHECK(isOff(logic.status().computed));  // Last true sample remains timestamp 0.
    return true;
}

bool higherPolarityHysteresisUsesBothExactBoundaries() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    logic.ingestSensors(0, frame(true, 1800));
    CHECK(logic.status().ambientLight == m2::AmbientLight::Unknown);
    CHECK(isOff(logic.status().computed));
    logic.ingestSensors(1, frame(true, 2000));
    CHECK(logic.status().ambientLight == m2::AmbientLight::Dark);
    logic.ingestSensors(2, frame(false, 1601));
    CHECK(logic.status().ambientLight == m2::AmbientLight::Dark);
    CHECK(isOn(logic.status().computed));
    logic.ingestSensors(3, frame(true, 1600));
    CHECK(logic.status().ambientLight == m2::AmbientLight::Bright);
    CHECK(isOff(logic.status().computed));
    logic.ingestSensors(4, frame(true, 1999));
    CHECK(logic.status().ambientLight == m2::AmbientLight::Bright);
    logic.ingestSensors(5, frame(true, 2000));
    CHECK(logic.status().ambientLight == m2::AmbientLight::Dark);
    CHECK(isOn(logic.status().computed));
    return true;
}

bool lowerPolarityHysteresisReversesInterpretation() {
    m2::Config config = calibrated();
    config.polarity = m2::LightPolarity::DarkWhenLower;
    m2::LightingLogic logic;
    CHECK(automatic(logic, config));
    logic.ingestSensors(0, frame(true, 2000));
    CHECK(logic.status().ambientLight == m2::AmbientLight::Bright);
    logic.ingestSensors(1, frame(true, 1600));
    CHECK(logic.status().ambientLight == m2::AmbientLight::Dark);
    logic.ingestSensors(2, frame(false, 1999));
    CHECK(isOn(logic.status().computed));
    logic.ingestSensors(3, frame(true, 2000));
    CHECK(isOff(logic.status().computed));
    return true;
}

bool invalidLdrValuesAndAvailabilityClearEvidence() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    const int invalid[] = {-1, 4096};
    for (int raw : invalid) {
        logic.ingestSensors(0, frame(true));
        CHECK(isOn(logic.status().computed));
        logic.ingestSensors(1, frame(true, raw));
        CHECK(logic.status().rawLight == raw);
        CHECK(!logic.status().ldrValid && !logic.status().motionHeld);
        CHECK(logic.status().ambientLight == m2::AmbientLight::Unknown);
        CHECK(isOff(logic.status().computed));
    }
    logic.ingestSensors(2, {true, true, false, 2500});
    CHECK(!logic.status().ldrAvailable && !logic.status().ldrValid);
    CHECK(isOff(logic.status().computed));
    logic.ingestSensors(3, frame(false, 1800));
    CHECK(logic.status().ambientLight == m2::AmbientLight::Unknown);
    CHECK(isOff(logic.status().computed));
    return true;
}

bool unavailablePirCannotInventMotionOrReplayHold() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    logic.ingestSensors(0, frame(true));
    logic.ingestSensors(1, {false, true, true, 2500});
    CHECK(!logic.status().pirAvailable && !logic.status().pirValid);
    CHECK(!logic.status().motionHigh && !logic.status().motionHeld);
    CHECK(isOff(logic.status().computed));
    logic.ingestSensors(2, frame(false));
    CHECK(logic.status().pirValid && isOff(logic.status().computed));
    return true;
}

bool warmupRequiresFreshPostWarmupSample() {
    m2::Config config = calibrated();
    config.pirWarmupMs = 1000;
    m2::LightingLogic logic;
    CHECK(automatic(logic, config));
    logic.ingestSensors(999, frame(true));
    CHECK(logic.status().pirWarming && !logic.status().pirValid);
    CHECK(isOff(logic.status().computed));
    logic.tick(1000);
    CHECK(!logic.status().pirWarming && !logic.status().pirValid);
    CHECK(isOff(logic.status().computed));
    logic.ingestSensors(1000, frame(true));
    CHECK(logic.status().pirValid && isOn(logic.status().computed));
    return true;
}

bool uncalibratedLdrPreventsAutomaticButNotManualRequests() {
    m2::Config config = calibrated();
    config.calibrationConfirmed = false;
    m2::LightingLogic logic;
    CHECK(automatic(logic, config));
    logic.ingestSensors(0, frame(true, 4095));
    CHECK(logic.status().rawLight == 4095 && !logic.status().ldrValid);
    CHECK(logic.status().ambientLight == m2::AmbientLight::Unknown);
    CHECK(isOff(logic.status().computed));
    CHECK(logic.setMode(m2::Mode::Manual));
    CHECK(logic.setMaster(1));
    CHECK(isOn(logic.status().computed));
    return true;
}

bool freshnessExpiresAtExactDeadline() {
    m2::Config config = calibrated();
    config.sensorFreshnessMs = 1000;
    m2::LightingLogic logic;
    CHECK(automatic(logic, config));
    logic.ingestSensors(0, frame(true));
    logic.tick(999);
    CHECK(logic.status().sensorFresh && isOn(logic.status().computed));
    logic.tick(1000);
    CHECK(!logic.status().sensorFresh && !logic.status().pirValid);
    CHECK(!logic.status().ldrValid && !logic.status().motionHeld);
    CHECK(logic.status().rawLight == 2500);
    CHECK(logic.status().ambientLight == m2::AmbientLight::Unknown);
    CHECK(isOff(logic.status().computed));
    return true;
}

bool staleGapRecoveryDoesNotReuseHysteresisOrMotion() {
    m2::Config config = calibrated();
    config.sensorFreshnessMs = 1000;
    m2::LightingLogic logic;
    CHECK(automatic(logic, config));
    logic.ingestSensors(0, frame(true));
    CHECK(isOn(logic.status().computed));
    logic.ingestSensors(1000, frame(false, 1800));  // No intervening tick.
    CHECK(logic.status().ambientLight == m2::AmbientLight::Unknown);
    CHECK(!logic.status().motionHeld && isOff(logic.status().computed));
    logic.ingestSensors(1001, frame(false));
    CHECK(isOff(logic.status().computed));
    logic.ingestSensors(1002, frame(true));
    CHECK(isOn(logic.status().computed));
    return true;
}

bool observedStaleFrameCannotReviveAfterCounterWrap() {
    m2::Config config = calibrated();
    config.sensorFreshnessMs = 1000;
    m2::LightingLogic logic;
    CHECK(automatic(logic, config));
    logic.ingestSensors(0, frame(true));
    logic.tick(1000);
    CHECK(!logic.status().sensorFresh && !logic.status().pirValid);
    logic.tick(0x70000000U);
    logic.tick(0xe0000000U);
    logic.tick(0);
    CHECK(!logic.status().sensorFresh && !logic.status().pirValid);
    CHECK(!logic.status().ldrValid && !logic.status().motionHeld);
    CHECK(logic.status().ambientLight == m2::AmbientLight::Unknown);
    CHECK(isOff(logic.status().computed));
    logic.ingestSensors(1, frame(false, 1800));
    CHECK(logic.status().sensorFresh);
    CHECK(logic.status().ambientLight == m2::AmbientLight::Unknown);
    return true;
}

bool manualToAutomaticClearsFlagsAndRequiresNewFrame() {
    m2::LightingLogic logic;
    CHECK(logic.begin(0, calibrated()));
    CHECK(logic.setColor(1, 2, 3));
    CHECK(logic.setMaster(1));
    logic.ingestSensors(0, frame(true));
    CHECK(logic.setMode(m2::Mode::Automatic));
    CHECK(isOff(logic.status().requestedManual));
    CHECK(isOff(logic.status().computed) && !logic.status().sensorFresh);
    logic.tick(1);
    CHECK(isOff(logic.status().computed));
    logic.ingestSensors(1, frame(true));
    CHECK(isOn(logic.status().computed));
    return true;
}

bool automaticToManualClearsOnFlagsWithoutRestoringOldCommand() {
    m2::LightingLogic logic;
    CHECK(logic.begin(0, calibrated()));
    CHECK(logic.setColor(1, 2, 3));
    CHECK(logic.setMaster(1));
    CHECK(logic.setMode(m2::Mode::Automatic));
    logic.ingestSensors(0, frame(true));
    CHECK(isOn(logic.status().computed));
    CHECK(logic.setMode(m2::Mode::Manual));
    CHECK(isOff(logic.status().computed) && isOff(logic.status().requestedManual));
    CHECK(logic.status().requestedManual.red == 1);
    logic.ingestSensors(1, frame(true));
    CHECK(isOff(logic.status().computed));
    return true;
}

bool sameModeCommandsAreIdempotent() {
    m2::LightingLogic logic;
    CHECK(logic.begin(0, calibrated()));
    CHECK(logic.setMaster(1));
    CHECK(logic.setMode(m2::Mode::Manual));
    CHECK(isOn(logic.status().computed));
    CHECK(logic.setMode(m2::Mode::Automatic));
    logic.ingestSensors(0, frame(true));
    logic.setClockVerified(true);
    CHECK(logic.submitSchedule(request(1)));
    CHECK(logic.setMode(m2::Mode::Automatic));
    CHECK(logic.status().scheduleActive && logic.status().motionHeld);
    CHECK(isOn(logic.status().computed));
    return true;
}

bool invalidAutomaticConfigPreservesWorkingState() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    logic.ingestSensors(0, frame(true));
    const m2::Config original = logic.config();
    m2::Config invalid = original;
    invalid.inactivityTimeoutMs = 0;
    CHECK(!logic.setAutomaticConfig(1, invalid));
    invalid = original;
    invalid.inactivityTimeoutMs = 0x80000000U;
    CHECK(!logic.setAutomaticConfig(1, invalid));
    invalid = original;
    invalid.pirWarmupMs = 0x80000000U;
    CHECK(!logic.setAutomaticConfig(1, invalid));
    invalid = original;
    invalid.sensorPollIntervalMs = 0;
    CHECK(!logic.setAutomaticConfig(1, invalid));
    invalid = original;
    invalid.sensorFreshnessMs = original.sensorPollIntervalMs - 1U;
    CHECK(!logic.setAutomaticConfig(1, invalid));
    invalid = original;
    invalid.sensorFreshnessMs = 0x80000000U;
    CHECK(!logic.setAutomaticConfig(1, invalid));
    invalid = original;
    invalid.darkThreshold = -1;
    CHECK(!logic.setAutomaticConfig(1, invalid));
    invalid = original;
    invalid.darkThreshold = 4096;
    CHECK(!logic.setAutomaticConfig(1, invalid));
    invalid = original;
    invalid.hysteresis = 0;
    CHECK(!logic.setAutomaticConfig(1, invalid));
    invalid = original;
    invalid.hysteresis = -1;
    CHECK(!logic.setAutomaticConfig(1, invalid));
    invalid = original;
    invalid.hysteresis = 5000;
    CHECK(!logic.setAutomaticConfig(1, invalid));
    invalid = original;
    invalid.darkThreshold = 10;
    CHECK(!logic.setAutomaticConfig(1, invalid));
    invalid = original;
    invalid.darkThreshold = 4000;
    CHECK(!logic.setAutomaticConfig(1, invalid));
    invalid = original;
    invalid.polarity = static_cast<m2::LightPolarity>(99);
    CHECK(!logic.setAutomaticConfig(1, invalid));
    CHECK(logic.config().inactivityTimeoutMs == original.inactivityTimeoutMs);
    CHECK(logic.config().darkThreshold == original.darkThreshold);
    CHECK(logic.status().motionHeld && isOn(logic.status().computed));
    return true;
}

bool validConfigResetsAutomaticEvidenceAndPreservesManualRequest() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    logic.ingestSensors(0, frame(true));
    m2::Config config = calibrated();
    config.darkThreshold = 3000;
    config.hysteresis = 100;
    CHECK(logic.setAutomaticConfig(100, config));
    CHECK(!logic.status().sensorFresh && !logic.status().motionHeld);
    CHECK(logic.status().ambientLight == m2::AmbientLight::Unknown);
    CHECK(isOff(logic.status().computed));
    logic.tick(100);
    CHECK(isOff(logic.status().computed));
    logic.ingestSensors(100, frame(true, 3500));
    CHECK(isOn(logic.status().computed));
    CHECK(logic.setMode(m2::Mode::Manual));
    CHECK(logic.setManual({1, 0, 1, 10, 20, 30, 40}));
    const m2::LightingState before = logic.status().computed;
    config.pirWarmupMs = 1000;
    CHECK(logic.setAutomaticConfig(200, config));
    CHECK(logic.status().pirWarming);
    CHECK(same(before, logic.status().computed));
    return true;
}

bool invalidBeginClearsOnStateAndValidRebeginResetsEverything() {
    m2::LightingLogic logic;
    CHECK(logic.begin(0, calibrated()));
    CHECK(logic.setMaster(1));
    m2::Config invalid = calibrated();
    invalid.hysteresis = 0;
    CHECK(!logic.begin(1, invalid));
    CHECK(!logic.status().initialized && isOff(logic.status().computed));
    CHECK(!logic.setMaster(1));
    CHECK(automatic(logic));
    logic.setClockVerified(true);
    CHECK(logic.submitSchedule(request(1)));
    logic.ingestSensors(0, frame(true));
    CHECK(logic.begin(10, m2::defaultConfig()));
    CHECK(logic.status().mode == m2::Mode::Manual && isOff(logic.status().computed));
    CHECK(!logic.status().scheduleActive && !logic.status().clockVerified);
    CHECK(logic.status().pirWarming && !logic.status().sensorFresh);
    return true;
}

bool scheduleRejectsManualAndUnverifiedClock() {
    m2::LightingLogic logic;
    CHECK(logic.begin(0, calibrated()));
    CHECK(logic.setMaster(1));
    logic.setClockVerified(true);
    CHECK(!logic.submitSchedule(request(0)));
    CHECK(isOn(logic.status().computed));
    CHECK(logic.setMode(m2::Mode::Automatic));
    logic.setClockVerified(false);
    CHECK(!logic.submitSchedule(request(1)));
    CHECK(!logic.status().scheduleActive && isOff(logic.status().computed));
    return true;
}

bool validScheduleSelectsSceneButCannotBypassSensors() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    logic.setClockVerified(true);
    CHECK(logic.submitSchedule({1, 0, 1, 7, 8, 9, 10}));
    CHECK(logic.status().scheduleActive && isOff(logic.status().computed));
    logic.ingestSensors(0, frame(false));
    CHECK(isOff(logic.status().computed));
    logic.ingestSensors(1, frame(true));
    CHECK(logic.status().computed.relay1On && !logic.status().computed.relay2On);
    CHECK(logic.status().computed.stripOn && logic.status().computed.red == 7);
    CHECK(logic.status().computed.green == 8 && logic.status().computed.blue == 9);
    CHECK(logic.status().computed.brightness == 10);
    logic.ingestSensors(2, frame(true, 0));
    CHECK(isOff(logic.status().computed));
    logic.ingestSensors(3, {false, true, true, 2500});
    CHECK(isOff(logic.status().computed));
    return true;
}

bool invalidScheduleIsAtomicAndUsesManualValidation() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    logic.setClockVerified(true);
    CHECK(logic.submitSchedule({1, 0, 1, 1, 2, 3, 4}));
    const m2::LightingState scene = logic.status().automaticScene;
    CHECK(!logic.submitSchedule({2, 0, 1, 1, 2, 3, 4}));
    CHECK(!logic.submitSchedule({1, 0, 1, -1, 2, 3, 4}));
    CHECK(!logic.submitSchedule({1, 0, 1, 1, 2, 3, 256}));
    CHECK(same(scene, logic.status().automaticScene));
    CHECK(logic.status().scheduleActive);
    return true;
}

bool scheduleOffSceneRemainsOffDuringMotion() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    logic.ingestSensors(0, frame(true));
    CHECK(isOn(logic.status().computed));
    logic.setClockVerified(true);
    CHECK(logic.submitSchedule(request(0)));
    CHECK(isOff(logic.status().automaticScene) && isOff(logic.status().computed));
    logic.ingestSensors(1, frame(true));
    CHECK(isOff(logic.status().computed));
    return true;
}

bool clockLossSuspendsScheduleUntilNewVerifiedEvent() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    logic.ingestSensors(0, frame(true));
    logic.setClockVerified(true);
    CHECK(logic.submitSchedule(request(1)));
    CHECK(isOn(logic.status().computed));
    logic.setClockVerified(false);
    CHECK(logic.status().scheduleActive && logic.status().scheduleSuspended);
    CHECK(isOff(logic.status().computed));
    CHECK(!logic.submitSchedule(request(1)));
    logic.setClockVerified(true);
    logic.ingestSensors(1, frame(true));
    CHECK(logic.status().scheduleSuspended && isOff(logic.status().computed));
    CHECK(!logic.submitSchedule({1, 1, 1, 256, 0, 0, 64}));
    CHECK(logic.status().scheduleSuspended);
    CHECK(logic.submitSchedule(request(1)));
    CHECK(!logic.status().scheduleSuspended && isOn(logic.status().computed));
    return true;
}

bool localAutomaticControlDoesNotRequireCivilClock() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    CHECK(!logic.status().clockVerified && !logic.status().scheduleActive);
    logic.ingestSensors(0, frame(true));
    CHECK(isOn(logic.status().computed));
    logic.setClockVerified(false);
    CHECK(isOn(logic.status().computed));
    return true;
}

bool modeChangesClearScheduleRatherThanReplayOldScene() {
    m2::LightingLogic logic;
    CHECK(automatic(logic));
    logic.setClockVerified(true);
    CHECK(logic.submitSchedule(request(0)));
    CHECK(logic.setMode(m2::Mode::Manual));
    CHECK(!logic.status().scheduleActive && !logic.status().scheduleSuspended);
    CHECK(logic.setMaster(1));
    CHECK(logic.setMode(m2::Mode::Automatic));
    CHECK(isOff(logic.status().computed));
    CHECK(isOn(logic.status().automaticScene));
    logic.ingestSensors(1, frame(true));
    CHECK(isOn(logic.status().computed));
    return true;
}

bool scheduleCannotOverrideWarmupOrMissingCalibration() {
    m2::Config config = calibrated();
    config.pirWarmupMs = 1000;
    m2::LightingLogic logic;
    CHECK(automatic(logic, config));
    logic.setClockVerified(true);
    CHECK(logic.submitSchedule(request(1)));
    logic.ingestSensors(999, frame(true));
    CHECK(isOff(logic.status().computed));
    config.calibrationConfirmed = false;
    config.pirWarmupMs = 0;
    CHECK(logic.setAutomaticConfig(1000, config));
    logic.ingestSensors(1000, frame(true));
    CHECK(isOff(logic.status().computed));
    return true;
}

bool inactivityAndFreshnessHandleMillisRollover() {
    const std::uint32_t start = UINT32_MAX - 100U;
    m2::LightingLogic logic;
    CHECK(automatic(logic, calibrated(), start));
    logic.ingestSensors(start, frame(true));
    logic.ingestSensors(after(start, 9999), frame(false));
    CHECK(isOn(logic.status().computed));
    logic.ingestSensors(after(start, 10000), frame(false));
    CHECK(isOff(logic.status().computed));
    m2::Config config = calibrated();
    config.sensorFreshnessMs = 1000;
    CHECK(automatic(logic, config, start));
    logic.ingestSensors(start, frame(true));
    logic.tick(after(start, 999));
    CHECK(isOn(logic.status().computed));
    logic.tick(after(start, 1000));
    CHECK(isOff(logic.status().computed));
    return true;
}

bool warmupHandlesRolloverAndDoesNotRecurLater() {
    const std::uint32_t start = UINT32_MAX - 500U;
    m2::Config config = calibrated();
    config.pirWarmupMs = 1000;
    m2::LightingLogic logic;
    CHECK(automatic(logic, config, start));
    logic.ingestSensors(after(start, 999), frame(true));
    CHECK(logic.status().pirWarming && isOff(logic.status().computed));
    logic.ingestSensors(after(start, 1000), frame(true));
    CHECK(!logic.status().pirWarming && isOn(logic.status().computed));
    // Continue through a later observed cycle: readiness is latched, not replayed.
    logic.tick(0x70000000U);
    logic.tick(0xe0000000U);
    logic.ingestSensors(start, frame(true));
    CHECK(!logic.status().pirWarming && logic.status().pirValid);
    CHECK(isOn(logic.status().computed));
    return true;
}

bool configurationAcceptedBoundariesAreUsable() {
    m2::Config config = calibrated();
    config.inactivityTimeoutMs = 1;
    config.pirWarmupMs = 0;
    config.sensorPollIntervalMs = 1;
    config.sensorFreshnessMs = 1;
    config.darkThreshold = 1;
    config.hysteresis = 1;
    m2::LightingLogic logic;
    CHECK(automatic(logic, config));
    logic.ingestSensors(0, frame(true, 2));
    CHECK(isOn(logic.status().computed));
    config.inactivityTimeoutMs = 0x7fffffffU;
    config.pirWarmupMs = 0x7fffffffU;
    config.sensorPollIntervalMs = 0x7fffffffU;
    config.sensorFreshnessMs = 0x7fffffffU;
    config.darkThreshold = 4094;
    CHECK(logic.setAutomaticConfig(0, config));
    logic.ingestSensors(0x7ffffffeU, frame(true, 4095));
    CHECK(logic.status().pirWarming);
    logic.ingestSensors(0x7fffffffU, frame(true, 4095));
    CHECK(!logic.status().pirWarming && isOn(logic.status().computed));
    return true;
}

bool actualE2AndM2CoresKeepSeparateMotionState() {
    e2::HallwayLogic hallway;
    m2::LightingLogic room;
    CHECK(hallway.begin(0, {10000, 0}));
    CHECK(automatic(room));
    room.ingestSensors(0, frame(true));
    hallway.update(0, false);
    CHECK(isOn(room.status().computed) && !hallway.status().lightOn);
    hallway.update(500, true);
    room.ingestSensors(500, {false, false, true, 2500});
    CHECK(hallway.status().lightOn && isOff(room.status().computed));
    hallway.update(10499, false);
    CHECK(hallway.status().lightOn);
    hallway.update(10500, false);
    CHECK(!hallway.status().lightOn && hallway.timeoutMs() == 10000);
    return true;
}

bool m2InstancesDoNotShareModeSensorsOrScheduleState() {
    m2::LightingLogic first;
    m2::LightingLogic second;
    CHECK(automatic(first));
    CHECK(second.begin(0, calibrated()));
    first.ingestSensors(0, frame(true));
    CHECK(isOn(first.status().computed) && isOff(second.status().computed));
    first.setClockVerified(true);
    CHECK(first.submitSchedule(request(0)));
    CHECK(second.setMaster(1));
    CHECK(isOff(first.status().computed) && isOn(second.status().computed));
    CHECK(!second.status().clockVerified && !second.status().scheduleActive);
    CHECK(second.status().mode == m2::Mode::Manual);
    return true;
}

bool inhibitedBoundaryTracksOnRequestWithoutClaimingPhysicalOn() {
    m2::LightingLogic logic;
    m2::InhibitedOutputs outputs;
    CHECK(logic.begin(0, calibrated()));
    CHECK(logic.setMaster(1));
    outputs.apply(logic.status().computed);
    CHECK(isOn(outputs.status().lastComputedRequest));
    CHECK(outputs.status().relay1 == m2::PhysicalState::Unknown);
    CHECK(outputs.status().relay2 == m2::PhysicalState::Unknown);
    CHECK(outputs.status().strip == m2::PhysicalState::Unknown);
    CHECK(!outputs.status().relayHardwareEnabled && !outputs.status().stripHardwareEnabled);
    CHECK(!outputs.status().relayDriverImplemented && !outputs.status().stripDriverImplemented);
    CHECK(!outputs.status().physicalFeedbackAvailable && !outputs.status().outputTransmissionAttempted);
    return true;
}

bool inhibitedBoundaryTracksOffWithoutClaimingPhysicalOff() {
    m2::LightingLogic logic;
    m2::InhibitedOutputs outputs;
    CHECK(logic.begin(0, calibrated()));
    CHECK(logic.setMaster(1));
    outputs.apply(logic.status().computed);
    CHECK(logic.setMaster(0));
    outputs.apply(logic.status().computed);
    CHECK(isOff(outputs.status().lastComputedRequest));
    CHECK(outputs.status().relay1 == m2::PhysicalState::Unknown);
    CHECK(outputs.status().relay2 == m2::PhysicalState::Unknown);
    CHECK(outputs.status().strip == m2::PhysicalState::Unknown);
    CHECK(!outputs.status().relayHardwareEnabled && !outputs.status().stripHardwareEnabled);
    CHECK(!outputs.status().relayDriverImplemented && !outputs.status().stripDriverImplemented);
    CHECK(!outputs.status().physicalFeedbackAvailable && !outputs.status().outputTransmissionAttempted);
    outputs.begin();
    CHECK(isOff(outputs.status().lastComputedRequest));
    CHECK(outputs.status().strip == m2::PhysicalState::Unknown);
    return true;
}

struct TestCase { const char* name; bool (*run)(); };
}  // namespace

int main() {
    const TestCase tests[] = {
        {"startup defaults and uninitialized safety", startupDefaultsAndUninitializedSafety},
        {"manual ON ignores automatic sensor decisions", manualOnIgnoresAutomaticSensorDecisions},
        {"manual OFF preserves color and brightness", manualOffKeepsColorAndBrightness},
        {"relay channels and strip requests are independent", relayChannelsAndStripAreIndependent},
        {"manual color changes do not energize OFF requests", manualColorChangesDoNotEnergizeOffRequests},
        {"manual brightness bounds and zero are valid", manualBrightnessBoundsAndZeroAreValid},
        {"invalid manual requests are atomic", invalidManualRequestsAreAtomic},
        {"invalid convenience commands and enums do not mutate", invalidConvenienceCommandsAndEnumsDoNotMutate},
        {"automatic darkness and motion request ON", automaticDarkMotionRequestsOn},
        {"automatic darkness without motion stays OFF", automaticDarkWithoutMotionStaysOff},
        {"brightness and motion force OFF and clear prior hold", brightMotionForcesOffAndClearsPriorHold},
        {"automatic inactivity expires at exact deadline", automaticInactivityExpiresAtExactDeadline},
        {"repeated motion extends automatic illumination", repeatedMotionExtendsAutomaticIllumination},
        {"continuous fresh HIGH survives multiple timeouts", continuousFreshHighSurvivesMultipleTimeouts},
        {"cached valid HIGH holds without timestamp refresh", cachedValidHighHoldsUntilFreshnessWithoutRefreshingTimestamp},
        {"higher polarity hysteresis uses exact boundaries", higherPolarityHysteresisUsesBothExactBoundaries},
        {"lower polarity reverses hysteresis interpretation", lowerPolarityHysteresisReversesInterpretation},
        {"invalid LDR values and availability clear evidence", invalidLdrValuesAndAvailabilityClearEvidence},
        {"unavailable PIR cannot invent motion or replay hold", unavailablePirCannotInventMotionOrReplayHold},
        {"warm-up requires fresh post-warm-up sample", warmupRequiresFreshPostWarmupSample},
        {"uncalibrated LDR prevents automatic requests", uncalibratedLdrPreventsAutomaticButNotManualRequests},
        {"sensor freshness expires at exact deadline", freshnessExpiresAtExactDeadline},
        {"stale-gap recovery cannot reuse hysteresis or motion", staleGapRecoveryDoesNotReuseHysteresisOrMotion},
        {"observed stale frame cannot revive after counter wrap", observedStaleFrameCannotReviveAfterCounterWrap},
        {"Manual to Automatic clears flags and requires new frame", manualToAutomaticClearsFlagsAndRequiresNewFrame},
        {"Automatic to Manual never restores old ON command", automaticToManualClearsOnFlagsWithoutRestoringOldCommand},
        {"same-mode commands are idempotent", sameModeCommandsAreIdempotent},
        {"invalid automatic config preserves working state", invalidAutomaticConfigPreservesWorkingState},
        {"valid config resets evidence and preserves manual request", validConfigResetsAutomaticEvidenceAndPreservesManualRequest},
        {"invalid begin and valid rebegin reset safely", invalidBeginClearsOnStateAndValidRebeginResetsEverything},
        {"schedule rejects Manual mode and unverified clock", scheduleRejectsManualAndUnverifiedClock},
        {"valid schedule selects scene without bypassing sensors", validScheduleSelectsSceneButCannotBypassSensors},
        {"invalid schedule is atomic and uses manual validation", invalidScheduleIsAtomicAndUsesManualValidation},
        {"schedule OFF scene remains OFF during motion", scheduleOffSceneRemainsOffDuringMotion},
        {"clock loss suspends until new verified schedule event", clockLossSuspendsScheduleUntilNewVerifiedEvent},
        {"local automatic control needs no civil clock", localAutomaticControlDoesNotRequireCivilClock},
        {"mode changes clear schedules without replay", modeChangesClearScheduleRatherThanReplayOldScene},
        {"schedule cannot override warm-up or calibration", scheduleCannotOverrideWarmupOrMissingCalibration},
        {"inactivity and freshness handle millis rollover", inactivityAndFreshnessHandleMillisRollover},
        {"warm-up handles rollover and does not recur", warmupHandlesRolloverAndDoesNotRecurLater},
        {"accepted configuration boundaries are usable", configurationAcceptedBoundariesAreUsable},
        {"actual E2 and M2 cores keep separate motion state", actualE2AndM2CoresKeepSeparateMotionState},
        {"M2 instances have independent state", m2InstancesDoNotShareModeSensorsOrScheduleState},
        {"inhibited ON request never claims physical ON", inhibitedBoundaryTracksOnRequestWithoutClaimingPhysicalOn},
        {"inhibited OFF request never claims physical OFF", inhibitedBoundaryTracksOffWithoutClaimingPhysicalOff}
    };
    unsigned passed = 0;
    unsigned failed = 0;
    for (const TestCase& test : tests) {
        const bool ok = test.run();
        std::printf("%s: %s\n", ok ? "PASS" : "FAIL", test.name);
        if (ok) ++passed;
        else ++failed;
    }
    std::printf("M2 results: %u passed, %u failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
