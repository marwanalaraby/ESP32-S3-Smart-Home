#include "../src/hardware/storage_handoff.h"
#include "test_movement_permission.h"
#include "service_core.h"
#include "../src/features/e2_hallway/e2_logic.h"
#include <cstdio>
#include <string>

namespace {
unsigned passed=0,failed=0;
void check(bool value,const char* name) { std::printf("%s: %s\n",value?"PASS":"FAIL",name); if(value)++passed;else++failed; }
services::ServiceCore core;
services::SaveJob job;
e2::HallwayLogic hallway;
m2::LightingLogic lighting;
m6::CurtainLogic curtains;
void controllers() {
    hallway.begin(0,{10000,0}); lighting.begin(0,m2::defaultConfig()); curtains.begin(0,m6::defaultConfig());
}
}
int main() {
    using namespace services;
    check(core.begin(),"service owner initializes real calendar and invalid clock"); controllers();
    Mutation m={}; m.kind=MutationKind::Hallway; m.revision=1; m.timeoutMs=20000;
    check(!core.request(m,1,1,0) && !core.pending(),"settings unavailable until storage load resolves");
    core.loaded(defaultConfiguration(),LoadResult::Empty); core.apply(0,0,hallway,lighting,curtains);
    check(core.ready() && core.writable() && !core.time(0).trusted,"empty storage initializes safe ready preferences without trusted time");
    check(core.request(m,2,1,0) && hallway.timeoutMs()==10000 && core.configuration().revision==1,"accepted update does not apply settings before storage");
    check(!core.request(m,3,1,0),"only one storage transaction can be in flight");
    check(core.takeSave(job,0) && !core.takeSave(job,1),"save job transfers to storage owner at most once");
    core.saved(job.token+1,true,1);
    check(core.pending() && hallway.timeoutMs()==10000,"stale mismatched storage acknowledgement cannot apply changes");
    core.saved(job.token,true,2); core.apply(2,2,hallway,lighting,curtains);
    check(hallway.timeoutMs()==20000 && core.configuration().revision==2 && !core.pending(),"successful durable acknowledgement precedes safe controller apply");
    check(core.operation(core.operationCount()-1).result==std::string("storage_committed"),"API outcome distinguishes persistence from physical success");
    m.revision=2;
    check(core.request(m,4,1,3) && !core.pending() && core.operation(core.operationCount()-1).result==std::string("unchanged"),"unchanged settings avoid flash writes and revision churn");
    m.timeoutMs=30000;
    check(core.request(m,5,1,3) && !core.takeSave(job,2001) && core.takeSave(job,2002),"deliberate saves obey exact two-second frequency limit");
    core.saved(job.token,false,2003); core.apply(2003,2003,hallway,lighting,curtains);
    check(!core.writable() && hallway.timeoutMs()==20000 && core.configuration().revision==2,"failed write retains live settings and enters explicit recovery state");
    check(core.operation(core.operationCount()-1).result==std::string("storage_failed"),"storage error is visible rather than controller success");
    core.loaded(defaultConfiguration(),LoadResult::Corrupt);
    check(core.ready() && !core.writable() && !core.request(m,6,1,2004),"corrupt storage defaults remain read-only pending reviewed recovery");
    Configuration configured=defaultConfiguration();
    configured.hallwayTimeoutMs=25000; configured.lightingAutomaticPreference=true; configured.curtainsAutomaticPreference=true;
    configured.lightingPreference={false,false,false,20,40,60,128};
    core.loaded(configured,LoadResult::Loaded); controllers(); core.apply(0,0,hallway,lighting,curtains);
    check(hallway.timeoutMs()==25000 && lighting.status().mode==m2::Mode::Manual && curtains.status().mode==m6::Mode::Manual,
        "saved mode preferences never blindly restore automatic execution permission");
    check(lighting.status().requestedManual.red==20 && !lighting.status().computed.stripOn &&
        curtains.status().position==m6::Endpoint::Unknown && !curtains.status().motor.energize,"startup restores RGB preferences without output movement or position");
    curtains.ingestLimits(0,{true,true,true,true,true,false,m6::Endpoint::Contradictory});
    const auto fault=curtains.status().fault; configured.openBrightLux=700;
    core.loaded(configured,LoadResult::Loaded); core.apply(1,1,hallway,lighting,curtains);
    check(curtains.status().fault==fault && !curtains.status().motor.energize && curtains.config().openBrightLux==700,
        "automatic configuration changes preserve critical curtain fault latch");
    check(!curtains.setAutomaticConfig(2,800,100,1000,5000) && curtains.config().openBrightLux==700,
        "invalid M6 runtime update preserves prior configuration and fault");
    ServiceCore scheduler; check(scheduler.begin(),"independent scheduling owner initializes");
    configured=defaultConfiguration(); std::uint32_t id=0;
    Schedule s={0,true,Target::Curtains,ScheduledAction::Open,8,30,127,{},0,0};
    createSchedule(configured,s,configured.revision,id);
    scheduler.loaded(configured,LoadResult::Loaded); controllers();
    const std::int64_t utc=1797406200;  // 2026-12-16 08:30 Berlin.
    LocalTime local={}; scheduler.calendar().local(utc,local);
    check(local.hour==8 && local.minute==30,"integration fixture uses an actual calendar occurrence");
    scheduler.network(true,1); scheduler.synchronize(0,utc-1,1);
    scheduler.poll(0); scheduler.poll(1000);
    check(scheduler.pending() && scheduler.takeSave(job,1000) && curtains.status().motor.energize==false,
        "eligible schedule queues durable claim without directly executing movement");
    scheduler.cancelCurtains(); scheduler.saved(job.token,true,1001);
    scheduler.apply(1001,1001,hallway,lighting,curtains);
    check(scheduler.scheduledCount()==1 && scheduler.scheduled(0).result==std::string("cancelled") &&
        !curtains.status().motor.energize,"STOP during claim commit cancels delivery even after persistence succeeds");
    check(scheduler.configuration().schedules[0].lastClaimDate==20261216,"cancelled occurrence stays durably consumed");
    scheduler.network(false,2); scheduler.apply(1002,1002,hallway,lighting,curtains);
    check(!lighting.status().clockVerified && !curtains.status().clockVerified,"clock loss is propagated through actual feature owners");
    // Pure controller model: synthetic capabilities do not enable any adapter
    // or GPIO. Exercise the complete durable batch -> existing-owner path.
    ServiceCore batch; batch.begin(); configured=defaultConfiguration();
    configured.lighting.calibrationConfirmed=true;
    s={0,true,Target::Lighting,ScheduledAction::Scene,8,30,127,{true,true,true,64,100,200,128},0,0};
    createSchedule(configured,s,configured.revision,id);
    s={0,true,Target::Curtains,ScheduledAction::Open,8,30,127,{},0,0};
    createSchedule(configured,s,configured.revision,id);
    controllers(); batch.loaded(configured,LoadResult::Loaded); batch.apply(0,0,hallway,lighting,curtains);
    auto model=m6::defaultConfig(); model.directionVerified=true;
    curtains.begin(0,model); curtains.ingestLimits(70000,{true,true,true,false,true,true,m6::Endpoint::Closed});
    curtains.setDriverAvailable(70000,true); curtains.bindMovementPermission(&testMovementPermission()); curtains.setMode(70000,m6::Mode::Automatic);
    lighting.setMode(m2::Mode::Automatic);
    batch.network(true,1); batch.synchronize(70000,utc-1,1); batch.poll(70000); batch.poll(71000);
    check(batch.takeSave(job,71000) && job.configuration.nextEventSequence==3 &&
        job.configuration.schedules[0].lastClaimDate==20261216 && job.configuration.schedules[1].lastClaimDate==20261216,
        "same-minute two-feature batch reserves distinct durable sequences atomically");
    check(!curtains.status().motor.energize && !lighting.status().computed.relay1On,"no feature receives scheduled intent before claim acknowledgement");
    batch.saved(job.token,true,71001);
    lighting.ingestSensors(71001,{true,true,true,2400});
    curtains.ingestLimits(71001,{true,true,true,false,true,true,m6::Endpoint::Closed});
    batch.apply(71001,71001,hallway,lighting,curtains);
    check(batch.scheduledCount()==2 && batch.scheduled(0).result==std::string("accepted") &&
        batch.scheduled(1).result==std::string("accepted") && lighting.status().computed.relay1On &&
        curtains.status().motor.energize,"fresh committed batch reaches actual M2 and M6 logical controllers under their safety rules");
    batch.poll(71002); batch.apply(71002,71002,hallway,lighting,curtains);
    check(batch.scheduledCount()==2 && !batch.pending(),"acknowledged batch is not delivered twice on repeated owner polling");
    ServiceCore late; late.begin(); late.loaded(configured,LoadResult::Loaded); controllers();
    late.network(true,1); late.synchronize(0,utc-1,1); late.poll(0); late.poll(1000); late.takeSave(job,1000);
    late.saved(job.token,true,3000); late.apply(3000,3000,hallway,lighting,curtains);
    check(late.scheduledCount()==2 && late.scheduled(0).result==std::string("expired") &&
        !curtains.status().motor.energize && !lighting.status().computed.relay1On,"late durable acknowledgement consumes claims without late action");
    ServiceCore failedClaim; failedClaim.begin(); failedClaim.loaded(configured,LoadResult::Loaded);
    failedClaim.network(true,1); failedClaim.synchronize(0,utc-1,1); failedClaim.poll(0); failedClaim.poll(1000); failedClaim.takeSave(job,1000);
    failedClaim.saved(job.token,false,1001); failedClaim.apply(1001,1001,hallway,lighting,curtains);
    check(!failedClaim.writable() && failedClaim.scheduledCount()==2 && failedClaim.scheduled(0).result==std::string("skipped") &&
        !curtains.status().motor.energize,"failed claim persistence dispatches nothing and exposes storage failure");
    ServiceCore corrected; corrected.begin(); corrected.loaded(configured,LoadResult::Loaded);
    corrected.network(true,1); corrected.synchronize(0,utc-1,1); corrected.poll(0); corrected.poll(1000); corrected.takeSave(job,1000);
    corrected.synchronize(1001,utc+120,1); corrected.saved(job.token,true,1002); corrected.apply(1002,1002,hallway,lighting,curtains);
    check(corrected.scheduledCount()==2 && corrected.scheduled(1).result==std::string("expired") &&
        !curtains.status().motor.energize,"clock correction during flash commit invalidates pending delivery generation");
    { // Actual durable ServiceCore delivery through a contended production arbiter.
        ServiceCore delivery;delivery.begin();auto planned=defaultConfiguration();std::uint32_t sid=0;
        Schedule event={0,true,Target::Curtains,ScheduledAction::Open,8,30,127,{},0,0};
        createSchedule(planned,event,planned.revision,sid);delivery.loaded(planned,LoadResult::Loaded);
        hardware::ResourceArbiter arbiter;arbiter.begin(1,70000);arbiter.bootComplete(1,true);
        auto config=m6::defaultConfig();config.directionVerified=true;config.limitFreshnessMs=100000;
        curtains.begin(70000,config);curtains.bindMovementPermission(&arbiter);curtains.setDriverAvailable(70000,true);
        curtains.ingestLimits(70000,{true,true,true,false,true,true,m6::Endpoint::Closed});curtains.setMode(70000,m6::Mode::Automatic);
        delivery.network(true,1);delivery.synchronize(70000,utc-1,1);delivery.poll(70000);delivery.poll(71000);
        hardware::StorageHandoff handoff;check(delivery.takeSave(job,71000) && handoff.reserve(arbiter,job.token,71000),"durable occurrence claim receives flash lease before worker handoff");
        handoff.acknowledge(job.token,handoff.lease(),true);delivery.saved(job.token,true,71001);
        hardware::Lease rgb;arbiter.acquire(hardware::Resource::Rgb,71001,rgb);
        delivery.apply(71001,71001,hallway,lighting,curtains);
        check(delivery.scheduledCount()==1 && delivery.scheduled(0).result==std::string("rejected") &&
              delivery.scheduled(0).reason==std::string("resource_busy") && !curtains.status().motor.energize,
              "claimed action revalidates resource availability after durable acknowledgment");
        arbiter.complete(rgb,true);delivery.apply(71002,71002,hallway,lighting,curtains);
        check(delivery.scheduledCount()==1 && !curtains.status().motor.energize && delivery.configuration().schedules[0].lastClaimDate==20261216,
              "resource release cannot replay an already consumed durable occurrence");
    }
    std::printf("Service core results: %u passed, %u failed\n",passed,failed);
    return failed?1:0;
}
