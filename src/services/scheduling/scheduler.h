#pragma once
#include "../configuration/configuration.h"
#include "../time/civil_time.h"

namespace services {
struct Occurrence {
    std::uint32_t scheduleId;
    std::uint32_t configurationRevision;
    std::uint32_t clockGeneration;
    std::uint32_t localDate;
    std::int64_t utc;
    std::uint64_t observedMs;
};
// Discovers intent only. The owner must durably claim before controller dispatch.
class Scheduler {
public:
    void reset();
    std::size_t due(const Configuration&, const ClockStatus&, std::uint64_t nowMs,
                    const BerlinCalendar&, Occurrence* output, std::size_t capacity);
    static constexpr std::int64_t kWindowSeconds = 2;
private:
    bool armed_ = false;
    std::uint32_t generation_ = 0;
    std::int64_t lastMinute_ = 0;
};
// Batch durable claim, without touching live configuration on validation failure.
bool claim(Configuration& candidate, const Occurrence* occurrences, std::size_t count);
bool dispatchEligible(const Occurrence&, const Configuration&, const ClockStatus&, std::uint64_t nowMs);
}  // namespace services
