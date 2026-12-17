#include "status_json.h"
#include "m2_hardware_config.h"

#include <ArduinoJson.h>
#include <cmath>

namespace {
void lightingState(JsonObject object, const m2::LightingState& v) {
    object["relay1"] = v.relay1On; object["relay2"] = v.relay2On;
    object["strip"] = v.stripOn; object["red"] = v.red;
    object["green"] = v.green; object["blue"] = v.blue;
    object["brightness"] = v.brightness;
}
const char* physical(m2::PhysicalState value) {
    return value == m2::PhysicalState::On ? "on" : value == m2::PhysicalState::Off ? "off" : "unknown";
}
}  // namespace

namespace dashboard {
std::size_t StatusEncoder::encode(const Snapshot& s, char* output, std::size_t capacity) {
    if (!output || !capacity || s.outcomeCount > CommandQueue::kResults) return 0;
    output[0] = '\0';
    document_.clear();
    auto& doc = document_;
    doc["schema"] = 1; doc["session"] = s.session; doc["sequence"] = s.sequence;
    if (s.civilClock) {
        JsonObject services=doc.createNestedObject("services");
        JsonObject clock=services.createNestedObject("time");
        clock["trusted"]=s.civilClock->trusted; clock["reason"]=s.civilClock->reason;
        clock["timezone"]="Europe/Berlin"; clock["generation"]=s.civilClock->generation;
        if (s.civilClock->trusted) clock["utc"]=s.civilClock->utc; else clock["utc"]=nullptr;
        if (s.civilClock->lastSyncUtc) clock["last_sync_utc"]=s.civilClock->lastSyncUtc; else clock["last_sync_utc"]=nullptr;
    }
    JsonObject system = doc.createNestedObject("system");
    system["firmware"] = s.firmware; system["uptime_ms"] = s.uptimeMs;
    system["free_heap"] = s.freeHeap; system["free_psram"] = s.freePsram;
    // Readiness requires physical commissioning, not merely enabling flags.
    system["hardware_ready"] = false;
    system["resource_arbiter"]=s.resourceState?s.resourceState:"not_attached";
    system["commissioning_schema"]=1;system["physical_qualification_available"]=false;
    JsonObject network = doc.createNestedObject("network");
    network["state"] = s.networkState; network["connected"] = s.connected;
    if (s.connected) network["ip"] = s.ip; else network["ip"] = nullptr;
    network["epoch"] = s.epoch; network["retry_ms"] = s.retryMs;

    JsonObject e = doc.createNestedObject("e2");
    const bool ready = s.hallway.phase == e2::Phase::Ready;
    const bool eValid = s.hallwayHardware && ready;
    e["initialized"] = s.hallway.phase != e2::Phase::Uninitialized;
    e["phase"] = ready ? "ready" : s.hallway.phase == e2::Phase::WarmingUp ? "warming_up" : "uninitialized";
    if (eValid) e["motion"] = s.hallway.motionHigh; else e["motion"] = nullptr;
    e["light_logical"] = s.hallway.lightOn; e["timeout_ms"] = s.hallwayTimeout;
    e["hardware_enabled"] = s.hallwayHardware; e["sensor_available"] = s.hallwayHardware;
    e["sensor_valid"] = eValid; e["physical"] = "unknown";

    JsonObject m = doc.createNestedObject("m2");
    const auto& l = s.lighting;
    m["initialized"] = l.initialized; m["mode"] = l.mode == m2::Mode::Manual ? "manual" : "automatic";
    JsonObject pir = m.createNestedObject("pir");
    pir["available"] = l.pirAvailable; pir["valid"] = l.pirValid;
    pir["warming"] = l.pirWarming;
    if (l.pirValid && l.pirAvailable) pir["motion"] = l.motionHigh; else pir["motion"] = nullptr;
    JsonObject ldr = m.createNestedObject("ldr");
    ldr["available"] = l.ldrAvailable; ldr["valid"] = l.ldrValid;
    if (l.ldrValid && l.ldrAvailable) ldr["raw"] = l.rawLight; else ldr["raw"] = nullptr;
    ldr["ambient"] = l.ldrValid && l.ldrAvailable ?
        (l.ambientLight == m2::AmbientLight::Dark ? "dark" : l.ambientLight == m2::AmbientLight::Bright ? "bright" : "unknown") : "unknown";
    ldr["calibrated"] = s.lightingConfig.calibrationConfirmed;
    lightingState(m.createNestedObject("requested"), l.requestedManual);
    lightingState(m.createNestedObject("computed"), l.computed);
    JsonObject p = m.createNestedObject("physical");
    p["relay1"] = s.lightingOutput.physicalFeedbackAvailable ? physical(s.lightingOutput.relay1) : "unknown";
    p["relay2"] = s.lightingOutput.physicalFeedbackAvailable ? physical(s.lightingOutput.relay2) : "unknown";
    p["strip"] = s.lightingOutput.physicalFeedbackAvailable ? physical(s.lightingOutput.strip) : "unknown";
    p["feedback_available"] = s.lightingOutput.physicalFeedbackAvailable;
    p["hardware_enabled"] = s.lightingOutput.relayHardwareEnabled || s.lightingOutput.stripHardwareEnabled;

    p["relay_driver_implemented"]=s.lightingOutput.relayDriverImplemented;
    p["strip_driver_implemented"]=s.lightingOutput.stripDriverImplemented;
    p["relay_driver_compiled"]=s.lightingOutput.relayDriverCompiled;
    p["strip_driver_compiled"]=s.lightingOutput.stripDriverCompiled;
    p["qualified"]=s.lightingOutput.qualified;
    p["relay_transport"]=hardware::stateName(s.lightingOutput.relayTransport);
    p["strip_transport"]=hardware::stateName(s.lightingOutput.stripTransport);
    if(s.lightingOutput.relay1LevelKnown) {
        p["last_gpio1"]=s.lightingOutput.relay1LastWritten;
        p["module_input1_commanded"]=s.lightingOutput.moduleInput1Commanded;
    } else {p["last_gpio1"]=nullptr;p["module_input1_commanded"]=nullptr;}
    if(s.lightingOutput.relay2LevelKnown) {
        p["last_gpio2"]=s.lightingOutput.relay2LastWritten;
        p["module_input2_commanded"]=s.lightingOutput.moduleInput2Commanded;
    } else {p["last_gpio2"]=nullptr;p["module_input2_commanded"]=nullptr;}
    p["relay_component"]="rbs16464_hl52_3v";
    p["relay_interface"]=hardware::relayInterfaceName(m2_hardware_config::kRelayInterface);
    p["rgb_component"]="ws2812b_ring_7";
    p["rgb_pixels"]=hardware::kPixels;
    p["rgb_payload_bytes"]=hardware::kFrameBytes;
    p["rgb_symbols"]=hardware::kSymbols;
    p["rgb_revision_qualified"]=s.lightingOutput.stripQualified;
    p["relay_transport_success"]=s.lightingOutput.relayTransport==hardware::DriverState::Ready && s.lightingOutput.relayWriteAttempted;
    p["strip_transmission_attempted"]=s.lightingOutput.stripWriteAttempted;
    p["transmission_attempted"]=s.lightingOutput.outputTransmissionAttempted;
    JsonObject c = doc.createNestedObject("m6");
    const auto& v = s.curtains;
    c["initialized"] = v.initialized; c["mode"] = v.mode == m6::Mode::Manual ? "manual" : "automatic";
    c["state"] = curtainState(v.state);
    const bool credibleLimits = v.limits.available && v.limits.valid && v.limits.fresh;
    const bool endpointEvidence = credibleLimits && v.limits.debounced &&
        ((v.position == m6::Endpoint::Open && v.limits.endpoint == m6::Endpoint::Open && v.limits.rawOpen && !v.limits.rawClosed) ||
         (v.position == m6::Endpoint::Closed && v.limits.endpoint == m6::Endpoint::Closed && !v.limits.rawOpen && v.limits.rawClosed));
    c["position"] = endpointEvidence ? endpointName(v.position) : "unknown";
    if (v.light.available && v.light.valid && v.light.fresh && std::isfinite(v.light.lux) && v.light.lux >= 0)
        c["lux"] = v.light.lux;
    else c["lux"] = nullptr;
    JsonObject light = c.createNestedObject("light");
    light["available"] = v.light.available; light["valid"] = v.light.valid; light["fresh"] = v.light.fresh;
    JsonObject limits = c.createNestedObject("limits");
    limits["available"] = v.limits.available; limits["valid"] = v.limits.valid;
    limits["fresh"] = v.limits.fresh; limits["debounced"] = v.limits.debounced;
    if (v.limits.available && v.limits.valid && v.limits.fresh) {
        limits["open"] = v.limits.rawOpen; limits["closed"] = v.limits.rawClosed;
    } else { limits["open"] = nullptr; limits["closed"] = nullptr; }
    limits["endpoint"] = credibleLimits ? (v.limits.rawOpen && v.limits.rawClosed ? "contradictory" :
        v.limits.debounced ? endpointName(v.limits.endpoint) : "unknown") : "unknown";
    JsonObject motor = c.createNestedObject("motor");
    motor["direction"] = directionName(v.motor.direction); motor["energize"] = v.motor.energize;
    motor["driver_available"] = v.driverAvailable;
    c["fault"] = curtainFault(v.fault); c["reason"] = curtainReason(v.blockReason);
    c["last_rejection"] = curtainReason(v.lastReject); c["stop_hold"] = v.stopHold;
    JsonObject physicalMotor = c.createNestedObject("physical");
    physicalMotor["state"] = "unknown";
    physicalMotor["hardware_enabled"] = s.motorOutput.hardwareEnabled;
    physicalMotor["driver_implemented"] = s.motorOutput.driverImplemented;
    physicalMotor["driver_compiled"]=s.motorOutput.driverCompiled;
    physicalMotor["qualified"]=s.motorOutput.qualified;
    physicalMotor["transport"]=hardware::stateName(s.motorOutput.transportState);
    physicalMotor["transmission_attempted"] = s.motorOutput.transmissionAttempted;
    JsonArray results = doc.createNestedArray("results");
    for (std::size_t i = 0; i < s.outcomeCount; ++i) {
        JsonObject r = results.createNestedObject();
        r["id"] = s.outcomes[i].id; r["feature"] = s.outcomes[i].feature;
        r["result"] = s.outcomes[i].result; r["reason"] = s.outcomes[i].reason;
    }
    if (doc.overflowed() || measureJson(doc) >= capacity) return 0;
    return serializeJson(doc, output, capacity);
}
}  // namespace dashboard
