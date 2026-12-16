#include "civil_time.h"
#include "sync_retry.h"
#include <cstdio>

namespace {
unsigned passed=0, failed=0;
void check(bool value, const char* name) { std::printf("%s: %s\n",value?"PASS":"FAIL",name); if(value)++passed;else++failed; }
bool date(const services::LocalTime& t,int y,int m,int d,int h,int min,int weekday) {
    return t.year==y && t.month==m && t.day==d && t.hour==h && t.minute==min && t.weekday==weekday;
}
}
int main() {
    using namespace services;
    BerlinCalendar calendar; LocalTime t={}; std::int64_t utc=0;
    check(!calendar.local(1767225600,t),"calendar rejects use before initialization");
    check(calendar.begin(),"platform Berlin timezone initialization");
    check(calendar.local(1767225600,t) && date(t,2026,1,1,1,0,3),"CET conversion and Thursday calendar date");
    check(calendar.local(1782864000,t) && date(t,2026,7,1,2,0,2),"CEST conversion and Wednesday calendar date");
    check(calendar.local(1774745940,t) && date(t,2026,3,29,1,59,6),"spring instant before skipped hour");
    check(calendar.local(1774746000,t) && date(t,2026,3,29,3,0,6),"spring transition skips nonexistent hour");
    check(calendar.local(1792889940,t) && date(t,2026,10,25,2,59,6),"autumn first repeated hour");
    check(calendar.local(1792890000,t) && date(t,2026,10,25,2,0,6),"autumn second repeated hour");
    LocalTime spring={2026,3,29,0,0,0,6}, fall={2026,10,25,0,0,0,6};
    check(!calendar.occurrence(spring,2,30,utc),"nonexistent spring occurrence is rejected by round trip");
    check(calendar.occurrence(fall,2,30,utc) && utc==1792888200,"repeated autumn occurrence selects first UTC instant");
    check(!calendar.occurrence({2026,2,29,0,0,0,0},12,0,utc),"nonleap February date is invalid");
    check(calendar.occurrence({2028,2,29,0,0,0,0},12,0,utc) && calendar.local(utc,t) && t.day==29 && t.weekday==1,"leap day and weekday use platform calendar");
    check(calendar.local(1767223800,t) && date(t,2026,1,1,0,30,3),"UTC previous year maps to next local calendar year");
    check(!calendar.local(kFirstUtc-1,t) && !calendar.local(kLastUtc,t),"pinned time_t date bounds reject implausible input");
    check(!calendar.occurrence(spring,24,0,utc) && !calendar.occurrence(spring,1,60,utc),"invalid hour and minute rejected");
    check(!calendar.next(1767225600,12,0,0,utc) && !calendar.next(1767225600,12,0,128,utc),"weekday mask must contain only seven actual days");
    check(calendar.next(1792888200,2,30,64,utc) && utc==1793496600,"next autumn occurrence never chooses second fold");
    check(calendar.next(1774742400,2,30,64,utc) && utc==1775349000,"next skips nonexistent spring time until next Sunday");
    check(calendar.next(1767225600,1,0,8,utc) && utc==1767830400,"next occurrence is strictly future at exact boundary");
    check(calendar.next(1774738799,3,30,64,utc) && utc==1774747800,"late night before spring DST cannot skip the following local date");
    check(calendar.next(1792879199,2,30,64,utc) && utc==1792888200,"late night before autumn DST finds the first repeated local occurrence");
    TrustedClock clock;
    check(!clock.read(0).trusted && clock.read(0).utc==0,"startup never trusts preexisting system time");
    check(!clock.synchronize(0,1767225600,1),"sync without a connected epoch rejected");
    clock.network(true,1);
    check(!clock.synchronize(0,kFirstUtc-1,1) && !clock.synchronize(0,kLastUtc,1),"invalid synchronization epoch range rejected");
    check(!clock.synchronize(0,1767225600,2),"late synchronization from wrong connection rejected");
    check(clock.synchronize(1000,1767225600,1) && clock.read(2500).utc==1767225601,"verified sample anchors civil time to monotonic elapsed time");
    const auto first=clock.read(2500).generation;
    check(clock.synchronize(3000,1767225602,1) && clock.read(3000).generation==first,"normal refresh does not create correction generation");
    check(clock.synchronize(4000,1767225660,1) && clock.read(4000).generation>first,"forward correction changes execution generation");
    const auto second=clock.read(4000).generation;
    check(clock.synchronize(5000,1767225600,1) && clock.read(5000).generation>second,"backward correction changes execution generation");
    check(clock.read(5000+TrustedClock::kTrustMs-1).trusted && !clock.read(5000+TrustedClock::kTrustMs).trusted,"trust expires at exact freshness boundary");
    check(!clock.read(6000).trusted,"observed expiration cannot revive with an old monotonic value");
    check(clock.synchronize(2000000,1767227600,1),"successful synchronization restores expired clock");
    clock.network(false,2);
    check(!clock.read(2000001).trusted && clock.read(2000001).lastSyncUtc==1767227600,"disconnect revokes trust but retains last-sync diagnostics");
    clock.network(true,3);
    check(!clock.read(2000002).trusted && !clock.synchronize(2000002,1767227600,2),"reconnect cannot restore trust or accept an old connection sample");
    check(clock.synchronize(2001000,1767227601,3),"new connection sample restores trust");
    clock.begin();
    check(!clock.read(0).trusted && clock.read(0).lastSyncUtc==0,"restart discards trust and synchronization history");
    clock.network(true,1);
    check(clock.synchronize(10000,1767225659,1,999) && clock.read(10000).utc==1767225659 && clock.read(10001).utc==1767225660,
        "fractional synchronization preserves exact next-second and minute boundary");
    check(!clock.synchronize(10002,1767225660,1,1000),"invalid subsecond data cannot establish synchronization");
    SyncRetry retry;
    check(retry.update(0,false,0,0)==SyncAction::None,"offline worker never starts synchronization");
    check(retry.update(0,true,1,0)==SyncAction::Start,"connected epoch starts synchronization without waiting");
    check(retry.update(29999,true,1,0)==SyncAction::None && retry.update(30000,true,1,0)==SyncAction::Stop,"first synchronization failure stops at thirty seconds");
    check(retry.update(30999,true,1,0)==SyncAction::None && retry.update(31000,true,1,0)==SyncAction::Start,"first failure retries after one second");
    check(retry.update(61000,true,1,0)==SyncAction::Stop && retry.update(62999,true,1,0)==SyncAction::None && retry.update(63000,true,1,0)==SyncAction::Start,"retry backoff increases to two seconds");
    std::uint64_t retryAt=63000;
    for (unsigned i=0;i<6;++i) {
        retry.update(retryAt+30000,true,1,0);
        retryAt+=30000+(i<4?(4000ULL<<i):60000ULL);
        check(retry.update(retryAt-1,true,1,0)==SyncAction::None && retry.update(retryAt,true,1,0)==SyncAction::Start,"failed retry delay is bounded at sixty seconds");
    }
    check(retry.update(retryAt+100,true,1,1)==SyncAction::None && retry.update(retryAt+1200099,true,1,1)==SyncAction::None && retry.update(retryAt+1200100,true,1,1)==SyncAction::Stop,"successful callback uses twenty minute missing-refresh deadline");
    check(retry.update(retryAt+1201100,true,1,1)==SyncAction::Start,"successful synchronization resets retry delay");
    check(retry.update(retryAt+1201101,false,2,1)==SyncAction::Stop && retry.update(retryAt+1202101,false,2,1)==SyncAction::None,"disconnect cancels SNTP without offline retries");
    check(retry.update(retryAt+1202102,true,3,1)==SyncAction::Start,"new connection starts a clean attempt");
    check(retry.update(retryAt+1202103,true,4,1)==SyncAction::Stop && retry.update(retryAt+1202104,true,4,1)==SyncAction::Start,"epoch change restarts synchronization even if link stays up");
    std::printf("Civil time results: %u passed, %u failed\n",passed,failed);
    return failed?1:0;
}
