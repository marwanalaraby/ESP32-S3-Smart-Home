#pragma once
#include <cstdint>

namespace services {
// Match the pinned embedded 32-bit time_t range; reject implausible SNTP values.
constexpr std::int64_t kFirstUtc = 1704067200LL;  // 2024-01-01
constexpr std::int64_t kLastUtc = 2145916800LL;   // 2038-01-01, exclusive
struct LocalTime {
    int year, month, day, hour, minute, second, weekday;  // Monday=0
    std::uint32_t dateKey() const;
};
class BerlinCalendar {
public:
    bool begin();
    bool local(std::int64_t utc, LocalTime& out) const;
    // Earliest real occurrence; nonexistent times fail round-trip validation.
    bool occurrence(const LocalTime& date, int hour, int minute, std::int64_t& utc) const;
    bool next(std::int64_t after, int hour, int minute, unsigned weekdays, std::int64_t& utc) const;
private:
    bool initialized_ = false;
};
struct ClockStatus {
    bool trusted;
    bool connected;
    std::int64_t utc;
    std::int64_t lastSyncUtc;
    std::uint32_t generation;
    const char* reason;
};
class TrustedClock {
public:
    void begin();
    void network(bool connected, std::uint32_t revision);
    bool synchronize(std::uint64_t monotonicMs, std::int64_t utc, std::uint32_t revision, unsigned fractionalMs=0);
    ClockStatus read(std::uint64_t monotonicMs);
    static constexpr std::uint64_t kTrustMs = 30ULL*60*1000;
private:
    ClockStatus status_ = {false, false, 0, 0, 0, "not_synchronized"};
    std::uint64_t synchronizedMs_ = 0;
    std::int64_t synchronizedUtc_ = 0;
    unsigned fractionalMs_ = 0;
    std::uint32_t revision_ = 0;
};
}  // namespace services
