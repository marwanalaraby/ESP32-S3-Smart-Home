#include "scheduler.h"

namespace services {
void Scheduler::reset() { *this=Scheduler(); }
std::size_t Scheduler::due(const Configuration& c, const ClockStatus& clock, std::uint64_t nowMs,
                          const BerlinCalendar& calendar, Occurrence* output, std::size_t capacity) {
    if (!clock.trusted || !validConfiguration(c)) { armed_=false; return 0; }
    const auto minute=clock.utc/60;
    if (!armed_ || generation_!=clock.generation) {
        armed_=true; generation_=clock.generation; lastMinute_=minute;
        return 0;  // Startup/restore/correction never catches up the current minute.
    }
    if (minute<=lastMinute_) return 0;
    const bool consecutive=minute==lastMinute_+1;
    lastMinute_=minute;  // Consume even missed windows; no deferred replay.
    if (!consecutive || clock.utc%60>=kWindowSeconds || !output || !capacity) return 0;
    LocalTime local={};
    if (!calendar.local(clock.utc,local)) return 0;
    std::size_t found=0;
    for (std::size_t i=0;i<c.count && found<capacity;++i) {
        const auto& s=c.schedules[i]; std::int64_t instant=0;
        if (s.enabled && s.hour==local.hour && s.minute==local.minute &&
            (s.weekdays&(1U<<local.weekday)) && s.lastClaimDate<local.dateKey() &&
            calendar.occurrence(local,s.hour,s.minute,instant) && instant==minute*60) {
            output[found++]={s.id,c.revision,clock.generation,local.dateKey(),instant,nowMs};
        }
    }
    return found;
}
bool claim(Configuration& c, const Occurrence* events, std::size_t count) {
    if (!events || !count || count>kMaxSchedules || !validConfiguration(c) ||
        c.nextEventSequence>0xffffffffU-static_cast<std::uint32_t>(count)) return false;
    // Validate the entire batch before modifying any record.
    for (std::size_t i=0;i<count;++i) {
        bool matched=false;
        if (events[i].configurationRevision!=c.revision || !validClaimDate(events[i].localDate) ||
            !events[i].clockGeneration || events[i].utc<kFirstUtc || events[i].utc>=kLastUtc || events[i].utc%60!=0) return false;
        for (std::size_t j=0;j<i;++j) if (events[i].scheduleId==events[j].scheduleId) return false;
        for (std::size_t j=0;j<c.count;++j) if (c.schedules[j].id==events[i].scheduleId) {
            matched=c.schedules[j].enabled && c.schedules[j].lastClaimDate<events[i].localDate;
        }
        if (!matched) return false;
    }
    for (std::size_t i=0;i<count;++i)
        for (std::size_t j=0;j<c.count;++j)
            if (c.schedules[j].id==events[i].scheduleId) c.schedules[j].lastClaimDate=events[i].localDate;
    c.nextEventSequence+=static_cast<std::uint32_t>(count);
    return true;
}
bool dispatchEligible(const Occurrence& event, const Configuration& c, const ClockStatus& clock, std::uint64_t nowMs) {
    if (!clock.trusted || event.clockGeneration!=clock.generation || event.configurationRevision!=c.revision ||
        nowMs<event.observedMs || nowMs-event.observedMs>=2000 || clock.utc<event.utc || clock.utc-event.utc>=2) return false;
    for (std::size_t i=0;i<c.count;++i)
        if (c.schedules[i].id==event.scheduleId)
            return c.schedules[i].enabled && c.schedules[i].lastClaimDate==event.localDate;
    return false;
}
}  // namespace services
