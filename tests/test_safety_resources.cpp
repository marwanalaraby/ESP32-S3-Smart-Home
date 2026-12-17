#include "../src/hardware/storage_handoff.h"
#include "../src/features/m6_curtains/m6_logic.h"
#include <cstdio>
namespace {
unsigned passed = 0, failed = 0;
void check(bool v, const char *s) {
    std::printf("%s: %s\n", v ? "PASS" : "FAIL", s);
    if (v)
        ++passed;
    else
        ++failed;
}
void core(m6::CurtainLogic &c, hardware::ResourceArbiter *a,
          m6::Endpoint p = m6::Endpoint::Closed) {
    auto config = m6::defaultConfig();
    config.directionVerified = true;
    config.homingDirection = m6::Direction::Closing;
    c.begin(0, config);
    if (a)
        c.bindMovementPermission(a);
    c.setDriverAvailable(0, true);
    c.ingestLimits(0,
                   {true, true, true, p == m6::Endpoint::Open, p == m6::Endpoint::Closed, true, p});
}
} // namespace
int main() {
    using namespace hardware;
    {
        ResourceArbiter a;
        Lease x;
        check(!a.acquire(Resource::Flash, 0, x) && !a.acquireMotion(0),
              "startup without boot acknowledgment denies all resources");
        a.begin(3, 0);
        check(!a.bootComplete(2, true) && !a.bootComplete(3, false),
              "boot ack validates generation and quiescence");
        check(a.bootComplete(3, true), "matching boot acknowledgment opens idle resource");
    }
    {
        m6::CurtainLogic c;
        core(c, nullptr);
        check(c.command(0, m6::Command::Open) == m6::Result::Rejected && !c.status().motor.energize,
              "missing permission port denies pure controller movement by default");
    }
    for (unsigned source = 0; source < 7; ++source) {
        ResourceArbiter a;
        a.begin(1, 0);
        a.bootComplete(1, true);
        StorageHandoff h;
        h.reserve(a, 7, 0);
        m6::CurtainLogic c;
        core(c, &a,
             source == 1 || source == 3 || source == 5 ? m6::Endpoint::Open : m6::Endpoint::Closed);
        m6::Result result = m6::Result::Rejected;
        if (source < 2)
            result = c.command(0, source ? m6::Command::Close : m6::Command::Open);
        else if (source < 4) {
            c.setMode(0, m6::Mode::Automatic);
            c.ingestLimits(251, {true, true, true, source == 3, source == 2, true,
                                 source == 3 ? m6::Endpoint::Open : m6::Endpoint::Closed});
            c.ingestLight(251, {true, true, true, source == 2 ? 700.0F : 0.0F});
            c.tick(251); // Fresh inputs: specifically resource_busy,not staleness.
        } else if (source < 6) {
            c.setMode(0, m6::Mode::Automatic);
            c.setClockVerified(251, true);
            c.ingestLimits(251, {true, true, true, source == 5, source == 4, true,
                                 source == 5 ? m6::Endpoint::Open : m6::Endpoint::Closed});
            result =
                c.submitSchedule(251, {source == 4 ? m6::Command::Open : m6::Command::Close, 1, 0});
        } else {
            c.ingestLimits(0, {true, true, true, false, false, true, m6::Endpoint::Neither});
            result = c.command(0, m6::Command::Home);
        }
        check(result != m6::Result::Accepted && !c.status().motor.energize &&
                  c.status().blockReason == m6::BlockReason::ResourceBusy &&
                  a.state() == Resource::Flash,
              "flash-first excludes one of all seven common movement paths");
        check(c.command(2252, m6::Command::Stop) == m6::Result::Accepted &&
                  !c.status().motor.energize,
              "reserved STOP remains accepted during flash contention");
        check(h.acknowledge(7, h.lease(), true) && a.state() == Resource::Idle,
              "terminal storage ack releases exact lease");
        c.tick(2253);
        check(!c.status().motor.energize, "releasing flash never replays a rejected movement");
    }
    {
        ResourceArbiter a;
        a.begin(1, 0);
        a.bootComplete(1, true);
        m6::CurtainLogic c;
        core(c, &a);
        check(c.command(0, m6::Command::Open) == m6::Result::Accepted && a.motionHeld(),
              "motion lease acquired before Opening and before first delayed phase");
        StorageHandoff h;
        check(!h.reserve(a, 1, 0),
              "motion-first blocks conflicting flash even before first coil phase");
        c.command(1, m6::Command::Stop);
        check(a.motionHeld(), "logical STOP alone cannot release backend permission");
        check(a.complete(a.lease(), true) && h.reserve(a, 1, 2),
              "transport all-off acknowledgment permits later flash");
    }
    {
        ResourceArbiter a;
        a.begin(1, 0);
        a.bootComplete(1, true);
        StorageHandoff h;
        h.reserve(a, 1, 0);
        auto l = h.lease();
        auto foreign = l;
        ++foreign.epoch;
        check(!h.acknowledge(1, foreign, true) && !h.acknowledge(2, l, true) &&
                  a.state() == Resource::Flash,
              "foreign epoch and wrong job ack cannot release flash");
        check(h.acknowledge(1, l, true) && !h.acknowledge(1, l, true),
              "duplicate terminal ack rejected after exact release");
        h.reserve(a, 2, 1);
        check(h.enqueueFailed() && a.state() == Resource::Idle,
              "definitively full enqueue returns undelivered lease");
    }
    {
        ResourceArbiter a;
        a.begin(1, 0);
        a.bootComplete(1, true);
        StorageHandoff h;
        h.reserve(a, 1, 0);
        auto l = h.lease();
        a.poll(2000);
        check(a.state() == Resource::Quarantined && !a.acquireMotion(2001) &&
                  !h.acknowledge(1, l, true),
              "missing/late ack quarantines and timeout never proves worker stopped");
        check(!a.begin(2, 2002), "runtime epoch reset cannot bypass quarantine recovery");
        ResourceArbiter reboot;
        check(reboot.state() == Resource::Boot && !reboot.acquireMotion(0),
              "whole-system restart begins blocked and never restores permission");
    }
    {
        ResourceArbiter a;
        a.begin(1, 0);
        a.bootComplete(1, true);
        StorageHandoff h;
        h.reserve(a, 1, 0);
        check(!h.acknowledge(1, h.lease(), false) && a.state() == Resource::Quarantined,
              "worker failure without terminal quiescence retains exclusion");
    }
    {
        ResourceArbiter a;
        a.begin(1, 0xfffffff0U);
        a.bootComplete(1, true);
        StorageHandoff h;
        h.reserve(a, 1, 0xfffffff0U);
        a.poll(1984);
        check(a.state() == Resource::Quarantined,
              "lease timeout arithmetic remains safe over millis rollover");
    }
    {
        ResourceArbiter a;
        a.begin(1, 0);
        a.bootComplete(1, true);
        Lease rgb;
        check(a.acquire(Resource::Rgb, 0, rgb) && !a.acquireMotion(0),
              "RGB waveform lease also excludes first motor phase");
        a.poll(10);
        check(a.state() == Resource::Quarantined && !a.complete(rgb, true),
              "late RMT ack cannot release timed-out uncertain buffer ownership");
    }
    {
        ResourceArbiter a;
        a.begin(1, 0);
        a.bootComplete(1, true);
        check(a.acquireMotion(0) && !a.acquireMotion(0),
              "a fresh run cannot inherit an unreleased motion lease");
    }
    for (unsigned direction = 0; direction < 2; ++direction) {
        const bool closing = direction != 0;
        ResourceArbiter a;
        a.begin(1, 0);
        a.bootComplete(1, true);
        m6::CurtainLogic c;
        core(c, &a, closing ? m6::Endpoint::Open : m6::Endpoint::Closed);
        c.setMode(0, m6::Mode::Automatic);
        for (unsigned now = 1; now <= 2251; now += 50) {
            c.ingestLimits(now, {true, true, true, closing, !closing, true,
                                 closing ? m6::Endpoint::Open : m6::Endpoint::Closed});
            c.ingestLight(now, {true, true, true, closing ? 0.0F : 700.0F});
            c.tick(now);
        }
        check(c.status().motor.energize && a.motionHeld(),
              "fresh light dwell obtains common motion lease before automatic movement");
    }
    std::printf("Safety resource results: %u passed, %u failed\n", passed, failed);
    return failed ? 1 : 0;
}
