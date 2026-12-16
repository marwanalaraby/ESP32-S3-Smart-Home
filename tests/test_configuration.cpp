#include "configuration.h"
#include "journal.h"
#include "scheduler.h"
#include <cstdio>
#include <cstring>

namespace {
class MemoryStore : public services::RecordStore {
public:
    char records[2][services::kRecordBytes]={}; std::size_t sizes[2]={};
    bool readFail=false,writeFail=false,interrupt=false; unsigned writes=0;
    services::ReadResult read(unsigned slot,char* out,std::size_t cap,std::size_t& size) override {
        if (readFail || slot>1 || sizes[slot]>cap) return services::ReadResult::Failed;
        size=sizes[slot]; if (!size) return services::ReadResult::Missing;
        std::memcpy(out,records[slot],size); return services::ReadResult::Found;
    }
    bool write(unsigned slot,const char* data,std::size_t size) override {
        if (writeFail || slot>1 || size>sizeof(records[slot])) return false;
        ++writes; sizes[slot]=interrupt?size/2:size;
        std::memcpy(records[slot],data,sizes[slot]); return !interrupt;
    }
};
services::Journal journal;
MemoryStore store;
// Recompute the on-flash CRC after intentional schema mutations. This tests
// semantic validation rather than only the easier checksum rejection path.
StaticJsonDocument<16384> altered;
void seal(MemoryStore& target) {
    auto& size=target.sizes[0];
    size=serializeJson(altered,target.records[0],sizeof(target.records[0]));
    std::uint32_t crc=0xffffffffU;
    for (std::size_t i=0;i<size;++i) {
        crc^=static_cast<unsigned char>(target.records[0][i]);
        for (unsigned j=0;j<8;++j) crc=(crc>>1)^((crc&1U)?0xedb88320U:0U);
    }
    crc=~crc;
    for (unsigned i=0;i<4;++i) target.records[0][size+i]=static_cast<char>((crc>>(i*8))&255U);
    size+=4; target.sizes[1]=0;
}
unsigned passed=0,failed=0;
void check(bool value,const char* name) { std::printf("%s: %s\n",value?"PASS":"FAIL",name); if(value)++passed;else++failed; }
services::Schedule schedule() { return {0,true,services::Target::Lighting,services::ScheduledAction::Scene,8,30,31,{true,false,true,20,40,60,128},0,0}; }
}
int main() {
    using namespace services;
    Configuration c=defaultConfiguration(),loaded={}; std::uint32_t id=0;
    check(validConfiguration(c),"safe defaults pass the production validator");
    check(journal.load(store,loaded)==LoadResult::Empty && loaded.hallwayTimeoutMs==10000,"empty storage yields explicit safe defaults");
    check(createSchedule(c,schedule(),1,id)==ChangeResult::Ok && id==1 && c.count==1 && c.revision==2,"create allocates a unique ID and revision");
    check(createSchedule(c,schedule(),1,id)==ChangeResult::Conflict && c.count==1,"stale create cannot modify configuration");
    check(createSchedule(c,schedule(),2,id)==ChangeResult::Conflict && c.count==1,"conflicting feature time weekdays rejected");
    auto other=schedule(); other.minute=31;
    check(createSchedule(c,other,2,id)==ChangeResult::Ok && id==2,"distinct recurrence receives next identity");
    auto changed=c.schedules[0]; changed.hour=9;
    check(updateSchedule(c,changed,3)==ChangeResult::Ok && c.schedules[0].hour==9,"update retains identity and changes validated definition");
    check(enableSchedule(c,1,false,4)==ChangeResult::Ok && !c.schedules[0].enabled,"disable schedule is revision guarded");
    check(enableSchedule(c,1,true,5)==ChangeResult::Ok && c.schedules[0].enabled,"enable schedule revalidates definition");
    check(deleteSchedule(c,2,6)==ChangeResult::Ok && c.count==1 && c.nextScheduleId==3,"delete never reuses IDs");
    check(deleteSchedule(c,99,7)==ChangeResult::NotFound && c.revision==7,"missing delete changes no state");
    check(journal.save(store,c) && store.writes==1 && journal.generation()==1,"first deliberate save commits one journal slot");
    Journal restored;
    check(restored.load(store,loaded)==LoadResult::Loaded && loaded.count==1 && loaded.schedules[0].id==1 && loaded.revision==c.revision,"restart loads complete validated configuration");
    c.hallwayTimeoutMs=25000; ++c.revision;
    check(journal.save(store,c) && journal.generation()==2,"next save alternates generation");
    store.records[1][10]^=1;
    check(restored.load(store,loaded)==LoadResult::Loaded && loaded.hallwayTimeoutMs==10000,"corrupt newer slot falls back to intact prior transaction");
    check(!journal.save(store,c) && store.writes==2,"unexpected active-slot corruption cannot overwrite the remaining valid slot");
    journal.load(store,loaded);
    store.interrupt=true;
    check(!journal.save(store,c),"interrupted write never receives successful commit acknowledgement");
    store.interrupt=false;
    check(restored.load(store,loaded)==LoadResult::Loaded,"partial inactive record preserves intact slot");
    store.writeFail=true;
    check(!journal.save(store,c),"write failure is explicit"); store.writeFail=false;
    store.readFail=true;
    check(restored.load(store,loaded)==LoadResult::ReadFailed && loaded.hallwayTimeoutMs==10000,"read failure does not silently select potentially older data"); store.readFail=false;
    auto invalid=c; invalid.lightingPreference.stripOn=true;
    check(!validConfiguration(invalid) && !journal.save(store,invalid),"active lighting output state cannot be restored from preferences");
    invalid=c; invalid.openBrightLux=invalid.closeDarkLux;
    check(!validConfiguration(invalid),"cross-field light thresholds are validated atomically");
    invalid=c; invalid.lighting.darkThreshold=0; invalid.lighting.hysteresis=200;
    check(!validConfiguration(invalid),"invalid calibrated sensor range cannot persist");
    invalid=c; invalid.schema=2;
    check(!validConfiguration(invalid) && !journal.save(store,invalid),"unknown schema is not silently written as compatible");
    check(c.lightingPreference.relay1On==false && !c.lightingAutomaticPreference && !c.curtainsAutomaticPreference,"default preferences do not restore active control modes");
    Configuration batch=defaultConfiguration();
    for (unsigned i=0;i<kMaxSchedules;++i) { auto s=schedule(); s.minute=static_cast<int>(i); createSchedule(batch,s,batch.revision,id); }
    check(batch.count==kMaxSchedules && validConfiguration(batch),"maximum bounded schedule table is valid");
    check(createSchedule(batch,schedule(),batch.revision,id)==ChangeResult::Full,"schedule capacity cannot grow unbounded");
    store=MemoryStore(); Journal maximum;
    check(maximum.save(store,batch) && maximum.load(store,loaded)==LoadResult::Loaded && loaded.count==kMaxSchedules,"full table survives actual serialization and reload");
    Occurrence event={loaded.schedules[0].id,loaded.revision,1,20261216,1797404400,100};
    const auto sequence=loaded.nextEventSequence;
    check(claim(loaded,&event,1) && loaded.schedules[0].lastClaimDate==20261216 && loaded.nextEventSequence==sequence+1,"durable claim reserves occurrence and event sequence");
    check(!claim(loaded,&event,1),"already claimed occurrence cannot repeat");
    check(maximum.save(store,loaded),"claimed occurrence is saved before dispatch permission");
    check(maximum.load(store,batch)==LoadResult::Loaded && batch.schedules[0].lastClaimDate==20261216,"restart retains replay high-water date");
    MemoryStore pristine; Journal seed;
    check(seed.save(pristine,defaultConfiguration()),"semantic recovery fixture uses a real journal record");
    auto damaged=pristine;
    deserializeJson(altered,static_cast<const char*>(damaged.records[0]),damaged.sizes[0]-4); altered["schema"]=2; seal(damaged);
    Journal recovery;
    check(recovery.load(damaged,loaded)==LoadResult::Unsupported && loaded.revision==1,"valid CRC with future schema fails closed instead of guessing migration");
    damaged=pristine; deserializeJson(altered,static_cast<const char*>(damaged.records[0]),damaged.sizes[0]-4); altered.remove("e2"); seal(damaged);
    check(recovery.load(damaged,loaded)==LoadResult::Corrupt,"missing required field with valid CRC is rejected");
    damaged=pristine; deserializeJson(altered,static_cast<const char*>(damaged.records[0]),damaged.sizes[0]-4); altered["e2"]=-1; seal(damaged);
    check(recovery.load(damaged,loaded)==LoadResult::Corrupt,"invalid signed persistent numeric value is rejected before conversion");
    damaged=pristine; deserializeJson(altered,static_cast<const char*>(damaged.records[0]),damaged.sizes[0]-4); altered["m6"][0]=600; altered["m6"][1]=100; seal(damaged);
    check(recovery.load(damaged,loaded)==LoadResult::Corrupt,"valid CRC cannot bypass cross-field configuration validation");
    damaged=pristine; damaged.sizes[0]=3;
    check(recovery.load(damaged,loaded)==LoadResult::Corrupt,"truncated record cannot restore a partial configuration");
    damaged=pristine; damaged.records[0][0]^=1;
    check(recovery.load(damaged,loaded)==LoadResult::Corrupt,"no valid journal slots yields an explicit corruption state");
    std::printf("Configuration results: %u passed, %u failed\n",passed,failed);
    return failed?1:0;
}
