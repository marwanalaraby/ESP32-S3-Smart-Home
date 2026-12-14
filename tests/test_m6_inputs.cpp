#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>

#include "../src/features/m6_curtains/m6_inputs.h"

namespace {
bool check(bool condition, const char* expression, int line) {
    if (!condition) std::printf("  line %d: %s\n", line, expression);
    return condition;
}
#define CHECK(expression) \
    do { \
        if (!check((expression), #expression, __LINE__)) return false; \
    } while (false)

std::uint32_t after(std::uint32_t start, std::uint32_t elapsed) {
    return static_cast<std::uint32_t>(start + elapsed);
}

m6::LimitConfig verifiedLimits() {
    m6::LimitConfig config = m6::defaultLimitConfig();
    config.wiringVerified = true;
    return config;
}

m6::LimitFrame pair(bool open, bool closed) {
    return {true, true, open, closed};
}

bool unknown(const m6::LimitSnapshot& status) {
    return !status.debounced && status.endpoint == m6::Endpoint::Unknown;
}

bool invalidLight(const m6::LightSnapshot& status) {
    return !status.valid && !status.fresh && status.lux == -1.0F;
}

bool near(float actual, float expected, float tolerance = 0.001F) {
    return std::fabs(actual - expected) <= tolerance;
}

bool uninitializedInputsIgnoreFrames() {
    m6::LimitInputs limits;
    m6::LightInputs light;
    CHECK(!limits.status().available && !limits.status().valid);
    CHECK(!limits.status().fresh && unknown(limits.status()));
    CHECK(invalidLight(light.status()) && !light.status().available);
    limits.ingest(100, pair(true, false));
    light.ingest(100, {true, true, 100.0F});
    limits.tick(1000);
    light.tick(1000);
    CHECK(!limits.status().available && unknown(limits.status()));
    CHECK(!light.status().available && invalidLight(light.status()));
    return true;
}

bool defaultLimitsRequireReviewedWiring() {
    const m6::LimitConfig config = m6::defaultLimitConfig();
    CHECK(config.debounceMs == 30 && config.freshnessMs == 250);
    CHECK(config.openActiveHigh && config.closedActiveHigh && !config.wiringVerified);
    m6::LimitInputs limits;
    CHECK(limits.begin(0, config));
    limits.ingest(0, pair(true, false));
    limits.ingest(30, pair(true, false));
    CHECK(limits.status().available && limits.status().fresh);
    CHECK(limits.status().rawOpen && !limits.status().rawClosed);
    CHECK(!limits.status().valid && unknown(limits.status()));
    CHECK(!limits.config().wiringVerified);
    return true;
}

bool startupPairRequiresNewConfirmingFrame() {
    m6::LimitInputs limits;
    CHECK(limits.begin(0, verifiedLimits()));
    CHECK(!limits.status().valid && unknown(limits.status()));
    limits.ingest(0, pair(false, false));
    CHECK(limits.status().valid && unknown(limits.status()));
    limits.tick(30);
    CHECK(unknown(limits.status()));
    limits.ingest(30, pair(false, false));
    CHECK(limits.status().debounced);
    CHECK(limits.status().endpoint == m6::Endpoint::Neither);
    return true;
}

bool openAssertionIsImmediateBeforeDebounce() {
    m6::LimitInputs limits;
    CHECK(limits.begin(0, verifiedLimits()));
    limits.ingest(0, pair(false, false));
    limits.ingest(30, pair(false, false));
    limits.ingest(40, pair(true, false));
    CHECK(limits.status().valid && limits.status().rawOpen);
    CHECK(!limits.status().rawClosed && unknown(limits.status()));
    limits.ingest(69, pair(true, false));
    CHECK(limits.status().rawOpen && unknown(limits.status()));
    limits.ingest(70, pair(true, false));
    CHECK(limits.status().debounced);
    CHECK(limits.status().endpoint == m6::Endpoint::Open);
    return true;
}

bool closedAssertionIsImmediateBeforeDebounce() {
    m6::LimitInputs limits;
    CHECK(limits.begin(0, verifiedLimits()));
    limits.ingest(10, pair(false, true));
    CHECK(limits.status().valid && limits.status().rawClosed);
    CHECK(!limits.status().rawOpen && unknown(limits.status()));
    limits.ingest(40, pair(false, true));
    CHECK(limits.status().endpoint == m6::Endpoint::Closed);
    CHECK(limits.status().debounced);
    return true;
}

bool releaseRequiresWholePairDebounce() {
    m6::LimitInputs limits;
    CHECK(limits.begin(0, verifiedLimits()));
    limits.ingest(0, pair(true, false));
    limits.ingest(30, pair(true, false));
    CHECK(limits.status().endpoint == m6::Endpoint::Open);
    limits.ingest(40, pair(false, false));
    CHECK(!limits.status().rawOpen && unknown(limits.status()));
    limits.tick(70);
    CHECK(unknown(limits.status()));
    limits.ingest(70, pair(false, false));
    CHECK(limits.status().debounced);
    CHECK(limits.status().endpoint == m6::Endpoint::Neither);
    return true;
}

bool eitherContactBounceRestartsPairTimer() {
    m6::LimitInputs limits;
    CHECK(limits.begin(0, verifiedLimits()));
    limits.ingest(0, pair(true, false));
    limits.ingest(20, pair(false, false));
    limits.ingest(25, pair(true, false));
    limits.ingest(54, pair(true, false));
    CHECK(unknown(limits.status()));
    limits.ingest(55, pair(true, false));
    CHECK(limits.status().endpoint == m6::Endpoint::Open);
    // A change in the other contact invalidates the previously stable pair.
    limits.ingest(56, pair(false, true));
    CHECK(!limits.status().rawOpen && limits.status().rawClosed);
    CHECK(unknown(limits.status()));
    limits.ingest(85, pair(false, true));
    CHECK(unknown(limits.status()));
    limits.ingest(86, pair(false, true));
    CHECK(limits.status().endpoint == m6::Endpoint::Closed);
    return true;
}

bool contradictionIsPublishedImmediately() {
    m6::LimitInputs limits;
    CHECK(limits.begin(0, verifiedLimits()));
    limits.ingest(0, pair(true, true));
    CHECK(limits.status().valid && limits.status().rawOpen && limits.status().rawClosed);
    CHECK(limits.status().endpoint == m6::Endpoint::Contradictory);
    CHECK(!limits.status().debounced);
    limits.ingest(30, pair(true, true));
    CHECK(limits.status().debounced);
    CHECK(limits.status().endpoint == m6::Endpoint::Contradictory);
    limits.ingest(31, pair(true, false));
    CHECK(unknown(limits.status()));
    limits.ingest(61, pair(true, false));
    CHECK(limits.status().endpoint == m6::Endpoint::Open);
    return true;
}

bool polarityIsConfigurablePerContact() {
    m6::LimitConfig config = verifiedLimits();
    config.openActiveHigh = false;
    config.closedActiveHigh = true;
    m6::LimitInputs limits;
    CHECK(limits.begin(0, config));
    limits.ingest(0, pair(false, false));
    CHECK(limits.status().rawOpen && !limits.status().rawClosed);
    limits.ingest(30, pair(false, false));
    CHECK(limits.status().endpoint == m6::Endpoint::Open);
    limits.ingest(40, pair(true, true));
    CHECK(!limits.status().rawOpen && limits.status().rawClosed);
    limits.ingest(70, pair(true, true));
    CHECK(limits.status().endpoint == m6::Endpoint::Closed);
    return true;
}

bool unavailableLimitsDiscardEndpointAndHistory() {
    m6::LimitInputs limits;
    CHECK(limits.begin(0, verifiedLimits()));
    limits.ingest(0, pair(true, false));
    limits.ingest(30, pair(true, false));
    limits.ingest(40, {false, true, true, false});
    CHECK(!limits.status().available && !limits.status().valid && !limits.status().fresh);
    CHECK(unknown(limits.status()));
    limits.ingest(100, pair(true, false));
    CHECK(limits.status().valid && unknown(limits.status()));
    limits.ingest(130, pair(true, false));
    CHECK(limits.status().endpoint == m6::Endpoint::Open);
    return true;
}

bool invalidLimitsDoNotMasqueradeAsNeither() {
    m6::LimitInputs limits;
    CHECK(limits.begin(0, verifiedLimits()));
    limits.ingest(0, pair(false, false));
    limits.ingest(30, pair(false, false));
    limits.ingest(40, {true, false, false, false});
    CHECK(limits.status().available && !limits.status().valid && !limits.status().fresh);
    CHECK(unknown(limits.status()));
    limits.ingest(41, pair(false, false));
    CHECK(limits.status().valid && unknown(limits.status()));
    return true;
}

bool limitsExpireAtExactFreshnessBoundary() {
    m6::LimitInputs limits;
    CHECK(limits.begin(0, verifiedLimits()));
    limits.ingest(10, pair(false, true));
    limits.ingest(40, pair(false, true));
    limits.tick(289);
    CHECK(limits.status().valid && limits.status().fresh);
    CHECK(limits.status().endpoint == m6::Endpoint::Closed);
    limits.tick(290);
    CHECK(!limits.status().valid && !limits.status().fresh);
    CHECK(unknown(limits.status()));
    return true;
}

bool arrivingFrameAfterLongGapRestartsDebounce() {
    m6::LimitInputs limits;
    CHECK(limits.begin(0, verifiedLimits()));
    limits.ingest(0, pair(true, false));
    limits.ingest(30, pair(true, false));
    limits.ingest(1000, pair(true, false));
    CHECK(limits.status().valid && limits.status().fresh);
    CHECK(unknown(limits.status()));
    limits.ingest(1030, pair(true, false));
    CHECK(limits.status().endpoint == m6::Endpoint::Open);
    return true;
}

bool limitDebounceAndFreshnessCrossRollover() {
    const std::uint32_t start = 0xfffffff0U;
    m6::LimitInputs limits;
    CHECK(limits.begin(start, verifiedLimits()));
    limits.ingest(start, pair(true, false));
    limits.ingest(after(start, 29), pair(true, false));
    CHECK(unknown(limits.status()));
    limits.ingest(after(start, 30), pair(true, false));
    CHECK(limits.status().endpoint == m6::Endpoint::Open);
    limits.tick(after(start, 279));
    CHECK(limits.status().valid);
    limits.tick(after(start, 280));
    CHECK(!limits.status().valid && unknown(limits.status()));
    return true;
}

bool observedStaleLimitsCannotReviveAfterFullWrap() {
    m6::LimitInputs limits;
    CHECK(limits.begin(0, verifiedLimits()));
    limits.ingest(100, pair(true, false));
    limits.ingest(130, pair(true, false));
    limits.tick(380);
    CHECK(!limits.status().valid);
    // Same uint32 value as a formerly fresh time after an unobserved full cycle.
    limits.tick(131);
    CHECK(!limits.status().valid && !limits.status().fresh && unknown(limits.status()));
    limits.ingest(132, pair(false, true));
    CHECK(limits.status().valid && unknown(limits.status()));
    return true;
}

bool zeroDebounceAcceptsFirstReviewedFrame() {
    m6::LimitConfig config = verifiedLimits();
    config.debounceMs = 0;
    m6::LimitInputs limits;
    CHECK(limits.begin(0, config));
    limits.ingest(0, pair(false, true));
    CHECK(limits.status().debounced && limits.status().endpoint == m6::Endpoint::Closed);
    limits.ingest(1, pair(false, false));
    CHECK(limits.status().debounced && limits.status().endpoint == m6::Endpoint::Neither);
    return true;
}

bool invalidLimitConfigurationResetsQualification() {
    m6::LimitInputs limits;
    CHECK(limits.begin(0, verifiedLimits()));
    limits.ingest(0, pair(true, false));
    limits.ingest(30, pair(true, false));
    m6::LimitConfig invalid = verifiedLimits();
    invalid.freshnessMs = 0;
    CHECK(!limits.begin(40, invalid));
    CHECK(!limits.status().available && !limits.status().valid && unknown(limits.status()));
    limits.ingest(100, pair(true, false));
    CHECK(!limits.status().available && unknown(limits.status()));
    invalid = verifiedLimits();
    invalid.debounceMs = 251;
    CHECK(!limits.begin(100, invalid));
    invalid = verifiedLimits();
    invalid.debounceMs = 0x80000000U;
    CHECK(!limits.begin(100, invalid));
    invalid = verifiedLimits();
    invalid.freshnessMs = 0x80000000U;
    CHECK(!limits.begin(100, invalid));
    return true;
}

bool maximumBoundedLimitDurationsAreAccepted() {
    m6::LimitConfig config = verifiedLimits();
    config.debounceMs = 0x7fffffffU;
    config.freshnessMs = 0x7fffffffU;
    m6::LimitInputs limits;
    CHECK(limits.begin(0, config));
    CHECK(limits.config().debounceMs == 0x7fffffffU);
    CHECK(limits.config().freshnessMs == 0x7fffffffU);
    limits.ingest(0, pair(true, false));
    limits.ingest(1, pair(true, false));
    limits.ingest(0x7fffffffU, pair(true, false));
    CHECK(limits.status().valid && limits.status().debounced);
    CHECK(limits.status().endpoint == m6::Endpoint::Open);
    return true;
}

bool lightDefaultsAndZeroLuxAreValid() {
    const m6::LightConfig config = m6::defaultLightConfig();
    CHECK(config.samplingIntervalMs == 1000 && config.freshnessMs == 3000);
    CHECK(config.maxLux == 54612.0F);
    m6::LightInputs light;
    CHECK(light.begin(0, config));
    CHECK(invalidLight(light.status()));
    light.ingest(1, {true, true, 0.0F});
    CHECK(light.status().available && light.status().valid && light.status().fresh);
    CHECK(light.status().lux == 0.0F);
    CHECK(light.config().samplingIntervalMs == 1000);
    return true;
}

bool lightUpperBoundIsInclusive() {
    m6::LightInputs light;
    CHECK(light.begin(0, m6::defaultLightConfig()));
    light.ingest(0, {true, true, 54612.0F});
    CHECK(light.status().valid && light.status().lux == 54612.0F);
    light.ingest(1, {true, true, 54612.5F});
    CHECK(light.status().available && invalidLight(light.status()));
    return true;
}

bool nonfiniteAndNegativeLuxCannotBecomeDarkness() {
    const float invalid[] = {-0.01F, -1.0F,
        std::numeric_limits<float>::quiet_NaN(),
        std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity()};
    m6::LightInputs light;
    CHECK(light.begin(0, m6::defaultLightConfig()));
    std::uint32_t now = 0;
    for (float value : invalid) {
        light.ingest(now++, {true, true, 100.0F});
        CHECK(light.status().valid);
        light.ingest(now++, {true, true, value});
        CHECK(light.status().available && invalidLight(light.status()));
    }
    return true;
}

bool unavailableLightDiscardsLastValidReading() {
    m6::LightInputs light;
    CHECK(light.begin(0, m6::defaultLightConfig()));
    light.ingest(0, {true, true, 600.0F});
    light.ingest(10, {false, true, 0.0F});
    CHECK(!light.status().available && invalidLight(light.status()));
    light.tick(11);
    CHECK(invalidLight(light.status()));
    return true;
}

bool explicitlyInvalidLightDiscardsLastValidReading() {
    m6::LightInputs light;
    CHECK(light.begin(0, m6::defaultLightConfig()));
    light.ingest(0, {true, true, 600.0F});
    light.ingest(10, {true, false, 0.0F});
    CHECK(light.status().available && invalidLight(light.status()));
    return true;
}

bool lightRecoversOnlyFromNewValidFrame() {
    m6::LightInputs light;
    CHECK(light.begin(0, m6::defaultLightConfig()));
    light.ingest(0, {true, true, 600.0F});
    light.ingest(10, {false, false, -1.0F});
    light.tick(20);
    CHECK(invalidLight(light.status()));
    light.ingest(21, {true, true, 12.5F});
    CHECK(light.status().available && light.status().fresh && light.status().valid);
    CHECK(light.status().lux == 12.5F);
    return true;
}

bool lightExpiresAtExactFreshnessBoundary() {
    m6::LightInputs light;
    CHECK(light.begin(0, m6::defaultLightConfig()));
    light.ingest(100, {true, true, 100.0F});
    light.tick(3099);
    CHECK(light.status().valid && light.status().fresh);
    light.tick(3100);
    CHECK(invalidLight(light.status()));
    return true;
}

bool lightFreshnessCrossesRollover() {
    const std::uint32_t start = 0xffffff00U;
    m6::LightInputs light;
    CHECK(light.begin(start, m6::defaultLightConfig()));
    light.ingest(start, {true, true, 25.0F});
    light.tick(after(start, 2999));
    CHECK(light.status().valid && light.status().lux == 25.0F);
    light.tick(after(start, 3000));
    CHECK(invalidLight(light.status()));
    return true;
}

bool observedStaleLightCannotReviveAfterFullWrap() {
    m6::LightInputs light;
    CHECK(light.begin(0, m6::defaultLightConfig()));
    light.ingest(100, {true, true, 25.0F});
    light.tick(3100);
    CHECK(invalidLight(light.status()));
    light.tick(101);
    CHECK(invalidLight(light.status()));
    light.ingest(102, {true, true, 0.0F});
    CHECK(light.status().valid && light.status().lux == 0.0F);
    return true;
}

bool invalidLightDurationsResetQualification() {
    m6::LightInputs light;
    CHECK(light.begin(0, m6::defaultLightConfig()));
    light.ingest(0, {true, true, 400.0F});
    m6::LightConfig invalid = m6::defaultLightConfig();
    invalid.samplingIntervalMs = 0;
    CHECK(!light.begin(1, invalid));
    CHECK(!light.status().available && invalidLight(light.status()));
    light.ingest(2, {true, true, 0.0F});
    CHECK(!light.status().available && invalidLight(light.status()));
    invalid = m6::defaultLightConfig();
    invalid.freshnessMs = 999;
    CHECK(!light.begin(3, invalid));
    invalid = m6::defaultLightConfig();
    invalid.freshnessMs = 0;
    CHECK(!light.begin(3, invalid));
    invalid = m6::defaultLightConfig();
    invalid.samplingIntervalMs = 0x80000000U;
    invalid.freshnessMs = 0xffffffffU;
    CHECK(!light.begin(3, invalid));
    invalid = m6::defaultLightConfig();
    invalid.freshnessMs = 0x80000000U;
    CHECK(!light.begin(3, invalid));
    return true;
}

bool invalidLightMaximumIsRejected() {
    const float invalid[] = {0.0F, -1.0F,
        std::numeric_limits<float>::quiet_NaN(),
        std::numeric_limits<float>::infinity()};
    m6::LightInputs light;
    for (float value : invalid) {
        m6::LightConfig config = m6::defaultLightConfig();
        config.maxLux = value;
        CHECK(!light.begin(0, config));
        CHECK(invalidLight(light.status()));
    }
    return true;
}

bool maximumBoundedLightDurationsAreAccepted() {
    m6::LightConfig config = m6::defaultLightConfig();
    config.samplingIntervalMs = 0x7fffffffU;
    config.freshnessMs = 0x7fffffffU;
    m6::LightInputs light;
    CHECK(light.begin(0, config));
    light.ingest(0, {true, true, 100.0F});
    light.tick(0x7ffffffeU);
    CHECK(light.status().valid);
    light.tick(0x7fffffffU);
    CHECK(invalidLight(light.status()));
    return true;
}

bool validReinitializationDropsPriorEvidence() {
    m6::LimitInputs limits;
    m6::LightInputs light;
    CHECK(limits.begin(0, verifiedLimits()));
    CHECK(light.begin(0, m6::defaultLightConfig()));
    limits.ingest(0, pair(true, false));
    limits.ingest(30, pair(true, false));
    light.ingest(30, {true, true, 100.0F});
    CHECK(limits.begin(40, verifiedLimits()));
    CHECK(light.begin(40, m6::defaultLightConfig()));
    CHECK(!limits.status().available && unknown(limits.status()));
    CHECK(!light.status().available && invalidLight(light.status()));
    limits.tick(100);
    light.tick(100);
    CHECK(unknown(limits.status()) && invalidLight(light.status()));
    return true;
}

bool limitAndLightQualificationAreIndependent() {
    m6::LimitInputs limits;
    m6::LightInputs light;
    CHECK(limits.begin(0, verifiedLimits()));
    CHECK(light.begin(0, m6::defaultLightConfig()));
    limits.ingest(0, pair(true, false));
    limits.ingest(30, pair(true, false));
    light.ingest(30, {true, true, 100.0F});
    light.ingest(40, {false, false, -1.0F});
    CHECK(limits.status().endpoint == m6::Endpoint::Open && limits.status().valid);
    limits.ingest(41, pair(true, true));
    CHECK(invalidLight(light.status()));
    CHECK(limits.status().endpoint == m6::Endpoint::Contradictory);
    light.ingest(42, {true, true, 0.0F});
    CHECK(light.status().valid && light.status().lux == 0.0F);
    CHECK(limits.status().endpoint == m6::Endpoint::Contradictory);
    return true;
}

bool bh1750ZeroAndDefaultScaleDecode() {
    float lux = -1.0F;
    CHECK(m6::decodeBh1750Sample(0, lux));
    CHECK(lux == 0.0F);
    CHECK(m6::decodeBh1750Sample(120, lux));
    CHECK(near(lux, 100.0F));
    CHECK(m6::decodeBh1750Sample(1, lux));
    CHECK(near(lux, 0.833333F));
    return true;
}

bool bh1750FullScalePolicyDoesNotOverwriteValue() {
    float lux = 25.0F;
    CHECK(!m6::decodeBh1750Sample(0xffffU, lux));
    CHECK(lux == 25.0F);
    CHECK(m6::decodeBh1750Sample(0xfffeU, lux));
    CHECK(near(lux, 54611.667F, 0.01F));
    m6::LightInputs light;
    CHECK(light.begin(0, m6::defaultLightConfig()));
    light.ingest(0, {true, true, lux});
    CHECK(light.status().valid);
    return true;
}

struct TestCase {
    const char* name;
    bool (*run)();
};
}  // namespace

int main() {
    const TestCase cases[] = {
        {"uninitialized inputs ignore frames", uninitializedInputsIgnoreFrames},
        {"default limits require reviewed wiring", defaultLimitsRequireReviewedWiring},
        {"startup pair requires a new confirming frame", startupPairRequiresNewConfirmingFrame},
        {"raw OPEN assertion precedes debounce confirmation", openAssertionIsImmediateBeforeDebounce},
        {"raw CLOSED assertion precedes debounce confirmation", closedAssertionIsImmediateBeforeDebounce},
        {"release requires whole-pair debounce", releaseRequiresWholePairDebounce},
        {"either contact bounce restarts pair timer", eitherContactBounceRestartsPairTimer},
        {"contradiction is immediate before confirmation", contradictionIsPublishedImmediately},
        {"contact polarities are independently configurable", polarityIsConfigurablePerContact},
        {"unavailable limits discard endpoint and history", unavailableLimitsDiscardEndpointAndHistory},
        {"invalid limits cannot masquerade as Neither", invalidLimitsDoNotMasqueradeAsNeither},
        {"limit freshness expires at the exact boundary", limitsExpireAtExactFreshnessBoundary},
        {"matching frame after a long gap restarts debounce", arrivingFrameAfterLongGapRestartsDebounce},
        {"limit debounce and freshness cross millis rollover", limitDebounceAndFreshnessCrossRollover},
        {"observed stale limits cannot revive after full wrap", observedStaleLimitsCannotReviveAfterFullWrap},
        {"zero debounce accepts the first reviewed frame", zeroDebounceAcceptsFirstReviewedFrame},
        {"invalid limit configuration resets qualification", invalidLimitConfigurationResetsQualification},
        {"maximum bounded limit durations are accepted", maximumBoundedLimitDurationsAreAccepted},
        {"default light configuration accepts genuine zero lux", lightDefaultsAndZeroLuxAreValid},
        {"light upper bound is inclusive", lightUpperBoundIsInclusive},
        {"NaN infinity and negative lux never become darkness", nonfiniteAndNegativeLuxCannotBecomeDarkness},
        {"unavailable light discards its last valid reading", unavailableLightDiscardsLastValidReading},
        {"explicitly invalid light discards its last reading", explicitlyInvalidLightDiscardsLastValidReading},
        {"light recovers only from a new valid frame", lightRecoversOnlyFromNewValidFrame},
        {"light freshness expires at the exact boundary", lightExpiresAtExactFreshnessBoundary},
        {"light freshness crosses millis rollover", lightFreshnessCrossesRollover},
        {"observed stale light cannot revive after full wrap", observedStaleLightCannotReviveAfterFullWrap},
        {"invalid light durations reset qualification", invalidLightDurationsResetQualification},
        {"nonfinite or nonpositive light maximum is rejected", invalidLightMaximumIsRejected},
        {"maximum bounded light durations are accepted", maximumBoundedLightDurationsAreAccepted},
        {"valid reinitialization drops prior evidence", validReinitializationDropsPriorEvidence},
        {"limit and light qualification remain independent", limitAndLightQualificationAreIndependent},
        {"BH1750 zero and default-MTreg scaling decode", bh1750ZeroAndDefaultScaleDecode},
        {"BH1750 saturation rejection preserves prior value", bh1750FullScalePolicyDoesNotOverwriteValue},
    };

    unsigned passed = 0;
    unsigned failed = 0;
    for (const TestCase& test : cases) {
        const bool ok = test.run();
        std::printf("%s: %s\n", ok ? "PASS" : "FAIL", test.name);
        if (ok) ++passed;
        else ++failed;
    }
    std::printf("M6 input tests: %u passed, %u failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
