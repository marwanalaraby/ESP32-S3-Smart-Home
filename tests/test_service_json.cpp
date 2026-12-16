#include "service_json.h"
#include "../src/network/status_json.h"
#include <cstdio>
#include <cstring>

namespace {
services::ServiceCore core;
services::ServiceEncoder encoder;
dashboard::StatusEncoder dashboardEncoder;
StaticJsonDocument<20000> decoded;
char output[8192];
unsigned passed=0,failed=0;
void check(bool value,const char* name) { std::printf("%s: %s\n",value?"PASS":"FAIL",name); if(value)++passed;else++failed; }
bool encode(std::uint64_t ms) {
    const auto size=encoder.encode(core,ms,1,false,false,output,sizeof(output));
    return size && !deserializeJson(decoded,output,size);
}
}
int main() {
    using namespace services;
    check(core.begin() && encode(0),"production service view serializes loading state");
    check(!decoded["time"]["trusted"].as<bool>() && decoded["time"]["utc"].isNull() && decoded["time"]["local"].isNull(),"unverified clock has no fabricated date or time");
    check(std::strcmp(decoded["time"]["timezone"],"Europe/Berlin")==0 && !decoded["storage"]["ready"].as<bool>(),"timezone is explicit while storage remains loading");
    Configuration configuration=defaultConfiguration(); std::uint32_t id=0;
    for (unsigned i=0;i<kMaxSchedules;++i) {
        Schedule s={0,true,Target::Lighting,ScheduledAction::Scene,8,static_cast<int>(i),127,{true,true,true,255,255,255,255},0,0};
        createSchedule(configuration,s,configuration.revision,id);
    }
    core.loaded(configuration,LoadResult::Loaded); core.network(true,1);
    std::int64_t start=0; core.calendar().occurrence({2026,12,16,0,0,0,2},8,0,start);
    core.synchronize(0,start-1,1); core.poll(0);
    e2::HallwayLogic hallway; hallway.begin(0,{10000,0});
    m2::LightingLogic lighting; lighting.begin(0,m2::defaultConfig());
    m6::CurtainLogic curtains; curtains.begin(0,m6::defaultConfig());
    SaveJob job={};
    for (unsigned i=0;i<8;++i) {
        const auto ms=static_cast<std::uint64_t>(i*60+1)*1000;
        core.poll(ms);
        if (core.takeSave(job,ms)) core.saved(job.token,true,ms+1);
        core.apply(static_cast<std::uint32_t>(ms+1),ms+1,hallway,lighting,curtains);
    }
    Mutation same={}; same.kind=MutationKind::Hallway; same.revision=configuration.revision; same.timeoutMs=10000;
    for (unsigned i=0;i<8;++i) core.request(same,i+1,1,421002);
    check(core.scheduledCount()==8 && core.operationCount()==8,"fixture exercises actual full outcome rings and maximum definitions");
    check(encode(421002),"maximum sixteen schedules plus both eight-result rings fit the bounded response");
    check(decoded["schedules"].size()==16 && decoded["operations"].size()==8 && decoded["scheduled_results"].size()==8,"full response has no silently truncated schedules or outcomes");
    check(decoded["time"]["trusted"].as<bool>() && std::strcmp(decoded["time"]["local"],"2026-12-16T08:07:00")==0,"trusted view uses actual platform calendar conversion");
    check(!decoded["schedules"][0]["execution_ready"].as<bool>(),"Manual controller remains blocked despite a valid clock");
    for (unsigned i=0;i<16;++i) encode(421002);
    check(!decoded["schedules"][15]["next_utc"].isNull(),"bounded incremental next-occurrence search eventually fills every schedule");
    core.synchronize(421003,start-3600,1); encode(421003);
    LocalTime predicted={}; core.calendar().local(decoded["schedules"][0]["next_utc"].as<std::int64_t>(),predicted);
    check(predicted.dateKey()==20261217,"next occurrence respects durable claimed dates after a backward clock correction");
    core.network(false,2); check(encode(421004) && decoded["schedules"][15]["next_utc"].isNull() && !decoded["time"]["trusted"].as<bool>(),"clock loss invalidates cached occurrence predictions");
    check(decoded["configuration"]["m2"]["r1"].as<bool>()==false && decoded["configuration"]["m2"]["strip"].as<bool>()==false,"saved RGB preferences never present restored on-state");
    check(!std::strstr(output,"password") && !std::strstr(output,"token") && !std::strstr(output,"homingDirection"),"service view excludes secrets and unsafe calibration controls");
    char tiny[2]={'x','y'};
    check(encoder.encode(core,421004,1,false,false,tiny,1)==0 && tiny[1]=='y',"tiny response capacity fails without writing past bounds");
    dashboard::Snapshot snapshot={}; snapshot.firmware="host"; snapshot.networkState="connected";
    snapshot.lightingConfig=m2::defaultConfig(); snapshot.hallway.phase=e2::Phase::Ready;
    snapshot.curtains=curtains.status(); snapshot.lighting=lighting.status();
    snapshot.outcomeCount=8;
    for (unsigned i=0;i<8;++i) snapshot.outcomes[i]={i+1,"m6","rejected","homing_direction_unconfigured"};
    auto clock=core.time(421005); snapshot.civilClock=&clock;
    const auto size=dashboardEncoder.encode(snapshot,output,sizeof(output));
    check(size && !deserializeJson(decoded,output,size) && decoded["services"]["time"]["utc"].isNull() && decoded["results"].size()==8,
        "legacy status includes optional clock evidence with a full command result ring");
    std::printf("Service JSON results: %u passed, %u failed\n",passed,failed);
    return failed?1:0;
}
