#include "test_movement_permission.h"
#include <ArduinoJson.h>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

#include "../src/network/status_json.h"

namespace {
dashboard::StatusEncoder encoder;

bool check(bool value, const char* expression, int line) {
    if (!value) std::printf("  line %d: %s\n", line, expression);
    return value;
}
#define CHECK(expression) do { \
    if (!check((expression), #expression, __LINE__)) return false; \
} while (false)
bool text(const char* actual, const char* expected) {
    return actual && std::strcmp(actual, expected) == 0;
}
dashboard::Snapshot baseline() {
    e2::HallwayLogic hallway;
    hallway.begin(0, {10000, 0});
    hallway.update(0, false);
    m2::LightingLogic lighting;
    lighting.begin(0, m2::defaultConfig());
    m6::CurtainLogic curtains;
    curtains.begin(0, m6::defaultConfig());
    m2::Outputs lightingOutput;
    m6::MotorOutputs motorOutput;
    dashboard::Snapshot snapshot = {};
    snapshot.firmware = "host-fixture-round5";
    snapshot.uptimeMs = 0x100000005ULL;
    snapshot.freeHeap = 123456;
    snapshot.freePsram = 654321;
    snapshot.sequence = 42;
    std::memcpy(snapshot.session, "0123456789abcdef0123456789abcdef", 33);
    std::memcpy(snapshot.ip, "192.168.10.20", 14);
    snapshot.networkState = "online";
    snapshot.connected = true;
    snapshot.epoch = 7;
    snapshot.hallway = hallway.status();
    snapshot.hallwayTimeout = hallway.timeoutMs();
    snapshot.hallwayHardware = false;
    snapshot.lighting = lighting.status();
    snapshot.lightingConfig = lighting.config();
    snapshot.lightingOutput = lightingOutput.status();
    snapshot.curtains = curtains.status();
    snapshot.motorOutput = motorOutput.status();
    return snapshot;
}
bool encode(const dashboard::Snapshot& snapshot, JsonDocument& document,
            char* output, std::size_t capacity) {
    const std::size_t bytes = encoder.encode(snapshot, output, capacity);
    return bytes > 0 && bytes < capacity && output[bytes] == '\0' &&
           !deserializeJson(document, output, bytes);
}
m2::Config calibratedLighting() {
    m2::Config config = m2::defaultConfig();
    config.pirWarmupMs = 0;
    config.calibrationConfirmed = true;
    return config;
}

bool schemaAndMetadataUseStableExactFields() {
    const dashboard::Snapshot snapshot = baseline();
    char output[dashboard::kStatusBytes];
    StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    const char* keys[] = {"schema", "session", "sequence", "system", "network", "e2", "m2", "m6", "results"};
    CHECK(doc.as<JsonObjectConst>().size() == 9);
    for (const char* key : keys) CHECK(doc.containsKey(key));
    CHECK(doc["schema"].as<unsigned>() == 1 && doc["sequence"].as<unsigned>() == 42);
    CHECK(text(doc["session"], snapshot.session));
    CHECK(doc["system"].as<JsonObjectConst>().size() == 8);
    CHECK(text(doc["system"]["firmware"], snapshot.firmware));
    CHECK(doc["system"]["uptime_ms"].as<std::uint64_t>() == 0x100000005ULL);
    CHECK(doc["system"]["free_heap"].as<unsigned>() == 123456);
    CHECK(doc["system"]["free_psram"].as<unsigned>() == 654321);
    CHECK(doc["network"].as<JsonObjectConst>().size() == 5);
    CHECK(doc["e2"].as<JsonObjectConst>().size() == 9);
    CHECK(doc["m2"].as<JsonObjectConst>().size() == 7);
    CHECK(doc["m6"].as<JsonObjectConst>().size() == 13);
    CHECK(doc["results"].is<JsonArrayConst>() && doc["results"].size() == 0);
    return true;
}
bool defaultHardwareAndUnavailableSensorsStayUnknown() {
    const dashboard::Snapshot snapshot = baseline();
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(!doc["system"]["hardware_ready"].as<bool>());
    CHECK(!doc["e2"]["hardware_enabled"].as<bool>() && !doc["e2"]["sensor_valid"].as<bool>());
    CHECK(doc["e2"]["motion"].isNull() && text(doc["e2"]["physical"], "unknown"));
    CHECK(doc["m2"]["pir"]["motion"].isNull() && doc["m2"]["ldr"]["raw"].isNull());
    CHECK(text(doc["m2"]["ldr"]["ambient"], "unknown"));
    CHECK(!doc["m2"]["physical"]["hardware_enabled"].as<bool>());
    CHECK(text(doc["m2"]["physical"]["relay1"], "unknown"));
    CHECK(text(doc["m2"]["physical"]["relay2"], "unknown"));
    CHECK(text(doc["m2"]["physical"]["strip"], "unknown"));
    CHECK(doc["m6"]["lux"].isNull());
    CHECK(doc["m6"]["limits"]["open"].isNull() && doc["m6"]["limits"]["closed"].isNull());
    CHECK(text(doc["m6"]["position"], "unknown"));
    CHECK(text(doc["m6"]["physical"]["state"], "unknown"));
    CHECK(!doc["m6"]["physical"]["hardware_enabled"].as<bool>());
    CHECK(doc["m6"]["physical"]["driver_implemented"].as<bool>());
    CHECK(doc["m6"]["physical"]["driver_compiled"].as<bool>() && !doc["m6"]["physical"]["qualified"].as<bool>());
    CHECK(text(doc["system"]["resource_arbiter"],"not_attached"));
    CHECK(doc["system"]["commissioning_schema"].as<unsigned>()==1 && !doc["system"]["physical_qualification_available"].as<bool>());
    CHECK(!doc["m6"]["physical"]["transmission_attempted"].as<bool>());
    CHECK(doc["m2"]["physical"]["last_gpio1"].isNull() && doc["m2"]["physical"]["last_gpio2"].isNull());
    CHECK(!doc["m2"]["physical"]["relay_transport_success"].as<bool>());
    CHECK(doc["m2"]["physical"]["rgb_pixels"].as<unsigned>()==7 && doc["m2"]["physical"]["rgb_payload_bytes"].as<unsigned>()==21);
    CHECK(text(doc["m2"]["physical"]["relay_interface"],"rbs16464_npn_sink"));
    CHECK(doc["m2"]["physical"]["module_input1_commanded"].isNull() && !doc["m2"]["physical"]["rgb_revision_qualified"].as<bool>());
    return true;
}
bool connectedAndDisconnectedNetworkStateAreDistinct() {
    dashboard::Snapshot snapshot = baseline();
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(doc["network"]["connected"].as<bool>());
    CHECK(text(doc["network"]["ip"], "192.168.10.20"));
    CHECK(doc["network"]["epoch"].as<unsigned>() == 7);
    snapshot.connected = false; snapshot.networkState = "backoff"; snapshot.retryMs = 2500;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(!doc["network"]["connected"].as<bool>() && doc["network"]["ip"].isNull());
    CHECK(text(doc["network"]["state"], "backoff") && doc["network"]["retry_ms"].as<unsigned>() == 2500);
    return true;
}
bool e2FalseMotionAndWarmupAreDifferentFromUnavailable() {
    dashboard::Snapshot snapshot = baseline();
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    snapshot.hallwayHardware = true;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(doc["e2"]["motion"].is<bool>() && !doc["e2"]["motion"].as<bool>());
    CHECK(doc["e2"]["sensor_valid"].as<bool>() && doc["e2"]["sensor_available"].as<bool>());
    e2::HallwayLogic hallway;
    CHECK(hallway.begin(0, {10000, 60000}));
    snapshot.hallway = hallway.status();
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(text(doc["e2"]["phase"], "warming_up"));
    CHECK(doc["e2"]["sensor_available"].as<bool>() && !doc["e2"]["sensor_valid"].as<bool>());
    CHECK(doc["e2"]["motion"].isNull());
    return true;
}
bool e2DisabledHardwareCannotBecomeMeasuredMotion() {
    dashboard::Snapshot snapshot = baseline();
    e2::HallwayLogic hallway; CHECK(hallway.begin(0, {10000, 0})); hallway.update(1, true);
    snapshot.hallway = hallway.status();
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(doc["e2"]["light_logical"].as<bool>() && doc["e2"]["motion"].isNull());
    CHECK(text(doc["e2"]["physical"], "unknown"));
    return true;
}
bool m2ValidFalseMotionAndRawZeroRemainMeasurements() {
    dashboard::Snapshot snapshot = baseline();
    m2::LightingLogic lighting;
    CHECK(lighting.begin(0, calibratedLighting()));
    lighting.ingestSensors(1, {true, false, true, 0});
    snapshot.lighting = lighting.status(); snapshot.lightingConfig = lighting.config();
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(doc["m2"]["pir"]["valid"].as<bool>() && doc["m2"]["pir"]["motion"].is<bool>());
    CHECK(!doc["m2"]["pir"]["motion"].as<bool>());
    CHECK(doc["m2"]["ldr"]["raw"].is<int>() && doc["m2"]["ldr"]["raw"].as<int>() == 0);
    CHECK(text(doc["m2"]["ldr"]["ambient"], "bright") && doc["m2"]["ldr"]["calibrated"].as<bool>());
    return true;
}
bool m2UncalibratedAndUnavailableSamplesDoNotLeakRawAsValid() {
    dashboard::Snapshot snapshot = baseline();
    m2::LightingLogic lighting; CHECK(lighting.begin(0, m2::defaultConfig()));
    lighting.ingestSensors(60000, {true, true, true, 3000});
    snapshot.lighting = lighting.status(); snapshot.lightingConfig = lighting.config();
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(doc["m2"]["ldr"]["available"].as<bool>() && !doc["m2"]["ldr"]["valid"].as<bool>());
    CHECK(doc["m2"]["ldr"]["raw"].isNull() && text(doc["m2"]["ldr"]["ambient"], "unknown"));
    CHECK(!doc["m2"]["ldr"]["calibrated"].as<bool>());
    lighting.ingestSensors(60001, {false, true, false, 0}); snapshot.lighting = lighting.status();
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(doc["m2"]["pir"]["motion"].isNull() && doc["m2"]["ldr"]["raw"].isNull());
    return true;
}
bool m2RequestedComputedAndPhysicalPlanesStaySeparate() {
    dashboard::Snapshot snapshot = baseline();
    m2::LightingLogic lighting; CHECK(lighting.begin(0, calibratedLighting()));
    CHECK(lighting.setMode(m2::Mode::Automatic));
    lighting.ingestSensors(1, {true, true, true, 3000});
    CHECK(!lighting.status().requestedManual.relay1On && lighting.status().computed.relay1On);
    m2::Outputs output; output.apply(lighting.status().computed);
    snapshot.lighting = lighting.status(); snapshot.lightingConfig = lighting.config();
    snapshot.lightingOutput = output.status();
    char buffer[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, buffer, sizeof(buffer)));
    CHECK(!doc["m2"]["requested"]["relay1"].as<bool>() && doc["m2"]["computed"]["relay1"].as<bool>());
    CHECK(text(doc["m2"]["physical"]["relay1"], "unknown"));
    CHECK(!doc["m2"]["physical"]["feedback_available"].as<bool>());
    return true;
}
bool outputEnumsWithoutFeedbackStillRemainUnknown() {
    dashboard::Snapshot snapshot = baseline();
    snapshot.lightingOutput.relay1 = m2::PhysicalState::On;
    snapshot.lightingOutput.relay2 = m2::PhysicalState::Off;
    snapshot.lightingOutput.strip = m2::PhysicalState::On;
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(text(doc["m2"]["physical"]["relay1"], "unknown"));
    CHECK(text(doc["m2"]["physical"]["relay2"], "unknown"));
    CHECK(text(doc["m2"]["physical"]["strip"], "unknown"));
    snapshot.lightingOutput.physicalFeedbackAvailable = true;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(text(doc["m2"]["physical"]["relay1"], "on"));
    CHECK(text(doc["m2"]["physical"]["relay2"], "off"));
    return true;
}
bool missingFeedbackCannotTurnOffRequestsIntoPhysicalOff() {
    dashboard::Snapshot snapshot = baseline();
    snapshot.lightingOutput.relay1 = m2::PhysicalState::Off;
    snapshot.lightingOutput.relay2 = m2::PhysicalState::Off;
    snapshot.lightingOutput.strip = m2::PhysicalState::Off;
    snapshot.lightingOutput.physicalFeedbackAvailable = false;
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(text(doc["m2"]["physical"]["relay1"], "unknown"));
    CHECK(text(doc["m2"]["physical"]["relay2"], "unknown"));
    CHECK(text(doc["m2"]["physical"]["strip"], "unknown"));
    CHECK(!doc["m2"]["physical"]["feedback_available"].as<bool>());
    return true;
}
bool m6GenuineZeroLuxDiffersFromStaleAndUnavailable() {
    dashboard::Snapshot snapshot = baseline();
    m6::CurtainLogic curtains; CHECK(curtains.begin(0, m6::defaultConfig()));
    curtains.ingestLight(1, {true, true, true, 0.0F}); snapshot.curtains = curtains.status();
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(!doc["m6"]["lux"].isNull() && doc["m6"]["lux"].as<float>() == 0.0F);
    CHECK(doc["m6"]["light"]["valid"].as<bool>() && doc["m6"]["light"]["fresh"].as<bool>());
    curtains.tick(3001); snapshot.curtains = curtains.status();
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(doc["m6"]["lux"].isNull() && !doc["m6"]["light"]["fresh"].as<bool>());
    curtains.ingestLight(3002, {false, false, false, 0.0F}); snapshot.curtains = curtains.status();
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(doc["m6"]["lux"].isNull() && !doc["m6"]["light"]["available"].as<bool>());
    return true;
}
bool nonfiniteAndNegativeLuxCannotSerializeAsMeasurements() {
    dashboard::Snapshot snapshot = baseline();
    const float bad[] = {std::numeric_limits<float>::quiet_NaN(),
        std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(), -1.0F};
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    for (float lux : bad) {
        snapshot.curtains.light = {true, true, true, lux};
        CHECK(encode(snapshot, doc, output, sizeof(output)));
        CHECK(doc["m6"]["lux"].isNull());
    }
    return true;
}
bool m6FalseLimitsAndConfirmedEndpointsKeepEvidenceMeaning() {
    dashboard::Snapshot snapshot = baseline();
    m6::CurtainLogic curtains; CHECK(curtains.begin(0, m6::defaultConfig()));
    curtains.ingestLimits(0, {true, true, true, false, false, true, m6::Endpoint::Neither});
    snapshot.curtains = curtains.status();
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(doc["m6"]["limits"]["open"].is<bool>() && !doc["m6"]["limits"]["open"].as<bool>());
    CHECK(doc["m6"]["limits"]["closed"].is<bool>() && !doc["m6"]["limits"]["closed"].as<bool>());
    CHECK(text(doc["m6"]["limits"]["endpoint"], "neither") && text(doc["m6"]["position"], "unknown"));
    curtains.ingestLimits(1, {true, true, true, true, false, true, m6::Endpoint::Open}); snapshot.curtains = curtains.status();
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(text(doc["m6"]["position"], "open") && text(doc["m6"]["limits"]["endpoint"], "open"));
    return true;
}
bool staleOrUnqualifiedEndpointCannotRemainKnown() {
    dashboard::Snapshot snapshot = baseline();
    m6::CurtainLogic curtains; CHECK(curtains.begin(0, m6::defaultConfig()));
    curtains.ingestLimits(0, {true, true, true, false, true, true, m6::Endpoint::Closed});
    snapshot.curtains = curtains.status();
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(text(doc["m6"]["position"], "closed"));
    snapshot.curtains.limits.fresh = false;  // Defend against stale cached evidence.
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(text(doc["m6"]["position"], "unknown"));
    CHECK(text(doc["m6"]["limits"]["endpoint"], "unknown"));
    CHECK(doc["m6"]["limits"]["open"].isNull() && doc["m6"]["limits"]["closed"].isNull());
    snapshot.curtains.limits.fresh = true;
    snapshot.curtains.limits.valid = false;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(text(doc["m6"]["position"], "unknown") && text(doc["m6"]["limits"]["endpoint"], "unknown"));
    snapshot.curtains.limits.valid = true;
    snapshot.curtains.limits.debounced = false;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(text(doc["m6"]["position"], "unknown") && text(doc["m6"]["limits"]["endpoint"], "unknown"));
    return true;
}
bool m6LogicalMotorNeverImpliesPhysicalMovement() {
    dashboard::Snapshot snapshot = baseline();
    m6::Config config = m6::defaultConfig(); config.directionVerified = true;
    m6::CurtainLogic curtains; CHECK(curtains.begin(0, config));
    curtains.ingestLimits(0, {true, true, true, false, true, true, m6::Endpoint::Closed});
    curtains.setDriverAvailable(0, true); curtains.bindMovementPermission(&testMovementPermission());
    CHECK(curtains.command(0, m6::Command::Open) == m6::Result::Accepted);
    m6::StepPlanner planner; planner.begin(0); planner.update(0, curtains.status().motor);
    planner.update(3, curtains.status().motor);
    m6::MotorOutputs output; output.apply(planner.status());
    snapshot.curtains = curtains.status(); snapshot.motorOutput = output.status();
    char buffer[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, buffer, sizeof(buffer)));
    CHECK(doc["m6"]["motor"]["energize"].as<bool>() && text(doc["m6"]["motor"]["direction"], "opening"));
    CHECK(text(doc["m6"]["position"], "unknown") && text(doc["m6"]["physical"]["state"], "unknown"));
    CHECK(!doc["m6"]["physical"]["transmission_attempted"].as<bool>());
    CHECK(doc["m2"]["physical"]["last_gpio1"].isNull() && doc["m2"]["physical"]["last_gpio2"].isNull());
    CHECK(!doc["m2"]["physical"]["relay_transport_success"].as<bool>());
    CHECK(doc["m2"]["physical"]["rgb_pixels"].as<unsigned>()==7 && doc["m2"]["physical"]["rgb_payload_bytes"].as<unsigned>()==21);
    CHECK(text(doc["m2"]["physical"]["relay_interface"],"rbs16464_npn_sink"));
    CHECK(doc["m2"]["physical"]["module_input1_commanded"].isNull() && !doc["m2"]["physical"]["rgb_revision_qualified"].as<bool>());
    CHECK(!doc["system"]["hardware_ready"].as<bool>());
    return true;
}
bool m6AllStatesFaultsAndReasonsHaveStableNames() {
    const char* states[] = {"unknown_position", "open", "closed", "opening", "closing", "stopped", "homing", "fault"};
    const char* faults[] = {"none", "invalid_limits", "contradictory_limits", "limits_lost", "driver_lost",
        "motion_timeout", "homing_timeout", "step_budget_exceeded", "unexpected_limit"};
    const char* reasons[] = {"none", "uninitialized", "invalid_configuration", "invalid_command", "wrong_mode",
        "fault_latched", "limits_unavailable", "limits_unsettled", "driver_unavailable", "direction_unverified",
        "homing_direction_unconfigured", "home_required", "requires_settling", "cooldown", "stop_hold",
        "light_unavailable", "clock_unverified", "invalid_schedule", "stale_schedule", "duplicate_schedule"};
    dashboard::Snapshot snapshot = baseline();
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    for (unsigned index = 0; index < sizeof(states) / sizeof(states[0]); ++index) {
        snapshot.curtains.state = static_cast<m6::State>(index);
        CHECK(encode(snapshot, doc, output, sizeof(output)) && text(doc["m6"]["state"], states[index]));
    }
    for (unsigned index = 0; index < sizeof(faults) / sizeof(faults[0]); ++index) {
        snapshot.curtains.fault = static_cast<m6::Fault>(index);
        CHECK(encode(snapshot, doc, output, sizeof(output)) && text(doc["m6"]["fault"], faults[index]));
    }
    for (unsigned index = 0; index < sizeof(reasons) / sizeof(reasons[0]); ++index) {
        snapshot.curtains.blockReason = static_cast<m6::BlockReason>(index);
        snapshot.curtains.lastReject = static_cast<m6::BlockReason>(index);
        CHECK(encode(snapshot, doc, output, sizeof(output)));
        CHECK(text(doc["m6"]["reason"], reasons[index]) && text(doc["m6"]["last_rejection"], reasons[index]));
    }
    return true;
}
bool eightProductionOutcomesSerializeInOrder() {
    dashboard::Snapshot snapshot = baseline();
    dashboard::CommandQueue queue; queue.connection(7, true);
    for (std::uint32_t index = 0; index < 8; ++index) {
        std::uint32_t id;
        CHECK(queue.enqueue(index, {dashboard::Action::M2Brightness, 42, 0, 0}, id) == dashboard::EnqueueResult::Queued);
        dashboard::Pending pending; CHECK(queue.take(index, pending));
        queue.finish(pending, {"accepted", "controller_accepted"});
    }
    snapshot.outcomeCount = queue.outcomeCount();
    for (std::size_t index = 0; index < snapshot.outcomeCount; ++index) snapshot.outcomes[index] = queue.outcome(index);
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(doc["results"].size() == 8);
    for (unsigned index = 0; index < 8; ++index) {
        CHECK(doc["results"][index]["id"].as<unsigned>() == index + 1U);
        CHECK(doc["results"][index].as<JsonObjectConst>().size() == 4);
        CHECK(text(doc["results"][index]["feature"], "m2"));
        CHECK(text(doc["results"][index]["result"], "accepted"));
        CHECK(text(doc["results"][index]["reason"], "controller_accepted"));
    }
    snapshot.outcomeCount = 9;
    CHECK(encoder.encode(snapshot, output, sizeof(output)) == 0);
    return true;
}
bool exactOutputCapacityAndTinyBuffersFailWithoutOverflow() {
    const dashboard::Snapshot snapshot = baseline();
    char output[dashboard::kStatusBytes];
    const std::size_t bytes = encoder.encode(snapshot, output, sizeof(output));
    CHECK(bytes > 0 && bytes + 2 < sizeof(output));
    char exact[dashboard::kStatusBytes]; std::memset(exact, 'Z', sizeof(exact));
    CHECK(encoder.encode(snapshot, exact, bytes + 1) == bytes);
    CHECK(exact[bytes] == '\0' && exact[bytes + 1] == 'Z');
    std::memset(exact, 'Z', sizeof(exact));
    CHECK(encoder.encode(snapshot, exact, bytes) == 0);
    CHECK(exact[0] == '\0' && exact[bytes] == 'Z');
    char tiny[] = {'A', 'B', 'C', 'D'};
    CHECK(encoder.encode(snapshot, tiny + 1, 1) == 0);
    CHECK(tiny[0] == 'A' && tiny[1] == '\0' && tiny[2] == 'C' && tiny[3] == 'D');
    CHECK(encoder.encode(snapshot, tiny, 0) == 0 && tiny[0] == 'A');
    CHECK(encoder.encode(snapshot, nullptr, 100) == 0);
    return true;
}
bool reusedEncoderDoesNotRetainPriorSnapshotData() {
    dashboard::Snapshot snapshot = baseline();
    snapshot.outcomeCount = 1;
    snapshot.outcomes[0] = {77, "m6", "rejected", "fault_latched"};
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, output, sizeof(output)) && doc["results"].size() == 1);
    snapshot = baseline();
    snapshot.connected = false;
    snapshot.sequence = 43;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(doc["results"].size() == 0 && doc["network"]["ip"].isNull());
    CHECK(doc["sequence"].as<unsigned>() == 43);
    CHECK(std::strstr(output, "fault_latched") == nullptr);
    return true;
}
bool statusContainsNoCredentialFieldsAndEscapesMetadata() {
    dashboard::Snapshot snapshot = baseline(); snapshot.firmware = "build\"name\nline";
    char output[dashboard::kStatusBytes]; StaticJsonDocument<8192> doc;
    CHECK(encode(snapshot, doc, output, sizeof(output)));
    CHECK(text(doc["system"]["firmware"], snapshot.firmware));
    const char* forbidden[] = {"password", "ssid", "authorization", "bearer", "api_token", "credentials"};
    for (const char* word : forbidden) CHECK(std::strstr(output, word) == nullptr);
    CHECK(!doc.containsKey("token") && !doc["system"].containsKey("token"));
    return true;
}
}  // namespace

int main() {
    struct TestCase { const char* name; bool (*run)(); };
    const TestCase tests[] = {
        {"exact schema and 64-bit system metadata", schemaAndMetadataUseStableExactFields},
        {"default hardware and unavailable samples remain unknown", defaultHardwareAndUnavailableSensorsStayUnknown},
        {"network IP is null while disconnected", connectedAndDisconnectedNetworkStateAreDistinct},
        {"E2 valid false motion differs from warmup and missing data", e2FalseMotionAndWarmupAreDifferentFromUnavailable},
        {"disabled E2 cannot report measured motion", e2DisabledHardwareCannotBecomeMeasuredMotion},
        {"M2 valid false motion and raw zero remain measurements", m2ValidFalseMotionAndRawZeroRemainMeasurements},
        {"uncalibrated and unavailable M2 data stays invalid", m2UncalibratedAndUnavailableSamplesDoNotLeakRawAsValid},
        {"requested computed and physical lighting stay separate", m2RequestedComputedAndPhysicalPlanesStaySeparate},
        {"output enums require actual feedback before known state", outputEnumsWithoutFeedbackStillRemainUnknown},
        {"missing feedback cannot report physical OFF", missingFeedbackCannotTurnOffRequestsIntoPhysicalOff},
        {"M6 zero lux differs from stale and unavailable", m6GenuineZeroLuxDiffersFromStaleAndUnavailable},
        {"nonfinite and negative lux never serialize as measured", nonfiniteAndNegativeLuxCannotSerializeAsMeasurements},
        {"false limits and endpoint evidence preserve meaning", m6FalseLimitsAndConfirmedEndpointsKeepEvidenceMeaning},
        {"stale or unqualified endpoint cannot remain known", staleOrUnqualifiedEndpointCannotRemainKnown},
        {"logical motor intent never implies physical movement", m6LogicalMotorNeverImpliesPhysicalMovement},
        {"all M6 states faults and reasons have stable names", m6AllStatesFaultsAndReasonsHaveStableNames},
        {"eight production outcomes serialize in order", eightProductionOutcomesSerializeInOrder},
        {"exact and tiny output buffers remain bounded", exactOutputCapacityAndTinyBuffersFailWithoutOverflow},
        {"reused encoder clears previous snapshot data", reusedEncoderDoesNotRetainPriorSnapshotData},
        {"status has no credentials and escapes metadata", statusContainsNoCredentialFieldsAndEscapesMetadata},
    };
    unsigned passed = 0;
    unsigned failed = 0;
    for (const TestCase& test : tests) {
        const bool ok = test.run();
        std::printf("%s: %s\n", ok ? "PASS" : "FAIL", test.name);
        if (ok) ++passed;
        else ++failed;
    }
    std::printf("Network status results: %u passed, %u failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
