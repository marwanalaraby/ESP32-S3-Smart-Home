#include "m2_logic.h"

namespace {
constexpr std::uint32_t kMaxDurationMs = 0x7fffffffU;

bool validDuration(std::uint32_t value) {
    return value > 0 && value <= kMaxDurationMs;
}

bool validConfig(const m2::Config& config) {
    return validDuration(config.inactivityTimeoutMs) &&
           config.pirWarmupMs <= kMaxDurationMs &&
           validDuration(config.sensorPollIntervalMs) &&
           validDuration(config.sensorFreshnessMs) &&
           config.sensorFreshnessMs >= config.sensorPollIntervalMs &&
           config.darkThreshold >= 0 && config.darkThreshold <= 4095 &&
           config.hysteresis > 0 && config.hysteresis <= 4095 &&
           config.darkThreshold - config.hysteresis >= 0 &&
           config.darkThreshold + config.hysteresis <= 4095 &&
           (config.polarity == m2::LightPolarity::DarkWhenHigher ||
            config.polarity == m2::LightPolarity::DarkWhenLower);
}

bool validByte(int value) {
    return value >= 0 && value <= 255;
}

bool validOn(int value) {
    return value == 0 || value == 1;
}

bool validRequest(const m2::LightingRequest& request) {
    return validOn(request.relay1On) && validOn(request.relay2On) &&
           validOn(request.stripOn) && validByte(request.red) &&
           validByte(request.green) && validByte(request.blue) &&
           validByte(request.brightness);
}

m2::LightingState defaultScene(bool on) {
    return {on, on, on, 255, 255, 255, 64};
}

m2::LightingState off(m2::LightingState state) {
    state.relay1On = false;
    state.relay2On = false;
    state.stripOn = false;
    return state;
}

m2::LightingState toState(const m2::LightingRequest& request) {
    return {request.relay1On != 0, request.relay2On != 0, request.stripOn != 0,
            static_cast<std::uint8_t>(request.red),
            static_cast<std::uint8_t>(request.green),
            static_cast<std::uint8_t>(request.blue),
            static_cast<std::uint8_t>(request.brightness)};
}

m2::LightingRequest toRequest(const m2::LightingState& state) {
    return {state.relay1On ? 1 : 0, state.relay2On ? 1 : 0, state.stripOn ? 1 : 0,
            state.red, state.green, state.blue, state.brightness};
}
}  // namespace

namespace m2 {

Config defaultConfig() {
    // Candidate ADC counts/polarity are not calibrated brightness or lux.
    return {10000, 60000, 100, 1000, 1800, 200,
            LightPolarity::DarkWhenHigher, false};
}

LightingLogic::LightingLogic()
    : config_(defaultConfig()), status_{}, haveFrame_(false), haveMotion_(false),
      rawPirHigh_(false), warmupComplete_(false), frameAfterWarmup_(false),
      warmupStartedMs_(0), lastFrameMs_(0), lastHighMs_(0),
      lastNowMs_(0) {
    status_.mode = Mode::Manual;
    status_.requestedManual = defaultScene(false);
    status_.automaticScene = defaultScene(true);
    status_.computed = defaultScene(false);
    status_.rawLight = -1;
    status_.ambientLight = AmbientLight::Unknown;
}

bool LightingLogic::begin(std::uint32_t nowMs, Config config) {
    // Reset even when a new configuration is invalid; never retain an ON state.
    *this = LightingLogic();
    lastNowMs_ = nowMs;
    if (!validConfig(config)) {
        return false;
    }
    config_ = config;
    status_.initialized = true;
    resetSensors(nowMs);
    evaluate(nowMs);
    return true;
}

void LightingLogic::clearMotion() {
    haveMotion_ = false;
    status_.motionHeld = false;
}

void LightingLogic::resetSensors(std::uint32_t nowMs) {
    haveFrame_ = false;
    rawPirHigh_ = false;
    warmupComplete_ = config_.pirWarmupMs == 0;
    frameAfterWarmup_ = false;
    warmupStartedMs_ = nowMs;
    lastFrameMs_ = nowMs;
    lastHighMs_ = nowMs;
    clearMotion();
    status_.sensorFresh = false;
    status_.pirAvailable = false;
    status_.pirWarming = config_.pirWarmupMs != 0;
    status_.pirValid = false;
    status_.motionHigh = false;
    status_.ldrAvailable = false;
    status_.ldrValid = false;
    status_.rawLight = -1;
    status_.ambientLight = AmbientLight::Unknown;
}

void LightingLogic::evaluate(std::uint32_t nowMs) {
    lastNowMs_ = nowMs;
    if (!status_.initialized) {
        status_.computed = off(status_.requestedManual);
        return;
    }

    // Equality is the expiry boundary. Regular polling is required; one whole
    // unobserved 32-bit cycle cannot be reconstructed from a millis() sample.
    if (haveFrame_ && static_cast<std::uint32_t>(nowMs - lastFrameMs_) >=
                          config_.sensorFreshnessMs) {
        // Once observed stale, this frame cannot become fresh on a later wrap.
        haveFrame_ = false;
        frameAfterWarmup_ = false;
    }
    status_.sensorFresh = haveFrame_;
    if (!warmupComplete_ &&
        static_cast<std::uint32_t>(nowMs - warmupStartedMs_) >= config_.pirWarmupMs) {
        warmupComplete_ = true;
    }
    status_.pirWarming = !warmupComplete_;
    // Do not replay a HIGH sampled before warm-up completed when tick advances.
    status_.pirValid = status_.sensorFresh && status_.pirAvailable &&
                       !status_.pirWarming && frameAfterWarmup_;
    status_.motionHigh = status_.pirValid && rawPirHigh_;
    status_.ldrValid = status_.sensorFresh && status_.ldrAvailable &&
                       status_.rawLight >= 0 && status_.rawLight <= 4095 &&
                       config_.calibrationConfirmed;

    if (!status_.ldrValid) {
        status_.ambientLight = AmbientLight::Unknown;
    } else {
        const int low = config_.darkThreshold - config_.hysteresis;
        const int high = config_.darkThreshold + config_.hysteresis;
        if (status_.rawLight >= high) {
            status_.ambientLight = config_.polarity == LightPolarity::DarkWhenHigher
                ? AmbientLight::Dark : AmbientLight::Bright;
        } else if (status_.rawLight <= low) {
            status_.ambientLight = config_.polarity == LightPolarity::DarkWhenHigher
                ? AmbientLight::Bright : AmbientLight::Dark;
        }
        // Inside the band keep an established classification, including Unknown.
    }

    if (!status_.pirValid || !status_.ldrValid ||
        status_.ambientLight != AmbientLight::Dark ||
        (haveMotion_ && !status_.motionHigh &&
                       static_cast<std::uint32_t>(nowMs - lastHighMs_) >=
                            config_.inactivityTimeoutMs)) {
        clearMotion();
    }
    status_.motionHeld = haveMotion_;

    if (status_.mode == Mode::Manual) {
        status_.computed = status_.requestedManual;
    } else {
        const bool schedulePermits = !status_.scheduleActive ||
            (status_.clockVerified && !status_.scheduleSuspended);
        status_.computed = status_.pirValid && status_.ldrValid &&
                           status_.ambientLight == AmbientLight::Dark &&
                           status_.motionHeld && schedulePermits
            ? status_.automaticScene : off(status_.automaticScene);
    }
}

void LightingLogic::ingestSensors(std::uint32_t nowMs, SensorFrame frame) {
    if (!status_.initialized) {
        return;
    }
    // Expire old evidence before replacing it, even if the caller missed ticks.
    evaluate(nowMs);
    haveFrame_ = true;
    lastFrameMs_ = nowMs;
    frameAfterWarmup_ = warmupComplete_;
    rawPirHigh_ = frame.pirHigh;
    status_.pirAvailable = frame.pirAvailable;
    status_.ldrAvailable = frame.ldrAvailable;
    status_.rawLight = frame.rawLight;
    evaluate(nowMs);
    if (status_.mode == Mode::Automatic && status_.pirValid &&
        status_.ldrValid && status_.ambientLight == AmbientLight::Dark &&
        status_.motionHigh) {
        // Only a new sensor sample refreshes activity; tick cannot re-use HIGH.
        haveMotion_ = true;
        lastHighMs_ = nowMs;
    }
    evaluate(nowMs);
}

void LightingLogic::tick(std::uint32_t nowMs) {
    evaluate(nowMs);
}

bool LightingLogic::setMode(Mode mode) {
    if (!status_.initialized || (mode != Mode::Manual && mode != Mode::Automatic)) {
        return false;
    }
    if (status_.mode == mode) {
        return true;
    }
    status_.mode = mode;
    status_.requestedManual = off(status_.requestedManual);
    status_.automaticScene = defaultScene(true);
    status_.computed = off(status_.requestedManual);
    status_.scheduleActive = false;
    status_.scheduleSuspended = false;
    // Preserve the physical warm-up epoch, but require a new frame in this mode.
    const std::uint32_t warmupEpoch = warmupStartedMs_;
    const bool warmupComplete = warmupComplete_;
    resetSensors(lastNowMs_);
    warmupStartedMs_ = warmupEpoch;
    warmupComplete_ = warmupComplete;
    evaluate(lastNowMs_);
    return true;
}

bool LightingLogic::setManual(LightingRequest request) {
    if (!status_.initialized || status_.mode != Mode::Manual || !validRequest(request)) {
        return false;
    }
    status_.requestedManual = toState(request);
    status_.computed = status_.requestedManual;
    return true;
}

bool LightingLogic::setMaster(int on) {
    LightingRequest request = toRequest(status_.requestedManual);
    request.relay1On = on;
    request.relay2On = on;
    request.stripOn = on;
    return setManual(request);
}

bool LightingLogic::setRelay(int channel, int on) {
    if ((channel != 0 && channel != 1) || !validOn(on)) {
        return false;
    }
    LightingRequest request = toRequest(status_.requestedManual);
    if (channel == 0) {
        request.relay1On = on;
    } else {
        request.relay2On = on;
    }
    return setManual(request);
}

bool LightingLogic::setStrip(int on) {
    LightingRequest request = toRequest(status_.requestedManual);
    request.stripOn = on;
    return setManual(request);
}

bool LightingLogic::setColor(int red, int green, int blue) {
    LightingRequest request = toRequest(status_.requestedManual);
    request.red = red;
    request.green = green;
    request.blue = blue;
    return setManual(request);
}

bool LightingLogic::setBrightness(int brightness) {
    LightingRequest request = toRequest(status_.requestedManual);
    request.brightness = brightness;
    return setManual(request);
}

bool LightingLogic::setAutomaticConfig(std::uint32_t nowMs, Config config) {
    if (!status_.initialized || !validConfig(config)) {
        return false;
    }
    config_ = config;
    resetSensors(nowMs);
    evaluate(nowMs);
    return true;
}

void LightingLogic::setClockVerified(bool verified) {
    if (!status_.initialized) {
        return;
    }
    status_.clockVerified = verified;
    if (!verified && status_.scheduleActive) {
        status_.scheduleSuspended = true;
    }
    evaluate(lastNowMs_);
}

bool LightingLogic::submitSchedule(LightingRequest request) {
    if (!status_.initialized || status_.mode != Mode::Automatic ||
        !status_.clockVerified || !validRequest(request)) {
        return false;
    }
    status_.automaticScene = toState(request);
    status_.scheduleActive = true;
    status_.scheduleSuspended = false;
    evaluate(lastNowMs_);
    return true;
}

const CoreStatus& LightingLogic::status() const {
    return status_;
}

const Config& LightingLogic::config() const {
    return config_;
}

}  // namespace m2
