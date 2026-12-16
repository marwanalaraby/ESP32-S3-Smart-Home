#include "mutations.h"
#include "../src/services/request_queue.h"
#include <cstdio>
#include <cstring>

namespace {
unsigned passed=0,failed=0;
void check(bool value,const char* name) { std::printf("%s: %s\n",value?"PASS":"FAIL",name); if(value)++passed;else++failed; }
dashboard::ParseResult parse(bool schedule,const char* text,services::Mutation& m) { return services::parseMutation(schedule,text,std::strlen(text),m); }
}
int main() {
    using namespace services; using R=dashboard::ParseResult;
    Mutation m={}; Configuration c=defaultConfiguration(),out={}; std::uint32_t id=0;
    check(parse(false,"{\"target\":\"e2\",\"revision\":1,\"timeout_ms\":15000}",m)==R::Ok &&
        stageMutation(c,m,out,id)==ChangeResult::Ok && out.hallwayTimeoutMs==15000 && c.hallwayTimeoutMs==10000,"E2 candidate staging never changes live configuration");
    check(stageMutation(out,m,c,id)==ChangeResult::Conflict,"stale revision cannot overwrite newer configuration");
    c=defaultConfiguration();
    check(parse(false,"{\"target\":\"m2\",\"revision\":1,\"timeout_ms\":10000,\"threshold\":1800,\"hysteresis\":200,\"polarity\":\"higher\",\"calibrated\":true,\"automatic\":true,\"r\":20,\"g\":40,\"b\":60,\"brightness\":128}",m)==R::Ok &&
        stageMutation(c,m,out,id)==ChangeResult::Ok && out.lighting.calibrationConfirmed && out.lightingAutomaticPreference && !out.lightingPreference.stripOn,"M2 settings retain only safe preferences and validated calibration");
    check(parse(false,"{\"target\":\"m6\",\"revision\":1,\"dark_lux\":100,\"bright_lux\":600,\"stable_ms\":3000,\"cooldown_ms\":5000,\"automatic\":true}",m)==R::Ok &&
        stageMutation(c,m,out,id)==ChangeResult::Ok && out.openBrightLux==600 && out.curtainsAutomaticPreference,"M6 settings expose no motor or position state");
    const char* scene="{\"operation\":\"create\",\"revision\":1,\"target\":\"m2\",\"action\":\"scene\",\"hour\":8,\"minute\":30,\"days\":31,\"enabled\":true,\"r1\":true,\"r2\":false,\"strip\":true,\"r\":255,\"g\":128,\"b\":64,\"brightness\":100}";
    check(std::strlen(scene)<=256 && parse(true,scene,m)==R::Ok,"complete M2 scheduled scene fits bounded authenticated request");
    check(stageMutation(c,m,out,id)==ChangeResult::Ok && id==1 && out.schedules[0].scene.stripOn,"create allocates schedule ID on candidate only");
    c=out;
    check(parse(true,"{\"operation\":\"update\",\"revision\":2,\"id\":1,\"target\":\"m6\",\"action\":\"close\",\"hour\":19,\"minute\":15,\"days\":127,\"enabled\":true}",m)==R::Ok &&
        stageMutation(c,m,out,id)==ChangeResult::Ok && out.schedules[0].action==ScheduledAction::Close,"update revalidates target recurrence and action atomically");
    c=out;
    check(parse(true,"{\"operation\":\"enable\",\"revision\":3,\"id\":1,\"enabled\":false}",m)==R::Ok &&
        stageMutation(c,m,out,id)==ChangeResult::Ok && !out.schedules[0].enabled,"disable command stages persisted enabled state");
    c=out;
    check(parse(true,"{\"operation\":\"delete\",\"revision\":4,\"id\":1}",m)==R::Ok &&
        stageMutation(c,m,out,id)==ChangeResult::Ok && out.count==0,"delete requires current revision and existing ID");
    const char* invalidSettings[]={
        "{}", "null", "[]", "{\"target\":\"e2\",\"revision\":1}",
        "{\"target\":\"e2\",\"revision\":1,\"timeout_ms\":0}",
        "{\"target\":\"e2\",\"revision\":1,\"timeout_ms\":3600001}",
        "{\"target\":\"e2\",\"revision\":1,\"timeout_ms\":true}",
        "{\"target\":\"e2\",\"revision\":1,\"timeout_ms\":1.0}",
        "{\"target\":\"e2\",\"revision\":1,\"timeout_ms\":1,\"clock_verified\":true}",
        "{\"target\":\"e2\",\"revision\":1,\"timeout_ms\":1,\"timeout_ms\":2}",
        "{\"target\":\"e2\",\"revision\":1,\"timeout_ms\":4294967296}",
        "{\"target\":\"m6\",\"revision\":1,\"dark_lux\":600,\"bright_lux\":100,\"stable_ms\":3000,\"cooldown_ms\":5000,\"automatic\":true}",
        "{\"target\":\"m6\",\"revision\":1,\"dark_lux\":0,\"bright_lux\":100,\"stable_ms\":0,\"cooldown_ms\":5000,\"automatic\":true}",
        "{\"target\":\"m6\",\"revision\":1,\"dark_lux\":0,\"bright_lux\":100,\"stable_ms\":1,\"cooldown_ms\":4999,\"automatic\":true}"
    };
    bool rejected=true;
    for (const char* text:invalidSettings) { if (parse(false,text,m)==R::Ok || m.kind!=MutationKind::Invalid) rejected=false; }
    check(rejected,"malformed settings unknown fields coercion overflow and cross-field safety limits reject without retained intent");
    const char* invalidSchedules[]={
        "{\"operation\":\"delete\",\"revision\":1,\"id\":0}",
        "{\"operation\":\"delete\",\"revision\":1,\"id\":1,\"extra\":true}",
        "{\"operation\":\"enable\",\"revision\":1,\"id\":1,\"enabled\":1}",
        "{\"operation\":\"create\",\"revision\":1,\"target\":\"m6\",\"action\":\"home\",\"hour\":8,\"minute\":30,\"days\":31,\"enabled\":true}",
        "{\"operation\":\"create\",\"revision\":1,\"target\":\"m6\",\"action\":\"open\",\"hour\":24,\"minute\":30,\"days\":31,\"enabled\":true}",
        "{\"operation\":\"create\",\"revision\":1,\"target\":\"m6\",\"action\":\"open\",\"hour\":8,\"minute\":60,\"days\":31,\"enabled\":true}",
        "{\"operation\":\"create\",\"revision\":1,\"target\":\"m6\",\"action\":\"open\",\"hour\":8,\"minute\":30,\"days\":0,\"enabled\":true}",
        "{\"operation\":\"create\",\"revision\":1,\"target\":\"m6\",\"action\":\"open\",\"hour\":8,\"minute\":30,\"days\":128,\"enabled\":true}",
        "{\"operation\":\"create\",\"revision\":1,\"target\":\"m6\",\"action\":\"open\",\"hour\":8,\"minute\":30,\"days\":31,\"enabled\":true,\"id\":123}",
        "{\"operation\":\"update\",\"revision\":1,\"target\":\"m6\",\"action\":\"open\",\"hour\":8,\"minute\":30,\"days\":31,\"enabled\":true}"
    };
    rejected=true; for (const char* text:invalidSchedules) if (parse(true,text,m)==R::Ok) rejected=false;
    check(rejected,"invalid recurrence actions times weekdays IDs and update shapes are rejected");
    check(parse(false,scene,m)!=R::Ok,"schedule payload cannot cross into configuration route");
    char oversized[257]; std::memset(oversized,' ',sizeof(oversized));
    check(parseMutation(false,oversized,sizeof(oversized),m)==R::TooLarge,"oversized service request obeys shared 256-byte cap");
    m={}; m.kind=MutationKind::Curtains; m.revision=1; m.darkLux=500; m.brightLux=100;
    c=defaultConfiguration(); out=c; out.hallwayTimeoutMs=17;
    check(stageMutation(c,m,out,id)==ChangeResult::Invalid && out.hallwayTimeoutMs==17,"forged invalid typed mutation cannot partially change output candidate");
    m={}; m.kind=MutationKind::Hallway; m.revision=1; m.timeoutMs=1;
    c.revision=0xffffffffU; m.revision=c.revision;
    check(stageMutation(c,m,out,id)==ChangeResult::Exhausted,"configuration revision never wraps into stale browser acceptance");
    RequestQueue queue; ServiceRequest queued={};
    check(!queue.enqueue(m,1,2,true,0,id) && id==0 && !queue.enqueue(m,1,1,false,0,id),"service queue rejects old connection and offline requests");
    check(queue.enqueue(m,1,1,true,0xffffff00U,id) && id==1 && queue.enqueue(m,1,1,true,0xffffff01U,id) && id==2,"bounded service queue allocates distinct request identities");
    check(!queue.enqueue(m,1,1,true,0xffffff02U,id) && id==0,"third service request cannot exceed two queue entries");
    check(queue.take(queued) && queued.id==1 && queued.rejection(0x2e7U,1,true)==nullptr &&
        std::strcmp(queued.rejection(0x2e8U,1,true),"request_expired")==0,"service TTL expires exactly at one second across millis rollover");
    check(std::strcmp(queued.rejection(0xffffff01U,2,true),"network_epoch_changed")==0 &&
        std::strcmp(queued.rejection(0xffffff01U,1,false),"network_epoch_changed")==0,"dequeued request cannot survive an epoch change or disconnection");
    check(queue.take(queued) && queued.id==2 && !queue.take(queued),"service queue consumes FIFO without retaining old intent");
    std::printf("Service API results: %u passed, %u failed\n",passed,failed);
    return failed?1:0;
}
