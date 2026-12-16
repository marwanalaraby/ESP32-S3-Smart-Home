#include "journal.h"
#include <cstring>

namespace {
std::uint32_t checksum(const char* data,std::size_t size) {
    std::uint32_t crc=0xffffffffU;
    for (std::size_t i=0;i<size;++i) {
        crc^=static_cast<unsigned char>(data[i]);
        for (unsigned j=0;j<8;++j) crc=(crc>>1)^((crc&1U)?0xedb88320U:0U);
    }
    return ~crc;
}
void scene(JsonArray values,const m2::LightingState& s) {
    values.add(s.relay1On); values.add(s.relay2On); values.add(s.stripOn);
    values.add(s.red); values.add(s.green); values.add(s.blue); values.add(s.brightness);
}
bool readScene(JsonVariantConst value,m2::LightingState& out) {
    const auto a=value.as<JsonArrayConst>();
    if (a.size()!=7 || !a[0].is<bool>() || !a[1].is<bool>() || !a[2].is<bool>()) return false;
    for (unsigned i=3;i<7;++i) if (!a[i].is<unsigned>() || a[i].as<unsigned>()>255) return false;
    out={a[0].as<bool>(),a[1].as<bool>(),a[2].as<bool>(),a[3].as<std::uint8_t>(),
        a[4].as<std::uint8_t>(),a[5].as<std::uint8_t>(),a[6].as<std::uint8_t>()};
    return true;
}
bool numbers(JsonArrayConst array,std::size_t count) {
    if (array.size()!=count) return false;
    for (auto v:array) if (!v.is<std::uint32_t>()) return false;
    return true;
}
}
namespace services {
std::size_t Journal::encode(const Configuration& c,std::uint32_t generation) {
    if (!validConfiguration(c) || !generation) return 0;
    document_.clear();
    document_["schema"]=c.schema; document_["generation"]=generation; document_["revision"]=c.revision;
    document_["next_id"]=c.nextScheduleId; document_["next_event"]=c.nextEventSequence;
    document_["e2"]=c.hallwayTimeoutMs;
    auto l=document_.createNestedArray("m2");
    l.add(c.lighting.inactivityTimeoutMs); l.add(c.lighting.darkThreshold); l.add(c.lighting.hysteresis);
    l.add(static_cast<unsigned>(c.lighting.polarity)); l.add(c.lighting.calibrationConfirmed?1:0);
    l.add(c.lightingAutomaticPreference?1:0);
    scene(document_.createNestedArray("rgb"),c.lightingPreference);
    auto m=document_.createNestedArray("m6");
    m.add(c.closeDarkLux); m.add(c.openBrightLux); m.add(c.stableMs); m.add(c.cooldownMs);
    m.add(c.curtainsAutomaticPreference?1:0);
    auto all=document_.createNestedArray("schedules");
    for (std::size_t i=0;i<c.count;++i) {
        const auto& s=c.schedules[i]; auto a=all.createNestedArray();
        a.add(s.id); a.add(s.enabled?1:0); a.add(static_cast<unsigned>(s.target));
        a.add(static_cast<unsigned>(s.action)); a.add(s.hour); a.add(s.minute); a.add(s.weekdays);
        a.add(s.updatedRevision); a.add(s.lastClaimDate); scene(a.createNestedArray(),s.scene);
    }
    const auto size=measureJson(document_);
    if (document_.overflowed() || size+9>=sizeof(record_)) return 0;
    serializeJson(document_,record_,sizeof(record_));
    // CRC is a fixed-width binary trailer; JSON schema remains compact/readable.
    const auto crc=checksum(record_,size);
    for (unsigned i=0;i<4;++i) record_[size+i]=static_cast<char>((crc>>(i*8))&255U);
    return size+4;
}
bool Journal::decode(const char* bytes,std::size_t size,Configuration& out,std::uint32_t& generation,bool& unsupported) {
    unsupported=false;
    if (!bytes || size<6 || size>=kRecordBytes) return false;
    const auto payload=size-4; std::uint32_t stored=0;
    for (unsigned i=0;i<4;++i) stored|=static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[payload+i]))<<(i*8);
    if (stored!=checksum(bytes,payload) || deserializeJson(document_,bytes,payload,DeserializationOption::NestingLimit(4))) return false;
    const auto root=document_.as<JsonObjectConst>();
    if (!root["schema"].is<std::uint32_t>()) return false;
    if (root["schema"].as<std::uint32_t>()!=kConfigurationSchema) { unsupported=true; return false; }
    if (root.size()!=10) return false;
    const char* numeric[]={"generation","revision","next_id","next_event","e2"};
    for (const char* key:numeric) if (!root[key].is<std::uint32_t>()) return false;
    Configuration c=defaultConfiguration(); c.revision=root["revision"]; c.nextScheduleId=root["next_id"];
    c.nextEventSequence=root["next_event"]; c.hallwayTimeoutMs=root["e2"];
    const auto l=root["m2"].as<JsonArrayConst>(); const auto m=root["m6"].as<JsonArrayConst>();
    if (!numbers(l,6) || !numbers(m,5) || l[3].as<unsigned>()>1 || l[4].as<unsigned>()>1 ||
        l[5].as<unsigned>()>1 || m[4].as<unsigned>()>1 || !readScene(root["rgb"],c.lightingPreference)) return false;
    if (l[1].as<std::uint32_t>()>4095 || l[2].as<std::uint32_t>()>4095) return false;
    c.lighting.inactivityTimeoutMs=l[0]; c.lighting.darkThreshold=l[1].as<int>(); c.lighting.hysteresis=l[2].as<int>();
    c.lighting.polarity=static_cast<m2::LightPolarity>(l[3].as<unsigned>());
    c.lighting.calibrationConfirmed=l[4].as<unsigned>()!=0; c.lightingAutomaticPreference=l[5].as<unsigned>()!=0;
    c.closeDarkLux=m[0]; c.openBrightLux=m[1]; c.stableMs=m[2]; c.cooldownMs=m[3];
    c.curtainsAutomaticPreference=m[4].as<unsigned>()!=0;
    if (!root["schedules"].is<JsonArrayConst>()) return false;
    const auto all=root["schedules"].as<JsonArrayConst>(); if (all.size()>kMaxSchedules) return false;
    for (auto value:all) {
        const auto a=value.as<JsonArrayConst>();
        if (a.size()!=10) return false;
        for (unsigned j=0;j<9;++j) if (!a[j].is<std::uint32_t>()) return false;
        if (a[1].as<unsigned>()>1 || a[2].as<unsigned>()>1 || a[3].as<unsigned>()>2 ||
            a[4].as<unsigned>()>23 || a[5].as<unsigned>()>59) return false;
        auto& s=c.schedules[c.count++];
        s.id=a[0]; s.enabled=a[1].as<unsigned>()!=0; s.target=static_cast<Target>(a[2].as<unsigned>());
        s.action=static_cast<ScheduledAction>(a[3].as<unsigned>()); s.hour=a[4].as<int>(); s.minute=a[5].as<int>();
        s.weekdays=a[6]; s.updatedRevision=a[7]; s.lastClaimDate=a[8];
        if (!readScene(a[9],s.scene)) return false;
    }
    generation=root["generation"];
    if (!generation || !validConfiguration(c)) return false;
    out=c; return true;
}
LoadResult Journal::load(RecordStore& store,Configuration& output) {
    output=defaultConfiguration(); generation_=0; activeSlot_=1;
    bool found=false, bad=false, unsupported=false, failed=false;
    for (unsigned slot=0;slot<2;++slot) {
        std::size_t size=0; const auto read=store.read(slot,record_,sizeof(record_),size);
        if (read==ReadResult::Failed) { failed=true; continue; }
        if (read==ReadResult::Missing) continue;
        Configuration candidate={}; std::uint32_t generation=0; bool newerSchema=false;
        if (!decode(record_,size,candidate,generation,newerSchema)) { bad=true; unsupported|=newerSchema; continue; }
        if (!found || generation>generation_) { output=candidate; generation_=generation; activeSlot_=slot; found=true; }
    }
    // An unsupported version/read failure is not permission to overwrite unknown
    // data with defaults. The I/O owner exposes a read-only recovery condition.
    if (unsupported) { output=defaultConfiguration(); return LoadResult::Unsupported; }
    if (failed) { output=defaultConfiguration(); return LoadResult::ReadFailed; }
    if (found) return LoadResult::Loaded;
    return bad?LoadResult::Corrupt:LoadResult::Empty;
}
bool Journal::save(RecordStore& store,const Configuration& c) {
    if (generation_==0xffffffffU) return false;
    if (generation_) {
        std::size_t existing=0; Configuration active={}; std::uint32_t activeGeneration=0; bool unsupported=false;
        if (store.read(activeSlot_,verified_,sizeof(verified_),existing)!=ReadResult::Found ||
            !decode(verified_,existing,active,activeGeneration,unsupported) || activeGeneration!=generation_) return false;
    }
    const auto size=encode(c,generation_+1); if (!size) return false;
    const auto slot=1U-activeSlot_;
    if (!store.write(slot,record_,size)) return false;
    std::size_t actual=0;
    if (store.read(slot,verified_,sizeof(verified_),actual)!=ReadResult::Found || actual!=size ||
        std::memcmp(record_,verified_,size)!=0) return false;
    ++generation_; activeSlot_=slot; return true;
}
}  // namespace services
