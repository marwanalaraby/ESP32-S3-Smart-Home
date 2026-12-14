#include <cstdint>
#include <cstdio>
#include <cmath>
#include "m6_bh1750.h"

namespace {
#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); return false; } } while (false)
bool start(m6::Bh1750Protocol& p, std::uint32_t t) {
    if (!p.begin(t, m6::defaultBhConfig(), true)) return false;
    if (p.next(t).kind != m6::BhActionKind::BeginBus || !p.complete(t, true)) return false;
    const unsigned commands[] = {1, 7, 0x42, 0x65, 0x20};
    for (unsigned command : commands) {
        const m6::BhAction a = p.next(t);
        if (a.kind != m6::BhActionKind::WriteCommand || a.command != command || !p.complete(t, true)) return false;
    }
    return true;
}
bool disabledHasNoActions() {
    m6::Bh1750Protocol p;
    CHECK(p.next(0).kind == m6::BhActionKind::None);
    CHECK(p.begin(0, m6::defaultBhConfig(), false));
    CHECK(p.next(100000).kind == m6::BhActionKind::None);
    CHECK(!p.complete(100000, true));
    m6::LightFrame f;
    CHECK(p.takeFrame(f) && !f.available && !f.valid);
    CHECK(!p.takeFrame(f));
    CHECK(!p.status().initialized);
    return true;
}
bool exactSequenceAndConversion() {
    m6::Bh1750Protocol p;
    CHECK(start(p, 0));
    CHECK(p.status().initialized);
    CHECK(p.next(179).kind == m6::BhActionKind::None);
    CHECK(p.next(180).kind == m6::BhActionKind::ReadSample);
    CHECK(p.complete(180, true, 120));
    m6::LightFrame f;
    CHECK(p.takeFrame(f) && f.available && f.valid && std::fabs(f.lux - 100.0F) < 0.001F);
    CHECK(p.next(1179).kind == m6::BhActionKind::None);
    CHECK(p.next(1180).command == 0x20);
    CHECK(p.complete(1180, true));
    CHECK(p.next(1360).kind == m6::BhActionKind::ReadSample);
    return true;
}
bool zeroIsDarknessNotFailure() {
    m6::Bh1750Protocol p;
    CHECK(start(p, 0));
    CHECK(p.next(180).kind == m6::BhActionKind::ReadSample);
    CHECK(p.complete(180, true, 0));
    m6::LightFrame f;
    CHECK(p.takeFrame(f) && f.valid && f.lux == 0.0F);
    return true;
}
bool saturationInvalidates() {
    m6::Bh1750Protocol p;
    CHECK(start(p, 0));
    CHECK(p.next(180).kind == m6::BhActionKind::ReadSample);
    CHECK(p.complete(180, true, 0xffff));
    m6::LightFrame f;
    CHECK(p.takeFrame(f) && f.available && !f.valid);
    CHECK(p.status().error == m6::BhError::Saturation && !p.status().initialized);
    return true;
}
bool initializationFailureAndRetry() {
    m6::Bh1750Protocol p;
    CHECK(p.begin(0, m6::defaultBhConfig(), true));
    CHECK(p.next(0).kind == m6::BhActionKind::BeginBus);
    CHECK(p.complete(0, false));
    CHECK(p.status().error == m6::BhError::Initialization);
    CHECK(p.next(999).kind == m6::BhActionKind::None);
    CHECK(p.next(1000).kind == m6::BhActionKind::BeginBus);
    CHECK(p.complete(1000, true));
    CHECK(p.next(1000).command == 1);
    return true;
}
bool writeAndReadFailures() {
    m6::Bh1750Protocol p;
    CHECK(p.begin(0, m6::defaultBhConfig(), true));
    p.next(0); p.complete(0, true);
    CHECK(p.next(0).kind == m6::BhActionKind::WriteCommand);
    CHECK(p.complete(0, false) && p.status().error == m6::BhError::Write);
    CHECK(start(p, 1000));
    CHECK(p.next(1180).kind == m6::BhActionKind::ReadSample);
    CHECK(p.complete(1180, false) && p.status().error == m6::BhError::Read);
    m6::LightFrame f;
    CHECK(p.takeFrame(f) && !f.valid && !f.available);
    return true;
}
bool oneActionAndLostCompletionDeadline() {
    m6::Bh1750Protocol p;
    CHECK(p.begin(0, m6::defaultBhConfig(), true));
    CHECK(p.next(0).kind == m6::BhActionKind::BeginBus);
    CHECK(p.next(24).kind == m6::BhActionKind::None);
    CHECK(p.next(25).kind == m6::BhActionKind::None);
    CHECK(p.status().error == m6::BhError::CompletionTimeout);
    CHECK(!p.complete(25, true));
    CHECK(p.next(1025).kind == m6::BhActionKind::BeginBus);
    return true;
}
bool lateCompletionRejected() {
    m6::Bh1750Protocol p;
    CHECK(p.begin(0, m6::defaultBhConfig(), true));
    p.next(0);
    CHECK(!p.complete(25, true));
    CHECK(!p.status().initialized && p.status().error == m6::BhError::CompletionTimeout);
    return true;
}
bool rolloverConversionAndRetry() {
    m6::Bh1750Protocol p;
    const std::uint32_t t = UINT32_MAX - 100U;
    CHECK(start(p, t));
    CHECK(p.next(t + 179U).kind == m6::BhActionKind::None);
    CHECK(p.next(t + 180U).kind == m6::BhActionKind::ReadSample);
    CHECK(p.complete(t + 180U, false));
    CHECK(p.next(t + 1179U).kind == m6::BhActionKind::None);
    CHECK(p.next(t + 1180U).kind == m6::BhActionKind::BeginBus);
    return true;
}
bool invalidConfigAndReinitialize() {
    m6::Bh1750Protocol p;
    const m6::BhConfig invalid[] = {{0,180,1000,25},{1000,179,1000,25},
        {1000,180,0,25},{1000,180,1000,0},{0x80000000U,180,1000,25}};
    for (const m6::BhConfig& c : invalid) {
        CHECK(!p.begin(0,c,true));
        CHECK(p.next(1000).kind == m6::BhActionKind::None);
    }
    CHECK(start(p, 0));
    CHECK(p.begin(1, m6::defaultBhConfig(), false));
    CHECK(!p.status().initialized && p.next(1000).kind == m6::BhActionKind::None);
    return true;
}
struct Test { const char* name; bool (*run)(); };
}
int main() {
    const Test tests[] = {
        {"disabled BH acquisition never requests hardware", disabledHasNoActions},
        {"BH initialization opcodes and exact conversion/sample waits", exactSequenceAndConversion},
        {"BH zero lux is valid darkness", zeroIsDarknessNotFailure},
        {"BH saturation invalidates rather than becoming darkness", saturationInvalidates},
        {"BH initialization failure retries after bounded backoff", initializationFailureAndRetry},
        {"BH write/short-read failures publish invalid data", writeAndReadFailures},
        {"BH one pending action and lost-completion timeout", oneActionAndLostCompletionDeadline},
        {"BH late completion cannot publish valid data", lateCompletionRejected},
        {"BH conversion and retry across timer rollover", rolloverConversionAndRetry},
        {"BH invalid configuration and reinitialization inhibit", invalidConfigAndReinitialize}
    };
    unsigned passed = 0;
    for (const Test& t : tests) { const bool ok = t.run(); std::printf("%s: %s\n", ok?"PASS":"FAIL", t.name); if(ok) ++passed; }
    const unsigned count = static_cast<unsigned>(sizeof(tests)/sizeof(tests[0]));
    std::printf("M6 BH1750 results: %u passed, %u failed\n", passed, count-passed);
    return passed == count ? 0 : 1;
}
