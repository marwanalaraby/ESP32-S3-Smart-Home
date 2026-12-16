#include "service_json.h"
#include <cstdio>

namespace {
void encodeScene(JsonObject out,const m2::LightingState& v) {
    out["r1"]=v.relay1On; out["r2"]=v.relay2On; out["strip"]=v.stripOn;
    out["r"]=v.red; out["g"]=v.green; out["b"]=v.blue; out["brightness"]=v.brightness;
}
}
namespace services {
std::size_t ServiceEncoder::encode(ServiceCore& core_,std::uint64_t monotonicMs,std::uint32_t epoch,
                                  bool lightingReady_,bool curtainsReady_,char* output,std::size_t capacity) {
    document_.clear(); auto& d=document_; const auto& c=core_.configuration();
    const auto clock=core_.time(monotonicMs);
    if (!clock.trusted || nextRevision_!=c.revision || nextClockGeneration_!=clock.generation || nextMinute_!=clock.utc/60) {
        for (auto& value:nextUtc_) value=0;
        nextCursor_=0; nextRevision_=c.revision; nextClockGeneration_=clock.generation; nextMinute_=clock.utc/60;
    }
    // At most one bounded calendar search per snapshot; never scan all sixteen
    // weekly recurrences in one control-loop iteration.
    if (clock.trusted && nextCursor_<c.count) {
        const auto i=nextCursor_++; const auto& s=c.schedules[i];
        std::int64_t after=clock.utc;
        if (s.lastClaimDate) {
            LocalTime claimed={static_cast<int>(s.lastClaimDate/10000),static_cast<int>((s.lastClaimDate/100)%100),
                static_cast<int>(s.lastClaimDate%100),0,0,0,0};
            std::int64_t end=0;
            if (core_.calendar().occurrence(claimed,23,59,end) && end+59>after) after=end+59;
        }
        if (s.enabled && core_.writable()) core_.calendar().next(after,s.hour,s.minute,s.weekdays,nextUtc_[i]);
    }
    d["schema"]=1; d["sequence"]=++sequence_; d["epoch"]=epoch; d["revision"]=c.revision;
    auto storage=d.createNestedObject("storage"); storage["state"]=core_.storageState();
    storage["ready"]=core_.ready(); storage["writable"]=core_.writable(); storage["pending"]=core_.pending();
    auto time=d.createNestedObject("time"); time["trusted"]=clock.trusted; time["reason"]=clock.reason;
    time["timezone"]="Europe/Berlin"; time["generation"]=clock.generation;
    if (clock.trusted) time["utc"]=clock.utc; else time["utc"]=nullptr;
    if (clock.lastSyncUtc) time["last_sync_utc"]=clock.lastSyncUtc; else time["last_sync_utc"]=nullptr;
    LocalTime local={}; char iso[32]={};
    if (clock.trusted && core_.calendar().local(clock.utc,local)) {
        snprintf(iso,sizeof(iso),"%04d-%02d-%02dT%02d:%02d:%02d",local.year,local.month,local.day,local.hour,local.minute,local.second);
        time["local"]=iso;
    } else time["local"]=nullptr;
    auto config=d.createNestedObject("configuration"); config["e2_timeout_ms"]=c.hallwayTimeoutMs;
    auto l=config.createNestedObject("m2"); l["timeout_ms"]=c.lighting.inactivityTimeoutMs;
    l["threshold"]=c.lighting.darkThreshold; l["hysteresis"]=c.lighting.hysteresis;
    l["polarity"]=c.lighting.polarity==m2::LightPolarity::DarkWhenHigher?"higher":"lower";
    l["calibrated"]=c.lighting.calibrationConfirmed; l["automatic"]=c.lightingAutomaticPreference;
    encodeScene(l,c.lightingPreference);
    auto m=config.createNestedObject("m6"); m["dark_lux"]=c.closeDarkLux; m["bright_lux"]=c.openBrightLux;
    m["stable_ms"]=c.stableMs; m["cooldown_ms"]=c.cooldownMs; m["automatic"]=c.curtainsAutomaticPreference;
    auto schedules=d.createNestedArray("schedules");
    for (std::size_t i=0;i<c.count;++i) {
        const auto& s=c.schedules[i]; auto o=schedules.createNestedObject();
        o["id"]=s.id; o["target"]=s.target==Target::Lighting?"m2":"m6";
        o["action"]=s.action==ScheduledAction::Scene?"scene":s.action==ScheduledAction::Open?"open":"close";
        o["hour"]=s.hour; o["minute"]=s.minute; o["days"]=s.weekdays; o["enabled"]=s.enabled;
        o["updated_revision"]=s.updatedRevision;
        if (s.target==Target::Lighting) encodeScene(o,s.scene);
        if (clock.trusted && nextUtc_[i]>clock.utc) o["next_utc"]=nextUtc_[i];
        else o["next_utc"]=nullptr;
        o["execution_ready"]=s.enabled && clock.trusted && core_.writable() &&
            (s.target==Target::Lighting?lightingReady_:curtainsReady_);
    }
    auto operations=d.createNestedArray("operations");
    for (std::size_t i=0;i<core_.operationCount();++i) {
        const auto& v=core_.operation(i); auto o=operations.createNestedObject();
        o["id"]=v.id; o["epoch"]=v.epoch; o["result"]=v.result; o["reason"]=v.reason; o["revision"]=v.revision;
    }
    auto results=d.createNestedArray("scheduled_results");
    for (std::size_t i=0;i<core_.scheduledCount();++i) {
        const auto& v=core_.scheduled(i); auto o=results.createNestedObject();
        o["id"]=v.id; o["target"]=v.target; o["result"]=v.result; o["reason"]=v.reason;
    }
    if (!output || !capacity || d.overflowed() || measureJson(d)>=capacity) return 0;
    return serializeJson(d,output,capacity);
}
}  // namespace services
