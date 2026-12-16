#include "mutations.h"
#include "../../network/flat_json.h"
#include <ArduinoJson.h>
#include <cstring>

namespace {
bool eq(const char* a,const char* b) { return a && std::strcmp(a,b)==0; }
bool keys(JsonObjectConst object,const char* const* names,std::size_t count) {
    if (object.size()!=count) return false;
    for (std::size_t i=0;i<count;++i) if (!object.containsKey(names[i])) return false;
    return true;
}
bool readUnsigned(JsonVariantConst v,std::uint32_t& out) {
    if (!v.is<std::uint32_t>()) return false;
    out=v.as<std::uint32_t>(); return true;
}
bool readColorByte(JsonVariantConst v,std::uint8_t& out) {
    if (!v.is<unsigned>() || v.as<unsigned>()>255) return false;
    out=v.as<std::uint8_t>(); return true;
}
bool scene(JsonObjectConst object,m2::LightingState& value,bool onFields) {
    if (!readColorByte(object["r"],value.red) || !readColorByte(object["g"],value.green) ||
        !readColorByte(object["b"],value.blue) || !readColorByte(object["brightness"],value.brightness)) return false;
    value.relay1On=value.relay2On=value.stripOn=false;
    if (onFields) {
        if (!object["r1"].is<bool>() || !object["r2"].is<bool>() || !object["strip"].is<bool>()) return false;
        value.relay1On=object["r1"]; value.relay2On=object["r2"]; value.stripOn=object["strip"];
    }
    return true;
}
}
namespace services {
dashboard::ParseResult parseMutation(bool schedules,const char* body,std::size_t size,Mutation& output) {
    using R=dashboard::ParseResult;
    output={};
    if (size>256) return R::TooLarge;
    if (!dashboard::strictFlatJson(body,size)) return R::InvalidJson;
    StaticJsonDocument<1536> doc;
    if (deserializeJson(doc,body,size,DeserializationOption::NestingLimit(1))) return R::InvalidJson;
    const auto o=doc.as<JsonObjectConst>(); Mutation m={};
    if (!readUnsigned(o["revision"],m.revision) || !m.revision) return R::InvalidSchema;
    const char* target=o["target"];
    if (!schedules) {
        if (eq(target,"e2")) {
            const char* const fields[]={"target","revision","timeout_ms"};
            if (!keys(o,fields,3) || !readUnsigned(o["timeout_ms"],m.timeoutMs)) return R::InvalidSchema;
            if (!m.timeoutMs || m.timeoutMs>3600000) return R::OutOfRange;
            m.kind=MutationKind::Hallway;
        } else if (eq(target,"m2")) {
            const char* const fields[]={"target","revision","timeout_ms","threshold","hysteresis","polarity","calibrated","automatic","r","g","b","brightness"};
            if (!keys(o,fields,12) || !o["automatic"].is<bool>() || !o["calibrated"].is<bool>() ||
                !o["threshold"].is<int>() || !o["hysteresis"].is<int>() || !scene(o,m.preference,false)) return R::InvalidSchema;
            m.kind=MutationKind::Lighting; m.lighting=m2::defaultConfig();
            if (!readUnsigned(o["timeout_ms"],m.lighting.inactivityTimeoutMs)) return R::InvalidSchema;
            const char* polarity=o["polarity"];
            if (!eq(polarity,"higher") && !eq(polarity,"lower")) return R::InvalidSchema;
            m.lighting.darkThreshold=o["threshold"]; m.lighting.hysteresis=o["hysteresis"];
            m.lighting.polarity=eq(polarity,"higher")?m2::LightPolarity::DarkWhenHigher:m2::LightPolarity::DarkWhenLower;
            m.lighting.calibrationConfirmed=o["calibrated"]; m.automatic=o["automatic"];
            auto valid=defaultConfiguration(); valid.lighting=m.lighting;
            if (!validConfiguration(valid)) return R::OutOfRange;
        } else if (eq(target,"m6")) {
            const char* const fields[]={"target","revision","dark_lux","bright_lux","stable_ms","cooldown_ms","automatic"};
            if (!keys(o,fields,7) || !o["automatic"].is<bool>() || !readUnsigned(o["dark_lux"],m.darkLux) ||
                !readUnsigned(o["bright_lux"],m.brightLux) || !readUnsigned(o["stable_ms"],m.stableMs) || !readUnsigned(o["cooldown_ms"],m.cooldownMs)) return R::InvalidSchema;
            m.kind=MutationKind::Curtains; m.automatic=o["automatic"];
            if (m.darkLux>=m.brightLux || m.brightLux>54612 || !m.stableMs || m.stableMs>600000 ||
                m.cooldownMs<5000 || m.cooldownMs>60000) return R::OutOfRange;
        } else return R::InvalidSchema;
    } else {
        const char* operation=o["operation"];
        if (eq(operation,"delete") || eq(operation,"enable")) {
            const char* const deletion[]={"operation","revision","id"};
            const char* const enable[]={"operation","revision","id","enabled"};
            const bool enabling=eq(operation,"enable");
            if (!keys(o,enabling?enable:deletion,enabling?4:3) || !readUnsigned(o["id"],m.id) || !m.id ||
                (enabling && !o["enabled"].is<bool>())) return R::InvalidSchema;
            m.kind=enabling?MutationKind::Enable:MutationKind::Delete;
            m.schedule.enabled=enabling?o["enabled"].as<bool>():false;
        } else {
            const bool update=eq(operation,"update");
            if (!update && !eq(operation,"create")) return R::InvalidSchema;
            if ((!eq(target,"m2") && !eq(target,"m6")) || !o["enabled"].is<bool>() ||
                !o["hour"].is<int>() || !o["minute"].is<int>() || !o["days"].is<unsigned>()) return R::InvalidSchema;
            const bool lighting=eq(target,"m2");
            const char* const fields[]={"operation","revision","target","action","hour","minute","days","enabled","r1","r2","strip","r","g","b","brightness","id"};
            const char* const curtainFields[]={"operation","revision","target","action","hour","minute","days","enabled","id"};
            // For create, omit only the final ID. Metadata/high-water fields are never accepted.
            if (!keys(o,lighting?fields:curtainFields,(lighting?15U:8U)+(update?1U:0U))) return R::InvalidSchema;
            if (update && (!readUnsigned(o["id"],m.id) || !m.id)) return R::InvalidSchema;
            m.kind=update?MutationKind::Update:MutationKind::Create;
            auto& s=m.schedule; s.id=m.id; s.enabled=o["enabled"]; s.hour=o["hour"]; s.minute=o["minute"]; s.weekdays=o["days"];
            s.target=lighting?Target::Lighting:Target::Curtains;
            const char* action=o["action"];
            if (lighting) {
                if (!eq(action,"scene") || !scene(o,s.scene,true)) return R::InvalidSchema;
                s.action=ScheduledAction::Scene;
            } else {
                if (!eq(action,"open") && !eq(action,"close")) return R::InvalidSchema;
                s.action=eq(action,"open")?ScheduledAction::Open:ScheduledAction::Close;
            }
            auto validation=s; validation.id=1; validation.updatedRevision=1;
            if (!validSchedule(validation)) return R::OutOfRange;
        }
    }
    output=m; return R::Ok;
}
ChangeResult stageMutation(const Configuration& current,const Mutation& m,Configuration& out,std::uint32_t& id) {
    id=0;
    if (!validConfiguration(current) || !m.revision) return ChangeResult::Invalid;
    if (m.revision!=current.revision) return ChangeResult::Conflict;
    if (current.revision==0xffffffffU) return ChangeResult::Exhausted;
    if ((m.kind==MutationKind::Create && (m.id || m.schedule.id)) ||
        (m.kind==MutationKind::Update && (!m.id || m.id!=m.schedule.id))) return ChangeResult::Invalid;
    Configuration staged=current; ChangeResult result=ChangeResult::Ok;
    switch (m.kind) {
    case MutationKind::Create: result=createSchedule(staged,m.schedule,m.revision,id); break;
    case MutationKind::Update: result=updateSchedule(staged,m.schedule,m.revision); id=m.id; break;
    case MutationKind::Delete: result=deleteSchedule(staged,m.id,m.revision); id=m.id; break;
    case MutationKind::Enable: result=enableSchedule(staged,m.id,m.schedule.enabled,m.revision); id=m.id; break;
    case MutationKind::Hallway: staged.hallwayTimeoutMs=m.timeoutMs; ++staged.revision; break;
    case MutationKind::Lighting:
        staged.lighting=m.lighting; staged.lightingPreference=m.preference;
        staged.lightingAutomaticPreference=m.automatic; ++staged.revision; break;
    case MutationKind::Curtains:
        staged.closeDarkLux=m.darkLux; staged.openBrightLux=m.brightLux; staged.stableMs=m.stableMs;
        staged.cooldownMs=m.cooldownMs; staged.curtainsAutomaticPreference=m.automatic; ++staged.revision; break;
    default: return ChangeResult::Invalid;
    }
    if (result!=ChangeResult::Ok) return result;
    if (!validConfiguration(staged)) return ChangeResult::Invalid;
    out=staged; return ChangeResult::Ok;
}
}  // namespace services
