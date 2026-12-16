#include "configuration.h"

namespace {
bool lightingValid(const m2::Config& c) {
    return c.inactivityTimeoutMs>=1 && c.inactivityTimeoutMs<=3600000 && c.pirWarmupMs==60000 &&
        c.sensorPollIntervalMs==100 && c.sensorFreshnessMs==1000 &&
        c.darkThreshold>=0 && c.darkThreshold<=4095 && c.hysteresis>0 && c.hysteresis<=4095 &&
        c.darkThreshold-c.hysteresis>=0 && c.darkThreshold+c.hysteresis<=4095 &&
        (c.polarity==m2::LightPolarity::DarkWhenHigher || c.polarity==m2::LightPolarity::DarkWhenLower);
}
bool changeAllowed(const services::Configuration& c, std::uint32_t expected) {
    return services::validConfiguration(c) && c.revision==expected && c.revision<0xffffffffU;
}
}
namespace services {
Configuration defaultConfiguration() {
    Configuration c={};
    c.schema=kConfigurationSchema; c.revision=1; c.nextScheduleId=1; c.nextEventSequence=1;
    c.hallwayTimeoutMs=10000; c.lighting=m2::defaultConfig();
    c.lightingPreference={false,false,false,255,255,255,64};
    c.closeDarkLux=100; c.openBrightLux=500; c.stableMs=2000; c.cooldownMs=5000;
    return c;
}
bool validClaimDate(std::uint32_t date) {
    if (date<20240101 || date>20371231) return false;
    const unsigned year=date/10000, month=(date/100)%100, day=date%100;
    static const unsigned days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    if (month<1 || month>12 || day<1) return false;
    const bool leap=year%4==0 && (year%100!=0 || year%400==0);
    return day<=days[month-1]+((month==2 && leap)?1U:0U);
}
bool validSchedule(const Schedule& s) {
    return s.id>0 && s.id<0xffffffffU && s.hour>=0 && s.hour<24 && s.minute>=0 && s.minute<60 &&
        s.weekdays>0 && s.weekdays<=127 && s.updatedRevision>0 &&
        (s.lastClaimDate==0 || validClaimDate(s.lastClaimDate)) &&
        ((s.target==Target::Lighting && s.action==ScheduledAction::Scene) ||
         (s.target==Target::Curtains && (s.action==ScheduledAction::Open || s.action==ScheduledAction::Close)));
}
bool collision(const Schedule& a, const Schedule& b) {
    return a.enabled && b.enabled && a.target==b.target && a.hour==b.hour && a.minute==b.minute && (a.weekdays&b.weekdays)!=0;
}
bool validConfiguration(const Configuration& c) {
    if (c.schema!=kConfigurationSchema || !c.revision || !c.nextScheduleId || !c.nextEventSequence ||
        c.hallwayTimeoutMs<1 || c.hallwayTimeoutMs>3600000 || !lightingValid(c.lighting) ||
        c.lightingPreference.relay1On || c.lightingPreference.relay2On || c.lightingPreference.stripOn ||
        c.closeDarkLux>=c.openBrightLux || c.openBrightLux>54612 || c.stableMs<1 || c.stableMs>600000 ||
        c.cooldownMs<5000 || c.cooldownMs>60000 || c.count>kMaxSchedules) return false;
    for (std::size_t i=0;i<c.count;++i) {
        const auto& s=c.schedules[i];
        if (!validSchedule(s) || s.id>=c.nextScheduleId || s.updatedRevision>c.revision) return false;
        for (std::size_t j=0;j<i;++j)
            if (s.id==c.schedules[j].id || collision(s,c.schedules[j])) return false;
    }
    return true;
}
ChangeResult createSchedule(Configuration& c, Schedule requested, std::uint32_t expected, std::uint32_t& id) {
    id=0;
    if (c.revision!=expected) return ChangeResult::Conflict;
    if (!changeAllowed(c,expected) || requested.id!=0 || requested.lastClaimDate!=0) return ChangeResult::Invalid;
    if (c.count==kMaxSchedules) return ChangeResult::Full;
    if (c.nextScheduleId==0xffffffffU) return ChangeResult::Exhausted;
    requested.id=c.nextScheduleId; requested.updatedRevision=c.revision+1;
    if (!validSchedule(requested)) return ChangeResult::Invalid;
    for (std::size_t i=0;i<c.count;++i) if (collision(requested,c.schedules[i])) return ChangeResult::Conflict;
    c.schedules[c.count++]=requested; ++c.nextScheduleId; ++c.revision; id=requested.id;
    return ChangeResult::Ok;
}
ChangeResult updateSchedule(Configuration& c, Schedule requested, std::uint32_t expected) {
    if (c.revision!=expected) return ChangeResult::Conflict;
    if (!changeAllowed(c,expected)) return ChangeResult::Invalid;
    for (std::size_t i=0;i<c.count;++i) if (c.schedules[i].id==requested.id) {
        requested.lastClaimDate=c.schedules[i].lastClaimDate; requested.updatedRevision=c.revision+1;
        if (!validSchedule(requested)) return ChangeResult::Invalid;
        for (std::size_t j=0;j<c.count;++j) if (j!=i && collision(requested,c.schedules[j])) return ChangeResult::Conflict;
        c.schedules[i]=requested; ++c.revision; return ChangeResult::Ok;
    }
    return ChangeResult::NotFound;
}
ChangeResult deleteSchedule(Configuration& c, std::uint32_t id, std::uint32_t expected) {
    if (c.revision!=expected) return ChangeResult::Conflict;
    if (!changeAllowed(c,expected)) return ChangeResult::Invalid;
    for (std::size_t i=0;i<c.count;++i) if (c.schedules[i].id==id) {
        for (std::size_t j=i+1;j<c.count;++j) c.schedules[j-1]=c.schedules[j];
        c.schedules[--c.count]={}; ++c.revision; return ChangeResult::Ok;
    }
    return ChangeResult::NotFound;
}
ChangeResult enableSchedule(Configuration& c, std::uint32_t id, bool enabled, std::uint32_t expected) {
    if (c.revision!=expected) return ChangeResult::Conflict;
    for (std::size_t i=0;i<c.count;++i) if (c.schedules[i].id==id) {
        Schedule s=c.schedules[i]; s.enabled=enabled; return updateSchedule(c,s,expected);
    }
    return ChangeResult::NotFound;
}
}  // namespace services
