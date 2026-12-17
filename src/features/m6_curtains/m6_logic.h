#pragma once

#include "m6_types.h"
#include "../../hardware/resource_arbiter.h"

namespace m6 {
enum class Mode { Manual, Automatic };
enum class State { UnknownPosition, Open, Closed, Opening, Closing, Stopped, Homing, Fault };
enum class Source { None, Manual, Light, Schedule, Homing };
enum class Fault { None, InvalidLimits, ContradictoryLimits, LimitsLost, DriverLost,
                   MotionTimeout, HomingTimeout, StepBudgetExceeded, UnexpectedLimit };
enum class BlockReason { None, Uninitialized, InvalidConfiguration, InvalidCommand,
    WrongMode, FaultLatched, LimitsUnavailable, LimitsUnsettled, DriverUnavailable,
    DirectionUnverified, HomingDirectionUnconfigured, HomeRequired, RequiresSettling,
    Cooldown, StopHold, LightUnavailable, ClockUnverified, InvalidSchedule,
    StaleSchedule, DuplicateSchedule, ResourceBusy };
enum class Result { Accepted, AlreadyAtTarget, RequiresSettling, Rejected };

struct Config {
    std::uint32_t motionTimeoutMs;
    std::uint32_t homingTimeoutMs;
    std::uint32_t reversalSettlingMs;
    std::uint32_t autoStableMs;
    std::uint32_t minMoveCooldownMs;
    std::uint32_t scheduleMaxAgeMs;
    std::uint32_t stepIntervalMs;
    std::uint32_t maxSteps;
    std::uint32_t limitFreshnessMs;
    std::uint32_t lightFreshnessMs;
    float closeDarkLux;
    float openBrightLux;
    float maxLux;
    bool brightOpens;
    bool directionVerified;
    Direction homingDirection;
};
Config defaultConfig();

enum class Command { Open, Close, Stop, Home };
struct ScheduleEvent {
    Command action;
    std::uint32_t sequence;
    std::uint32_t ageMs;
};

struct Status {
    bool initialized;
    Mode mode;
    State state;
    Endpoint position;
    MotorRequest motor;
    Source source;
    Fault fault;
    BlockReason blockReason;
    BlockReason lastReject;
    bool stopHold;
    bool driverAvailable;
    bool clockVerified;
    std::uint32_t lastScheduleSequence;
    LimitSnapshot limits;
    LightSnapshot light;
};

class CurtainLogic {
public:
    CurtainLogic();
    bool begin(std::uint32_t nowMs, Config config);
    bool bindMovementPermission(hardware::MovementPermission* port) {
        if (moving() || !port) return false;
        permission_=port; return true;
    }
    void ingestLimits(std::uint32_t nowMs, LimitSnapshot limits);
    void ingestLight(std::uint32_t nowMs, LightSnapshot light);
    void ingestLight(std::uint32_t nowMs,std::uint32_t acquiredAt,LightSnapshot light);
    void tick(std::uint32_t nowMs);
    void setDriverAvailable(std::uint32_t nowMs, bool available);
    Result command(std::uint32_t nowMs, Command command);
    Result setMode(std::uint32_t nowMs, Mode mode);
    Result clearFault(std::uint32_t nowMs);
    // Safe runtime automatic preferences only; never resets faults, position,
    // driver/direction verification, motion deadlines or the sequence ledger.
    bool setAutomaticConfig(std::uint32_t nowMs, float darkLux, float brightLux,
                            std::uint32_t stableMs, std::uint32_t cooldownMs);
    void setClockVerified(std::uint32_t nowMs, bool verified);
    Result submitSchedule(std::uint32_t nowMs, ScheduleEvent event);
    void reportStepBudgetExceeded(std::uint32_t nowMs);
    const Status& status() const;
    const Config& config() const;

private:
    bool moving() const;
    void stop(std::uint32_t nowMs, bool hold);
    void latchFault(std::uint32_t nowMs, Fault fault);
    void evaluateSafety(std::uint32_t nowMs);
    void updateEndpoint();
    void resetDwell();
    void serviceAutomatic(std::uint32_t nowMs);
    Result reject(BlockReason reason);
    Result requestMovement(std::uint32_t nowMs, Direction direction, Source source, bool home);

    hardware::MovementPermission* permission_=nullptr;
    Config config_;
    Status status_;
    bool haveLimits_;
    bool haveLight_;
    bool haveStopped_;
    bool haveMoved_;
    bool awaitingEndpoint_;
    bool dwellActive_;
    bool dwellMature_;
    bool settlingComplete_;
    bool cooldownComplete_;
    bool departedSource_;
    Direction endpointTarget_;
    Direction dwellDirection_;
    std::uint32_t limitsAtMs_;
    std::uint32_t lightAtMs_;
    std::uint32_t startedMs_;
    std::uint32_t stoppedMs_;
    std::uint32_t dwellStartedMs_;
};
// Acquisition boundary used by the Arduino owner and native integration tests.
// Cached valid snapshots must not acquire a new timestamp on every loop.
void publishLimits(CurtainLogic& controller, std::uint32_t nowMs,
                   LimitSnapshot sample, bool newAcquisition);
void publishLight(CurtainLogic& controller, std::uint32_t nowMs,
                  LightSnapshot sample, bool newAcquisition);
}  // namespace m6
