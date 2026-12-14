#pragma once

#include <cstdint>

namespace m2 {

enum class Mode { Manual, Automatic };
enum class LightPolarity { DarkWhenHigher, DarkWhenLower };
enum class AmbientLight { Unknown, Bright, Dark };

struct Config {
    std::uint32_t inactivityTimeoutMs;
    std::uint32_t pirWarmupMs;
    std::uint32_t sensorPollIntervalMs;
    std::uint32_t sensorFreshnessMs;
    int darkThreshold;
    int hysteresis;
    LightPolarity polarity;
    bool calibrationConfirmed;
};

Config defaultConfig();

// Signed boundary values allow rejection before narrowing dashboard input.
struct LightingRequest {
    int relay1On;
    int relay2On;
    int stripOn;
    int red;
    int green;
    int blue;
    int brightness;
};

// These are logical requests, never feedback proving physical output state.
struct LightingState {
    bool relay1On;
    bool relay2On;
    bool stripOn;
    std::uint8_t red;
    std::uint8_t green;
    std::uint8_t blue;
    std::uint8_t brightness;
};

struct SensorFrame {
    bool pirAvailable;
    bool pirHigh;
    bool ldrAvailable;
    int rawLight;
};

struct CoreStatus {
    bool initialized;
    Mode mode;
    LightingState requestedManual;
    LightingState automaticScene;
    LightingState computed;
    bool sensorFresh;
    bool pirAvailable;
    bool pirWarming;
    bool pirValid;
    bool motionHigh;
    bool motionHeld;
    bool ldrAvailable;
    bool ldrValid;
    int rawLight;
    AmbientLight ambientLight;
    bool clockVerified;
    bool scheduleActive;
    bool scheduleSuspended;
};

class LightingLogic {
public:
    LightingLogic();
    bool begin(std::uint32_t nowMs, Config config);
    void ingestSensors(std::uint32_t nowMs, SensorFrame frame);
    void tick(std::uint32_t nowMs);

    bool setMode(Mode mode);
    bool setManual(LightingRequest request);
    bool setMaster(int on);
    bool setRelay(int channel, int on);  // Channels 0 and 1; on is 0 or 1.
    bool setStrip(int on);
    bool setColor(int red, int green, int blue);
    bool setBrightness(int brightness);
    // Atomically resets sensor history/warm-up; manual requests are preserved.
    bool setAutomaticConfig(std::uint32_t nowMs, Config config);

    void setClockVerified(bool verified);
    // Accepted only in Automatic with trusted civil time; sensors still govern.
    bool submitSchedule(LightingRequest request);

    const CoreStatus& status() const;
    const Config& config() const;

private:
    void clearMotion();
    void resetSensors(std::uint32_t nowMs);
    void evaluate(std::uint32_t nowMs);

    Config config_;
    CoreStatus status_;
    bool haveFrame_;
    bool haveMotion_;
    bool rawPirHigh_;
    bool warmupComplete_;
    bool frameAfterWarmup_;
    std::uint32_t warmupStartedMs_;
    std::uint32_t lastFrameMs_;
    std::uint32_t lastHighMs_;
    std::uint32_t lastNowMs_;
};

}  // namespace m2
