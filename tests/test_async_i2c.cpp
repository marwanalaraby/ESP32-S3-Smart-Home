#include "production_test_fakes.h"
#include "../src/features/m6_curtains/m6_logic.h"
#include <cstdio>
#include <cmath>
namespace {
unsigned passed = 0, failed = 0;
void check(bool v, const char *s) {
    std::printf("%s: %s\n", v ? "PASS" : "FAIL", s);
    if (v)
        ++passed;
    else
        ++failed;
}
} // namespace
int main() {
    using namespace hardware;
    auto q = syntheticProfile();
    m6::LightFrame f;
    std::uint32_t at = 0;
    {
        I2cFake io;
        AsyncBh1750 b;
        b.begin(0, &io, false, q);
        b.poll(0, f, at);
        check(!io.begins && !io.submits && !f.available,
              "disabled async acquisition calls no physical transport");
    }
    {
        I2cFake io;
        AsyncBh1750 b;
        check(!b.begin(0, &io, true, uncommissioned()) && !io.begins,
              "unknown sensor qualification denies Wire worker startup");
    }
    {
        I2cFake io;
        AsyncBh1750 b;
        io.startOk = false;
        check(!b.begin(0, &io, true, q),
              "I2C worker creation failure leaves unavailable acquisition");
    }
    {
        I2cFake io;
        AsyncBh1750 b;
        b.begin(0, &io, true, q);
        b.poll(0, f, at);
        check(io.job.action.kind == m6::BhActionKind::BeginBus,
              "exclusive async first action initializes bus");
        const unsigned expected[] = {1, 7, 0x42, 0x65, 0x20};
        for (unsigned i = 1; i <= 6; ++i) {
            io.done(i);
            b.poll(i, f, at);
            if (i <= 5)
                check(io.job.action.command == expected[i - 1],
                      "real BH1750 protocol retains power/reset/MTreg/one-time commands");
        }
        const auto count = io.submits;
        b.poll(185, f, at);
        check(io.submits == count, "conversion wait remains nonblocking180ms");
        b.poll(186, f, at);
        check(io.job.action.kind == m6::BhActionKind::ReadSample,
              "one outstanding two-byte read after conversion");
        io.done(187, true, 120);
        check(b.poll(190, f, at) && f.available && f.valid && std::fabs(f.lux - 100.0F) < 0.001F &&
                  at == 187,
              "valid lux retains worker completiontime rather than dequeue190");
    }
    {
        I2cFake io;
        AsyncBh1750 b;
        b.begin(0, &io, true, q);
        b.poll(0, f, at);
        for (unsigned i = 1; i <= 6; ++i) {
            io.done(i);
            b.poll(i, f, at);
        }
        b.poll(186, f, at);
        io.done(187, true, 0);
        check(b.poll(187, f, at) && f.valid && f.lux == 0, "zero lux is a valid measurement");
    }
    {
        I2cFake io;
        AsyncBh1750 b;
        b.begin(0, &io, true, q);
        b.poll(0, f, at);
        for (unsigned i = 1; i <= 6; ++i) {
            io.done(i);
            b.poll(i, f, at);
        }
        b.poll(186, f, at);
        io.done(187, true, 0xffff);
        check(b.poll(187, f, at) && !f.valid && b.status().error == m6::BhError::Saturation,
              "saturated two-byte sample invalidates evidence");
    }
    {
        I2cFake io;
        AsyncBh1750 b;
        b.begin(0, &io, true, q);
        b.poll(0, f, at);
        io.done(1, false);
        check(b.poll(1, f, at) && !f.valid && b.status().error == m6::BhError::Initialization,
              "transport NACK/shortread/initfailure invalidates protocol");
        const auto n = io.submits;
        b.poll(1000, f, at);
        check(io.submits == n, "failed operation obeys retry backoff");
        b.poll(1001, f, at);
        check(io.submits == n + 1, "quiescent failed acquisition retries after backoff");
    }
    {
        I2cFake io;
        AsyncBh1750 b;
        b.begin(0, &io, true, q);
        b.poll(0, f, at);
        io.done(1);
        ++io.reply.generation;
        b.poll(1, f, at);
        check(b.outstanding() && io.submits == 1,
              "foreign generation cannot release live I2C request");
        b.poll(25, f, at);
        check(b.status().error == m6::BhError::CompletionTimeout && b.outstanding(),
              "timeout invalidates sample but never assumes hung call stopped");
        io.done(30);
        b.poll(30, f, at);
        check(!b.outstanding() && !f.valid,
              "late matching quiescence releases bus without fresh data");
        b.poll(1029, f, at);
        check(io.submits == 1, "late response starts a new bounded recovery wait");
        b.poll(1030, f, at);
        check(io.submits == 2, "recovery permitted only after late-call quiescence and backoff");
    }
    {
        I2cFake io;
        io.submitOk = false;
        AsyncBh1750 b;
        b.begin(0, &io, true, q);
        b.poll(0, f, at);
        check(!b.outstanding() && !f.valid,
              "queue exhaustion fails a definitive undelivered action");
    }
    {
        I2cFake io;
        AsyncBh1750 b;
        b.begin(0, &io, true, q);
        b.poll(0, f, at);
        check(!b.begin(1, &io, true, q) && b.quarantined() && io.submits == 1,
              "restart cannot race or replace a still-running Wire call");
    }
    {
        I2cFake io;
        AsyncBh1750 b;
        b.begin(0, &io, true, q);
        b.poll(0, f, at);
        ResourceArbiter a;
        a.begin(1, 0);
        a.bootComplete(1, true);
        m6::CurtainLogic c;
        auto config = m6::defaultConfig();
        config.directionVerified = true;
        c.begin(0, config);
        c.bindMovementPermission(&a);
        c.ingestLimits(0, {true, true, true, false, true, true, m6::Endpoint::Closed});
        c.setDriverAvailable(0, true);
        check(c.command(0, m6::Command::Open) == m6::Result::Accepted,
              "synthetic controller starts with independent motion lease");
        for (unsigned now = 1; now <= 100; ++now) {
            b.poll(now, f, at);
            c.ingestLimits(now, {true, true, true, false, false, true, m6::Endpoint::Neither});
            c.tick(now);
            if (now == 20)
                c.command(now, m6::Command::Stop);
        }
        check(b.outstanding() && io.submits == 1 && !c.status().motor.energize &&
                  c.status().stopHold,
              "hung I2C mailbox never blocks actual controller STOP or repeated limit polling");
    }
    {
        ResourceArbiter a;
        a.begin(1, 0);
        a.bootComplete(1, true);
        m6::CurtainLogic c;
        auto config = m6::defaultConfig();
        config.directionVerified = true;
        c.begin(0, config);
        c.bindMovementPermission(&a);
        c.setDriverAvailable(0, true);
        c.ingestLimits(190, {true, true, true, false, true, true, m6::Endpoint::Closed});
        c.ingestLight(190, 187, {true, true, true, 100.0F});
        check(c.status().fault == m6::Fault::None && c.status().limits.fresh,
              "past acquisition timestamp never rewinds current limit/control time");
        c.ingestLimits(4000, {true, true, true, false, true, true, m6::Endpoint::Closed});
        c.ingestLight(4000, 187, {true, true, true, 100.0F});
        check(!c.status().light.fresh,
              "old acquired evidence cannot be retimestamped as fresh on dequeue");
    }
    {
        I2cFake io;
        AsyncBh1750 b;
        b.begin(0, &io, true, q);
        b.poll(0, f, at);
        io.done(1000);
        check(b.poll(1, f, at) && !f.valid,
              "future/corrupt completiontime invalidates immediately instead of refreshing data");
    }
    {
        I2cFake io;
        AsyncBh1750 b;
        b.begin(0, &io, true, q);
        b.poll(0, f, at);
        for (unsigned t = 1; t <= 6; ++t) {
            io.done(t);
            b.poll(t, f, at);
        }
        b.poll(186, f, at);
        io.done(187, false);
        check(b.poll(187, f, at) && !f.valid && b.status().error == m6::BhError::Read,
              "NACK or short physical read invalidates asynchronous light evidence");
    }
    std::printf("Async I2C results: %u passed, %u failed\n", passed, failed);
    return failed ? 1 : 0;
}
