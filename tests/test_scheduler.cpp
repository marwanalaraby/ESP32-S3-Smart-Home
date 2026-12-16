#include "scheduler.h"
#include "../src/features/m6_curtains/m6_logic.h"
#include <cstdio>

namespace {
unsigned passed=0,failed=0;
void check(bool value,const char* name) { std::printf("%s: %s\n",value?"PASS":"FAIL",name); if(value)++passed;else++failed; }
services::Schedule definition(services::Target target,int hour,int minute) {
    return {0,true,target,target==services::Target::Lighting?services::ScheduledAction::Scene:services::ScheduledAction::Open,
        hour,minute,127,{true,true,true,64,100,200,128},0,0};
}
services::ClockStatus clockAt(std::int64_t utc,std::uint32_t generation=1) { return {true,true,utc,utc,generation,"synchronized"}; }
}
int main() {
    using namespace services;
    BerlinCalendar calendar; check(calendar.begin(),"scheduler uses actual platform Berlin calendar");
    Configuration c=defaultConfiguration(); std::uint32_t id=0;
    createSchedule(c,definition(Target::Lighting,8,30),c.revision,id);
    createSchedule(c,definition(Target::Curtains,8,30),c.revision,id);
    std::int64_t dueUtc=0; calendar.occurrence({2026,12,16,0,0,0,2},8,30,dueUtc);
    Scheduler engine; Occurrence due[kMaxSchedules]={};
    auto invalid=clockAt(dueUtc-60); invalid.trusted=false;
    check(engine.due(c,invalid,0,calendar,due,kMaxSchedules)==0,"untrusted clock cannot arm schedules");
    check(engine.due(c,clockAt(dueUtc-1),1000,calendar,due,kMaxSchedules)==0,"first verified sample seeds current minute without execution");
    check(engine.due(c,clockAt(dueUtc),2000,calendar,due,kMaxSchedules)==2,"exact new-minute boundary yields both nonconflicting feature events");
    const Occurrence lighting=due[0],curtains=due[1];
    check(lighting.utc==dueUtc && lighting.localDate==20261216 && lighting.configurationRevision==c.revision,"occurrence identity binds date revision and UTC");
    check(engine.due(c,clockAt(dueUtc),2001,calendar,due,kMaxSchedules)==0 &&
        engine.due(c,clockAt(dueUtc+1),3000,calendar,due,kMaxSchedules)==0,"repeated polling cannot yield another occurrence");
    check(!dispatchEligible(lighting,c,clockAt(dueUtc),2000),"uncommitted occurrence has no dispatch permission");
    Occurrence pair[]={lighting,curtains};
    check(claim(c,pair,2),"batch claim reserves both events atomically");
    check(dispatchEligible(lighting,c,clockAt(dueUtc),2000),"committed claim is eligible while clock and configuration match");
    check(dispatchEligible(lighting,c,clockAt(dueUtc+1),3999),"commit acknowledgement within freshness window remains eligible");
    check(!dispatchEligible(lighting,c,clockAt(dueUtc+1),4000),"monotonic two-second deadline excludes late storage acknowledgement");
    check(!dispatchEligible(lighting,c,clockAt(dueUtc+2),3000),"civil execution-window expiry excludes stale command");
    check(!dispatchEligible(lighting,c,clockAt(dueUtc,2),2001),"clock correction invalidates pending claim delivery");
    invalid=clockAt(dueUtc); invalid.trusted=false;
    check(!dispatchEligible(lighting,c,invalid,2001),"clock loss after commit prevents dispatch");
    auto modified=c; ++modified.revision;
    check(!dispatchEligible(lighting,modified,clockAt(dueUtc),2001),"configuration revision change prevents delayed old request");
    modified=c; modified.schedules[0].enabled=false;
    check(!dispatchEligible(lighting,modified,clockAt(dueUtc),2001),"disabled occurrence cannot execute after commit");
    modified=c; deleteSchedule(modified,lighting.scheduleId,modified.revision);
    check(!dispatchEligible(lighting,modified,clockAt(dueUtc),2001),"deleted occurrence cannot execute after commit");
    engine.reset();
    check(engine.due(c,clockAt(dueUtc),0,calendar,due,kMaxSchedules)==0,"restart at target instant never blindly replays current minute");
    engine.reset(); engine.due(c,clockAt(dueUtc-1),0,calendar,due,kMaxSchedules);
    check(engine.due(c,clockAt(dueUtc),1,calendar,due,kMaxSchedules)==0,"durable date ledger survives restarted scheduler state");
    Configuration fresh=defaultConfiguration(); createSchedule(fresh,definition(Target::Lighting,8,30),fresh.revision,id);
    engine.reset(); engine.due(fresh,clockAt(dueUtc-60),0,calendar,due,kMaxSchedules);
    check(engine.due(fresh,clockAt(dueUtc+2),2000,calendar,due,kMaxSchedules)==0,"missed two-second window is skipped");
    check(engine.due(fresh,clockAt(dueUtc+1),2001,calendar,due,kMaxSchedules)==0,"moving backward inside skipped minute cannot revive missed work");
    engine.reset(); engine.due(fresh,clockAt(dueUtc-120),0,calendar,due,kMaxSchedules);
    check(engine.due(fresh,clockAt(dueUtc),1,calendar,due,kMaxSchedules)==0,"forward jump over an unobserved minute does not catch up");
    engine.reset(); engine.due(fresh,clockAt(dueUtc-1),0,calendar,due,kMaxSchedules);
    check(engine.due(fresh,clockAt(dueUtc,2),1,calendar,due,kMaxSchedules)==0,"explicit correction generation suppresses current minute");
    Configuration fall=defaultConfiguration(); createSchedule(fall,definition(Target::Curtains,2,30),fall.revision,id);
    const std::int64_t firstFold=1792888200,secondFold=1792891800;
    engine.reset(); engine.due(fall,clockAt(firstFold-1),0,calendar,due,kMaxSchedules);
    check(engine.due(fall,clockAt(firstFold),1,calendar,due,kMaxSchedules)==1,"autumn first fold is eligible");
    engine.reset(); engine.due(fall,clockAt(secondFold-1),0,calendar,due,kMaxSchedules);
    check(engine.due(fall,clockAt(secondFold),1,calendar,due,kMaxSchedules)==0,"autumn second fold rejected even without relying on RAM ledger");
    Configuration spring=defaultConfiguration(); createSchedule(spring,definition(Target::Curtains,2,30),spring.revision,id);
    engine.reset(); engine.due(spring,clockAt(1774745999),0,calendar,due,kMaxSchedules);
    check(engine.due(spring,clockAt(1774746000),1,calendar,due,kMaxSchedules)==0,"spring nonexistent local time never becomes a catch-up action");
    Configuration midnight=defaultConfiguration(); createSchedule(midnight,definition(Target::Lighting,0,0),midnight.revision,id);
    std::int64_t midnightUtc=0; calendar.occurrence({2028,2,29,0,0,0,1},0,0,midnightUtc);
    engine.reset(); engine.due(midnight,clockAt(midnightUtc-1),0,calendar,due,kMaxSchedules);
    check(engine.due(midnight,clockAt(midnightUtc),1,calendar,due,kMaxSchedules)==1 && due[0].localDate==20280229,"leap-day midnight dispatch uses correct calendar date");
    Configuration bad=fresh; Occurrence forged={fresh.schedules[0].id,fresh.revision,1,20260230,dueUtc,0};
    check(!claim(bad,&forged,1) && bad.nextEventSequence==fresh.nextEventSequence,"malformed date claim is atomically rejected");
    bad=fresh; forged.localDate=20261216; Occurrence duplicate[]={forged,forged};
    check(!claim(bad,duplicate,2) && bad.schedules[0].lastClaimDate==0,"duplicate claim batch changes no high-water marks");
    bad=fresh; bad.nextEventSequence=0xffffffffU;
    check(!claim(bad,&forged,1),"finite sequence exhaustion fails closed without wrap");
    m2::LightingLogic room; auto cfg=m2::defaultConfig(); cfg.pirWarmupMs=0; cfg.calibrationConfirmed=true;
    room.begin(0,cfg); room.setClockVerified(true);
    const m2::LightingRequest scene={1,1,1,64,100,200,128};
    check(!room.submitSchedule(scene),"actual M2 Manual mode protects user decisions");
    room.setMode(m2::Mode::Automatic); room.setClockVerified(true);
    check(room.submitSchedule(scene) && !room.status().computed.relay1On,"actual M2 Automatic accepts scene but requires valid dark motion");
    room.ingestSensors(1,{true,true,true,2400}); room.tick(1);
    check(room.status().computed.relay1On && room.status().computed.blue==200,"actual M2 scene follows production sensor policy");
    room.setClockVerified(false);
    check(!room.status().computed.relay1On && room.status().scheduleSuspended,"clock loss suspends actual scheduled lighting");
    room.setClockVerified(true);
    check(!room.status().computed.relay1On,"clock restoration alone does not replay lighting scene");
    m6::CurtainLogic curtain; auto m=m6::defaultConfig(); m.directionVerified=true;
    curtain.begin(0,m); curtain.setClockVerified(0,true);
    check(curtain.submitSchedule(0,{m6::Command::Open,1,0})==m6::Result::Rejected,"actual M6 Manual mode rejects scheduled movement");
    curtain.setMode(0,m6::Mode::Automatic);
    check(curtain.submitSchedule(250,{m6::Command::Open,2,0})==m6::Result::Rejected && !curtain.status().motor.energize,"actual M6 missing limits cannot be bypassed");
    curtain.ingestLimits(251,{true,true,true,true,true,false,m6::Endpoint::Contradictory});
    check(curtain.status().fault==m6::Fault::ContradictoryLimits &&
        curtain.submitSchedule(251,{m6::Command::Close,3,0})==m6::Result::Rejected,"actual M6 fault blocks schedule even with trusted time");
    curtain.command(252,m6::Command::Stop);
    check(curtain.status().stopHold && !curtain.status().motor.energize && curtain.status().fault!=m6::Fault::None,"actual M6 STOP retains fault and cannot resume through scheduler");
    std::printf("Scheduler results: %u passed, %u failed\n",passed,failed);
    return failed?1:0;
}
