#pragma once
#include "configuration/journal.h"
#include "configuration/mutations.h"
#include "scheduling/scheduler.h"

namespace services {
enum class SavePurpose { Settings, OccurrenceClaim };
struct SaveJob { std::uint32_t token; SavePurpose purpose; Configuration configuration; };
struct OperationResult {
    std::uint32_t id;
    std::uint32_t epoch;
    const char* result;
    const char* reason;
    std::uint32_t revision;
};
struct ScheduledResult { std::uint32_t id; const char* target; const char* result; const char* reason; };

// Pure ownership/state machine. Storage execution and synchronized transport
// live in adapters; feature state is accessed only by the application's owner.
class ServiceCore {
public:
    bool begin();
    void loaded(const Configuration&, LoadResult);
    bool request(const Mutation&, std::uint32_t id, std::uint32_t epoch, std::uint64_t nowMs);
    void rejectRequest(std::uint32_t id,std::uint32_t epoch,const char* reason) {
        recordOperation(id,epoch,"rejected",reason);
    }
    void network(bool connected,std::uint32_t epoch) { clock_.network(connected,epoch); }
    bool synchronize(std::uint64_t ms,std::int64_t utc,std::uint32_t epoch,unsigned fractionalMs=0) { return clock_.synchronize(ms,utc,epoch,fractionalMs); }
    void poll(std::uint64_t nowMs);
    bool takeSave(SaveJob&,std::uint64_t nowMs);
    void retrySave() { jobTaken_=false; }
    void saved(std::uint32_t token,bool success,std::uint64_t nowMs);
    void cancelCurtains();
    ClockStatus time(std::uint64_t nowMs) { return clock_.read(nowMs); }
    const BerlinCalendar& calendar() const { return calendar_; }
    const Configuration& configuration() const { return configuration_; }
    const char* storageState() const { return storageState_; }
    bool ready() const { return ready_; }
    bool writable() const { return writable_; }
    bool pending() const { return jobPending_; }
    std::size_t operationCount() const { return operationCount_; }
    const OperationResult& operation(std::size_t i) const { return operations_[i]; }
    std::size_t scheduledCount() const { return scheduledCount_; }
    const ScheduledResult& scheduled(std::size_t i) const { return scheduled_[i]; }

    template<typename HallwayOwner>
    void apply(std::uint32_t nowMs,std::uint64_t monotonicMs,HallwayOwner& hallway,
               m2::LightingLogic& lighting,m6::CurtainLogic& curtains) {
        const auto clock=clock_.read(monotonicMs);
        lighting.setClockVerified(clock.trusted); curtains.setClockVerified(nowMs,clock.trusted);
        if (applyMask_&1U) hallway.setTimeoutMs(configuration_.hallwayTimeoutMs);
        if (applyMask_&2U) {
            const auto& a=lighting.config(); const auto& b=configuration_.lighting;
            if (a.inactivityTimeoutMs!=b.inactivityTimeoutMs || a.darkThreshold!=b.darkThreshold ||
                a.hysteresis!=b.hysteresis || a.polarity!=b.polarity || a.calibrationConfirmed!=b.calibrationConfirmed)
                lighting.setAutomaticConfig(nowMs,b);
            if (lighting.status().mode==m2::Mode::Manual) {
                const auto& p=configuration_.lightingPreference;
                lighting.setColor(p.red,p.green,p.blue); lighting.setBrightness(p.brightness);
            }
        }
        if (applyMask_&4U) curtains.setAutomaticConfig(nowMs,static_cast<float>(configuration_.closeDarkLux),
            static_cast<float>(configuration_.openBrightLux),configuration_.stableMs,configuration_.cooldownMs);
        applyMask_=0;
        for (std::size_t i=0;i<deliveryCount_;++i) {
            const auto& event=delivery_[i];
            if (!dispatchEligible(event,configuration_,clock,monotonicMs)) {
                recordScheduled(event.scheduleId,"unknown","expired","clock_configuration_or_deadline_changed"); continue;
            }
            for (std::size_t j=0;j<configuration_.count;++j) {
                const auto& s=configuration_.schedules[j]; if (s.id!=event.scheduleId) continue;
                if (s.target==Target::Lighting) {
                    const auto& v=s.scene;
                    const bool accepted=lighting.submitSchedule({v.relay1On?1:0,v.relay2On?1:0,v.stripOn?1:0,v.red,v.green,v.blue,v.brightness});
                    recordScheduled(s.id,"m2",accepted?"accepted":"rejected",accepted?"logical_scene_only":"controller_mode_or_clock");
                } else {
                    const auto seq=deliverySequence_[i];
                    const auto result=curtains.submitSchedule(nowMs,{s.action==ScheduledAction::Open?m6::Command::Open:m6::Command::Close,seq,
                        static_cast<std::uint32_t>(monotonicMs-event.observedMs)});
                    recordScheduled(s.id,"m6",result==m6::Result::Accepted?"accepted":result==m6::Result::AlreadyAtTarget?"already_at_target":"rejected",
                        result==m6::Result::Rejected?dashboard::curtainReason(curtains.status().lastReject):"logical_request_only");
                }
            }
        }
        deliveryCount_=0;
    }
private:
    void recordOperation(std::uint32_t id,std::uint32_t epoch,const char*,const char*);
    void recordScheduled(std::uint32_t id,const char*,const char*,const char*);
    Configuration configuration_=defaultConfiguration();
    SaveJob job_={};
    TrustedClock clock_;
    BerlinCalendar calendar_;
    Scheduler scheduler_;
    Occurrence claiming_[kMaxSchedules]={};
    Occurrence delivery_[kMaxSchedules]={};
    std::uint32_t deliverySequence_[kMaxSchedules]={};
    std::size_t claimingCount_=0,deliveryCount_=0;
    OperationResult operations_[8]={};
    ScheduledResult scheduled_[8]={};
    std::size_t operationCount_=0,scheduledCount_=0;
    std::uint32_t nextToken_=0,pendingId_=0,pendingEpoch_=0;
    MutationKind pendingKind_=MutationKind::Invalid;
    std::uint64_t lastWriteMs_=0;
    bool ready_=false,writable_=false,jobPending_=false,jobTaken_=false,haveWritten_=false;
    bool cancelClaimCurtains_=false;
    unsigned applyMask_=0;
    const char* storageState_="loading";
};
}  // namespace services
