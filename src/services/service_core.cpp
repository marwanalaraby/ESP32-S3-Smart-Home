#include "service_core.h"

namespace services {
namespace {
bool sameScene(const m2::LightingState& a,const m2::LightingState& b) {
    return a.relay1On==b.relay1On && a.relay2On==b.relay2On && a.stripOn==b.stripOn &&
        a.red==b.red && a.green==b.green && a.blue==b.blue && a.brightness==b.brightness;
}
bool sameEditable(const Configuration& a,const Configuration& b) {
    if (a.hallwayTimeoutMs!=b.hallwayTimeoutMs || a.lighting.inactivityTimeoutMs!=b.lighting.inactivityTimeoutMs ||
        a.lighting.darkThreshold!=b.lighting.darkThreshold || a.lighting.hysteresis!=b.lighting.hysteresis ||
        a.lighting.polarity!=b.lighting.polarity || a.lighting.calibrationConfirmed!=b.lighting.calibrationConfirmed ||
        !sameScene(a.lightingPreference,b.lightingPreference) || a.lightingAutomaticPreference!=b.lightingAutomaticPreference ||
        a.curtainsAutomaticPreference!=b.curtainsAutomaticPreference || a.closeDarkLux!=b.closeDarkLux ||
        a.openBrightLux!=b.openBrightLux || a.stableMs!=b.stableMs || a.cooldownMs!=b.cooldownMs ||
        a.count!=b.count || a.nextScheduleId!=b.nextScheduleId) return false;
    for (std::size_t i=0;i<a.count;++i) {
        const auto& x=a.schedules[i]; const auto& y=b.schedules[i];
        if (x.id!=y.id || x.enabled!=y.enabled || x.target!=y.target || x.action!=y.action ||
            x.hour!=y.hour || x.minute!=y.minute || x.weekdays!=y.weekdays || !sameScene(x.scene,y.scene)) return false;
    }
    return true;
}
}
bool ServiceCore::begin() {
    clock_.begin(); scheduler_.reset(); return calendar_.begin();
}
void ServiceCore::loaded(const Configuration& c,LoadResult result) {
    configuration_=(result==LoadResult::Loaded && validConfiguration(c))?c:defaultConfiguration();
    writable_=result==LoadResult::Loaded || result==LoadResult::Empty;
    storageState_=result==LoadResult::Loaded?"ready":result==LoadResult::Empty?"empty":
        result==LoadResult::Unsupported?"unsupported_schema":result==LoadResult::ReadFailed?"read_failed":"corrupt";
    ready_=true; applyMask_=7;
}
void ServiceCore::recordOperation(std::uint32_t id,std::uint32_t epoch,const char* result,const char* reason) {
    if (operationCount_==8) { for (std::size_t i=1;i<8;++i) operations_[i-1]=operations_[i]; --operationCount_; }
    operations_[operationCount_++]={id,epoch,result,reason,configuration_.revision};
}
void ServiceCore::recordScheduled(std::uint32_t id,const char* target,const char* result,const char* reason) {
    if (scheduledCount_==8) { for (std::size_t i=1;i<8;++i) scheduled_[i-1]=scheduled_[i]; --scheduledCount_; }
    scheduled_[scheduledCount_++]={id,target,result,reason};
}
bool ServiceCore::request(const Mutation& mutation,std::uint32_t id,std::uint32_t epoch,std::uint64_t) {
    if (!ready_ || !writable_ || jobPending_ || !id || nextToken_==0xffffffffU) {
        recordOperation(id,epoch,"rejected",jobPending_?"storage_busy":"storage_unavailable"); return false;
    }
    Configuration staged={}; std::uint32_t scheduleId=0;
    const auto result=stageMutation(configuration_,mutation,staged,scheduleId);
    if (result!=ChangeResult::Ok) {
        recordOperation(id,epoch,"rejected",result==ChangeResult::Conflict?"revision_or_recurrence_conflict":
            result==ChangeResult::Full?"schedule_capacity":result==ChangeResult::NotFound?"schedule_not_found":"invalid_configuration");
        return false;
    }
    if (sameEditable(configuration_,staged)) {
        recordOperation(id,epoch,"unchanged","no_flash_write_needed"); return true;
    }
    job_={++nextToken_,SavePurpose::Settings,staged}; jobPending_=true; jobTaken_=false;
    pendingId_=id; pendingEpoch_=epoch; pendingKind_=mutation.kind;
    return true;
}
void ServiceCore::poll(std::uint64_t nowMs) {
    const auto clock=clock_.read(nowMs);
    if (!ready_ || !writable_ || jobPending_ || deliveryCount_ || nextToken_==0xffffffffU) return;
    claimingCount_=scheduler_.due(configuration_,clock,nowMs,calendar_,claiming_,kMaxSchedules);
    if (!claimingCount_) return;
    if (haveWritten_ && (nowMs<lastWriteMs_ || nowMs-lastWriteMs_<2000)) {
        for (std::size_t i=0;i<claimingCount_;++i) recordScheduled(claiming_[i].scheduleId,"unknown","skipped","storage_cooldown");
        claimingCount_=0; return;
    }
    auto candidate=configuration_;
    if (!claim(candidate,claiming_,claimingCount_)) { claimingCount_=0; return; }
    job_={++nextToken_,SavePurpose::OccurrenceClaim,candidate}; jobPending_=true; jobTaken_=false;
    cancelClaimCurtains_=false;
}
bool ServiceCore::takeSave(SaveJob& out,std::uint64_t nowMs) {
    if (!jobPending_ || jobTaken_ || (haveWritten_ && (nowMs<lastWriteMs_ || nowMs-lastWriteMs_<2000))) return false;
    out=job_; jobTaken_=true; return true;
}
void ServiceCore::saved(std::uint32_t token,bool success,std::uint64_t nowMs) {
    if (!jobPending_ || !jobTaken_ || token!=job_.token) return;
    haveWritten_=true; lastWriteMs_=nowMs;
    if (success) {
        configuration_=job_.configuration; storageState_="ready";
        if (job_.purpose==SavePurpose::Settings) {
            scheduler_.reset();  // Edits never execute an already-current occurrence.
            applyMask_|=pendingKind_==MutationKind::Hallway?1U:pendingKind_==MutationKind::Lighting?2U:pendingKind_==MutationKind::Curtains?4U:0U;
            recordOperation(pendingId_,pendingEpoch_,"storage_committed","settings_saved");
        } else {
            deliveryCount_=0;
            for (std::size_t i=0;i<claimingCount_;++i) {
                bool curtain=false;
                for (std::size_t j=0;j<configuration_.count;++j)
                    if (configuration_.schedules[j].id==claiming_[i].scheduleId) curtain=configuration_.schedules[j].target==Target::Curtains;
                if (curtain && cancelClaimCurtains_) recordScheduled(claiming_[i].scheduleId,"m6","cancelled","stop_priority");
                else {
                    delivery_[deliveryCount_]=claiming_[i];
                    deliverySequence_[deliveryCount_]=configuration_.nextEventSequence-static_cast<std::uint32_t>(claimingCount_)+static_cast<std::uint32_t>(i);
                    ++deliveryCount_;
                }
            }
        }
    } else {
        storageState_="write_failed"; writable_=false;
        if (job_.purpose==SavePurpose::Settings) recordOperation(pendingId_,pendingEpoch_,"storage_failed","write_or_readback_failed");
        else for (std::size_t i=0;i<claimingCount_;++i) recordScheduled(claiming_[i].scheduleId,"unknown","skipped","claim_not_committed");
    }
    jobPending_=false; jobTaken_=false; claimingCount_=0;
}
void ServiceCore::cancelCurtains() {
    cancelClaimCurtains_=true;
    std::size_t keep=0;
    for (std::size_t i=0;i<deliveryCount_;++i) {
        bool curtain=false;
        for (std::size_t j=0;j<configuration_.count;++j)
            if (configuration_.schedules[j].id==delivery_[i].scheduleId) curtain=configuration_.schedules[j].target==Target::Curtains;
        if (curtain) recordScheduled(delivery_[i].scheduleId,"m6","cancelled","stop_priority");
        else { delivery_[keep]=delivery_[i]; deliverySequence_[keep]=deliverySequence_[i]; ++keep; }
    }
    deliveryCount_=keep;
}
}  // namespace services
