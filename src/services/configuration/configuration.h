#pragma once
#include <cstddef>
#include <cstdint>
#include "../../features/m2_lighting/m2_logic.h"

namespace services {
constexpr std::size_t kMaxSchedules = 16;
constexpr std::uint32_t kConfigurationSchema = 1;
enum class Target { Lighting, Curtains };
enum class ScheduledAction { Scene, Open, Close };
struct Schedule {
    std::uint32_t id;
    bool enabled;
    Target target;
    ScheduledAction action;
    int hour;
    int minute;
    unsigned weekdays;  // Monday bit0 .. Sunday bit6.
    m2::LightingState scene;
    std::uint32_t updatedRevision;
    std::uint32_t lastClaimDate;  // Durable high-water date, never physical feedback.
};
struct Configuration {
    std::uint32_t schema;
    std::uint32_t revision;
    std::uint32_t nextScheduleId;
    std::uint32_t nextEventSequence;
    std::uint32_t hallwayTimeoutMs;
    m2::Config lighting;
    m2::LightingState lightingPreference;  // On flags MUST be false on storage/load.
    bool lightingAutomaticPreference;
    bool curtainsAutomaticPreference;
    unsigned closeDarkLux;
    unsigned openBrightLux;
    std::uint32_t stableMs;
    std::uint32_t cooldownMs;
    std::size_t count;
    Schedule schedules[kMaxSchedules];
};
Configuration defaultConfiguration();
bool validSchedule(const Schedule&);
bool validClaimDate(std::uint32_t date);
bool validConfiguration(const Configuration&);
bool collision(const Schedule&, const Schedule&);
enum class ChangeResult { Ok, Invalid, NotFound, Conflict, Full, Exhausted };
// Operate on a CANDIDATE. Owner installs only after durable commit acknowledgement.
ChangeResult createSchedule(Configuration&, Schedule requested, std::uint32_t expectedRevision, std::uint32_t& id);
ChangeResult updateSchedule(Configuration&, Schedule requested, std::uint32_t expectedRevision);
ChangeResult deleteSchedule(Configuration&, std::uint32_t id, std::uint32_t expectedRevision);
ChangeResult enableSchedule(Configuration&, std::uint32_t id, bool enabled, std::uint32_t expectedRevision);
}  // namespace services
