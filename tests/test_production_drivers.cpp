#include "production_test_fakes.h"
#include <cstdio>
namespace {
unsigned passed = 0, failed = 0;
void check(bool v, const std::string &n) {
    std::printf("%s: %s\n", v ? "PASS" : "FAIL", n.c_str());
    if (v)
        ++passed;
    else
        ++failed;
}
hardware::RelayConfig relayConfig() {
    hardware::RelayConfig c;
    c.board = hardware::Board::NanoM;
    c.interface = hardware::RelayInterface::Grove103020132Lvc2t45;
    return c;
}
hardware::RgbConfig rgbConfig() {
    hardware::RgbConfig c;
    c.board = hardware::Board::NanoM;
    return c;
}
void ready(hardware::ResourceArbiter &a) {
    a.begin(1, 0);
    a.bootComplete(1, true);
}
bool zero(const std::uint8_t *v, unsigned bytes = hardware::kFrameBytes) {
    for (unsigned i = 0; i < bytes; ++i)
        if (v[i])
            return false;
    return true;
}
} // namespace
int main() {
    using namespace hardware;
    auto q = syntheticProfile();
    check(q.identity() && q.relayReady() && q.stripReady() && q.motorReady(),
          "synthetic fixture explicitly qualifies only native spies");
    check(!uncommissioned().identity() && !uncommissioned().relayReady() &&
              !uncommissioned().stripReady() && !uncommissioned().motorReady(),
          "production defaults deny every physical output");
    for (unsigned field = 0; field < 16; ++field) {
        auto bad = q;
        switch (field) {
        case 0:
            bad.board = Board::Unknown;
            break;
        case 1:
            bad.schema = 2;
            break;
        case 2:
            bad.record = 0;
            break;
        case 3:
            bad.revoked = true;
            break;
        case 4:
            bad.wiring = false;
            break;
        case 5:
            bad.phaseOrder = false;
            break;
        case 6:
            bad.direction = false;
            break;
        case 7:
            bad.limits = false;
            break;
        case 8:
            bad.mechanics = false;
            break;
        case 9:
            bad.thermal = false;
            break;
        case 10:
            bad.travelOpenSteps = 0;
            break;
        case 11:
            bad.maxSteps = 100;
            break;
        case 12:
            bad.timeoutMs = 400;
            break;
        case 13:
            bad.phaseMap[1] = 0;
            break;
        case 14:
            bad.safeSteps = 10;
            break;
        default:
            bad.measuredStopMs = 0;
            break;
        }
        check(!bad.motorReady(),
              "invalid motor qualification field " + std::to_string(field) + " fails closed");
    }
    {
        GpioFake io;
        RelayDriver r;
        check(!r.begin(&io, relayConfig(), false, q) && !r.apply(1, 1) && io.events.empty(),
              "disabled real relay sequencer makes zero physical calls");
    }
    {
        GpioFake io;
        RelayDriver r;
        check(!r.begin(&io, relayConfig(), true, uncommissioned()) && io.events.empty(),
              "uncommissioned relay makes zero calls");
    }
    {
        GpioFake io;
        RelayDriver r;
        auto c = relayConfig();
        c.board = Board::Unknown;
        check(!r.begin(&io, c, true, q) && io.events.empty(),
              "legacy or unknown board denies relay initialization");
    }
    {
        GpioFake io;
        RelayDriver r;
        auto c = relayConfig();
        c.interface = RelayInterface::Unknown;
        check(!r.begin(&io, c, true, q), "unknown relay interface rejected");
    }
    {
        GpioFake io;
        RelayDriver r;
        r.begin(&io, relayConfig(), true, q);
        check(io.events == std::vector<std::string>({"pre21=0", "pre47=0", "mode21", "mode47"}),
              "relay LOW preload precedes both output modes");
        check(r.channel(0, 1) && r.lastLevel(0) && !r.lastLevel(1),
              "relay channel1 HIGH independent of channel2");
        check(r.channel(1, 1) && r.lastLevel(1), "relay channel2 HIGH independent control");
        const auto count = io.events.size();
        check(r.apply(1, 1) && io.events.size() == count, "repeated relay scene is idempotent");
        check(!r.channel(-1, 1) && !r.channel(2, 1) && !r.channel(0, 2) && !r.apply(-1, 0) &&
                  io.events.size() == count,
              "invalid relay input rejected before conversion and writes");
        check(r.apply(0, 0) && !r.lastLevel(0) && !r.lastLevel(1),
              "master OFF deenergizes both controller requests");
        r.apply(1, 1);
        check(r.disable() && !r.lastLevel(0) && !r.lastLevel(1) && !r.apply(1, 1),
              "disable after ON releases and cannot rearm");
        check(!r.physicalKnown(), "successful relay GPIO writes never prove contact state");
    }
    for (const auto &failure :
         std::vector<std::string>({"pre21=0", "pre47=0", "mode21", "mode47"})) {
        GpioFake io;
        io.failEvent = failure;
        RelayDriver r;
        check(!r.begin(&io, relayConfig(), true, q) && r.state() == DriverState::Fault &&
                  io.events.back() == "write47=0",
              "partial relay initialization attempts both LOWs after " + failure);
    }
    {
        GpioFake io;
        RelayDriver r;
        r.begin(&io, relayConfig(), true, q);
        io.failEvent = "write47=1";
        check(!r.apply(1, 1) && r.state() == DriverState::Fault && !r.lastLevel(0) &&
                  !r.apply(1, 1),
              "partial relay write failure releases successful first channel and latches fault");
    }
    {
        GpioFake io;
        RelayDriver r;
        r.begin(&io, relayConfig(), true, q);
        r.apply(1, 1);
        r.revoke();
        check(!r.apply(1, 1) && !r.lastLevel(0), "qualification revocation releases relay outputs");
    }
    std::uint8_t frame[45] = {};
    Scene scene;
    scene.pixels = 15; // Explicit retained alternative codec coverage.
    scene.on = true;
    scene.red = 255;
    scene.green = 128;
    scene.blue = 1;
    scene.brightness = 255;
    check(encodeFrame(scene, 255, StripTiming::Ws2812bV6V15, frame, 45) && frame[0] == 128 &&
              frame[1] == 255 && frame[2] == 1 && frame[44] == 1,
          "exact45-byte fifteen-pixel GRB frame");
    for (int brightness : std::vector<int>({0, 1, 127, 128, 254, 255})) {
        scene.brightness = brightness;
        encodeFrame(scene, 255, q.timing, frame, 45);
        check(frame[0] == (128U * static_cast<unsigned>(brightness) + 127U) / 255U &&
                  frame[1] == brightness,
              "integer brightness rounding boundary " + std::to_string(brightness));
    }
    scene.red = scene.green = scene.blue = 255;
    scene.brightness = 255;
    encodeFrame(scene, 64, q.timing, frame, 45);
    check(frame[0] == 64 && frame[44] == 64, "reviewed cap applies uniformly to all-white frame");
    scene.on = false;
    encodeFrame(scene, 255, q.timing, frame, 45);
    check(zero(frame, 45), "strip OFF forces a zero frame independent of color");
    scene.on = true;
    for (unsigned which = 0; which < 8; ++which) {
        auto bad = scene;
        if (which == 0)
            bad.red = -1;
        if (which == 1)
            bad.red = 256;
        if (which == 2)
            bad.green = -1;
        if (which == 3)
            bad.blue = 256;
        if (which == 4)
            bad.brightness = -1;
        if (which == 5)
            bad.brightness = 256;
        if (which == 6)
            bad.pixels = 14;
        if (which == 7)
            bad.pixels = 16;
        check(!encodeFrame(bad, 255, q.timing, frame, 45),
              "invalid RGB signed/count input " + std::to_string(which));
    }
    check(!encodeFrame(scene, 256, q.timing, frame, 45) &&
              !encodeFrame(scene, 255, q.timing, frame, 44) &&
              !encodeFrame(scene, 255, StripTiming::Unknown, frame, 45) &&
              !encodeFrame(scene, 255, q.timing, nullptr, 45),
          "RGB cap,length,unknown revision and null buffer rejected");
    Pulse pulses[361];
    frame[0] = 0x80;
    check(encodePulses(frame, 45, q.timing, pulses, 361) && pulses[0].high == 26 &&
              pulses[0].low == 24 && pulses[1].high == 12 && pulses[1].low == 38,
          "actual pulse encoder is MSB-first with V6-specific40MHz ticks");
    check(pulses[360].high == 0 && pulses[360].low == 12000,
          "V6 latch is300us low; real transport uses nonzero RMT duration");
    check(!encodePulses(frame, 44, q.timing, pulses, 361) &&
              !encodePulses(frame, 45, StripTiming::Unknown, pulses, 361) &&
              !encodePulses(frame, 45, q.timing, pulses, 360),
          "pulse encoding enforces exact revision and fixed buffer bounds");
    scene.pixels = static_cast<int>(kPixels); // Actual production ring from here onwards.
    {
        GpioFake io;
        RmtFake tx;
        ResourceArbiter a;
        ready(a);
        RgbDriver d;
        check(!d.begin(&io, &tx, &a, rgbConfig(), false, q, 0) && !d.request(scene) &&
                  io.events.empty() && !tx.begins,
              "disabled real RGB sequencer touches neither GPIO nor RMT");
    }
    {
        GpioFake io;
        RmtFake tx;
        ResourceArbiter a;
        ready(a);
        RgbDriver d;
        auto bad = q;
        bad.hctPowerSafe = false;
        check(!d.begin(&io, &tx, &a, rgbConfig(), true, bad, 0) && io.events.empty() && !tx.begins,
              "unresolved HCT power architecture explicitly blocks activation");
    }
    {
        GpioFake io;
        RmtFake tx;
        ResourceArbiter a;
        ready(a);
        RgbDriver d;
        d.begin(&io, &tx, &a, rgbConfig(), true, q, 0);
        check(io.events == std::vector<std::string>({"pre38=0", "pre7=0", "mode38", "mode7"}),
              "isolated OE disabled and dataLOW before mode and worker initialization");
        d.request(scene);
        d.poll(0);
        check(tx.submits == 1 && zero(tx.job.bytes) && a.state() == Resource::Rgb,
              "first actual RGB transfer is all-zero and owns waveform lease");
        auto off = scene;
        off.on = false;
        d.request(off);
        check(zero(tx.job.bytes), "pending scene never mutates in-flight worker buffer");
        tx.done(1);
        d.poll(1);
        check(a.state() == Resource::Idle && d.state() == DriverState::Ready,
              "terminal plus latch completion releases initial lease");
        d.request(scene);
        d.poll(50);
        check(tx.submits == 2 && !zero(tx.job.bytes),
              "normal RGB intent transmits after initialization");
        d.shutdown();
        tx.done(51);
        d.poll(51);
        check(tx.submits == 3 && zero(tx.job.bytes) && d.inFlight(),
              "shutdown during ON transfer waits then sends priority zero frame");
        tx.done(52);
        d.poll(52);
        check(d.state() == DriverState::Disabled && io.events.back() == "write38=0" &&
                  !d.physicalKnown(),
              "shutdown disables OE only after all-off latch; physical state staysUnknown");
    }
    {
        GpioFake io;
        RmtFake tx;
        ResourceArbiter a;
        ready(a);
        RgbDriver d;
        d.begin(&io, &tx, &a, rgbConfig(), true, q, 0);
        d.poll(0);
        tx.done(1);
        ++tx.reply.id;
        d.poll(1);
        d.poll(10);
        check(d.state() == DriverState::Fault && tx.aborts == 1 &&
                  a.state() == Resource::Quarantined && io.events.back() == "write38=0",
              "foreign completion cannot bypass timeout or free uncertain RGB resource");
        tx.done(11);
        d.poll(11);
        check(d.state() == DriverState::Fault && !d.request(scene),
              "late RGB completion cannot reenable output or replay ON");
    }
    {
        GpioFake io;
        RmtFake tx;
        ResourceArbiter a;
        ready(a);
        RgbDriver d;
        d.begin(&io, &tx, &a, rgbConfig(), true, q, 0);
        d.poll(0);
        tx.done(1, false, false);
        d.poll(1);
        check(d.state() == DriverState::Fault && a.state() == Resource::Quarantined,
              "failed TX/abort without quiescence retains resource quarantine");
    }
    {
        GpioFake io;
        RmtFake tx;
        ResourceArbiter a;
        ready(a);
        RgbDriver d;
        tx.submitOk = false;
        d.begin(&io, &tx, &a, rgbConfig(), true, q, 0);
        d.poll(0);
        check(d.state() == DriverState::Fault && a.state() == Resource::Idle,
              "definitively failed RGB enqueue releases undelivered lease");
    }
    {
        GpioFake io;
        RmtFake tx;
        ResourceArbiter a;
        ready(a);
        RgbDriver d;
        tx.isReady = false;
        d.begin(&io, &tx, &a, rgbConfig(), true, q, 0);
        d.poll(0);
        check(!tx.submits, "RMT SDK initialization is polled without waiting in controller");
        tx.isReady = true;
        d.poll(2);
        check(tx.submits == 1, "initialzero frame starts only after workerReady");
        d.revoke();
        check(d.state() == DriverState::Fault && tx.aborts == 1,
              "qualification loss disables OE and aborts in-flight RGB");
    }
    {
        GpioFake io;
        MotorDriver d;
        check(!d.begin(&io, false, Board::NanoM, q) && io.events.empty(),
              "disabled real motor sequencer makes zero GPIO calls");
    }
    {
        GpioFake io;
        MotorDriver d;
        check(!d.begin(&io, true, Board::NanoM, uncommissioned()) && io.events.empty(),
              "uncommissioned motor cannot initialize outputs");
    }
    {
        GpioFake io;
        MotorDriver d;
        d.begin(&io, true, Board::NanoM, q);
        check(io.events == std::vector<std::string>({"pre8=0", "pre9=0", "pre10=0", "pre17=0",
                                                     "mode8", "mode9", "mode10", "mode17"}),
              "all motor latches LOW before any direction configuration");
    }
    const unsigned masks[] = {1, 3, 2, 6, 4, 12, 8, 9};
    for (bool reverse : std::vector<bool>({false, true})) {
        GpioFake io;
        MotorDriver d;
        ResourceArbiter a;
        ready(a);
        a.acquireMotion(0);
        d.begin(&io, true, Board::NanoM, q);
        for (unsigned i = 0; i < 8; ++i) {
            MotorCommand c;
            c.mask = static_cast<std::uint8_t>(masks[reverse ? 7 - i : i]);
            c.stepDue = true;
            c.stop = false;
            c.opening = !reverse;
            c.logicalSteps = i + 1;
            check(d.apply(c, &a, i * 3) && d.lastMask() == c.mask && (io.bank & (1U << 18)),
                  "real motor " + std::string(reverse ? "reverse" : "forward") + " phase " +
                      std::to_string(c.mask) + " preserves unrelatedGPIO18");
        }
        check(d.release() && (io.bank & MotorDriver::ownedMask()) == 0 && (io.bank & (1U << 18)),
              "STOP clears only four owned motor outputs");
    }
    for (unsigned mask = 1; mask < 256; ++mask)
        if (!MotorDriver::validMask(mask)) {
            GpioFake io;
            MotorDriver d;
            ResourceArbiter a;
            ready(a);
            a.acquireMotion(0);
            d.begin(&io, true, Board::NanoM, q);
            MotorCommand c;
            c.mask = static_cast<std::uint8_t>(mask);
            c.stop = false;
            c.stepDue = true;
            c.logicalSteps = 1;
            check(!d.apply(c, &a, 0) && d.state() == DriverState::Fault &&
                      !(io.bank & MotorDriver::ownedMask()),
                  "unsupported8-bit phase mask " + std::to_string(mask) + " rejected and released");
        }
    for (unsigned failure = 0; failure < 7; ++failure) {
        GpioFake io;
        MotorDriver d;
        ResourceArbiter a;
        ready(a);
        a.acquireMotion(0);
        d.begin(&io, true, Board::NanoM, q);
        MotorCommand c;
        c.mask = 1;
        c.stop = false;
        c.stepDue = true;
        c.logicalSteps = 1;
        d.apply(c, &a, 0);
        c.mask = 3;
        c.logicalSteps = 2;
        if (failure == 0) {
            a.quarantine();
        }
        if (failure == 1)
            c.mask = 4;
        if (failure == 2)
            c.opening = false;
        if (failure == 3)
            c.logicalSteps = 3;
        if (failure == 4)
            c.logicalSteps = 201;
        if (failure == 5)
            d.revoke();
        const auto time = failure == 6 ? 1000U : failure == 3 ? 1U : 3U;
        check(!d.apply(c, &a, time) && d.lastMask() == 0,
              "motor permission/adjacency/reversal/step/revocation/deadline failure " +
                  std::to_string(failure));
    }
    {
        GpioFake io;
        MotorDriver d;
        ResourceArbiter a;
        ready(a);
        d.begin(&io, true, Board::NanoM, q);
        MotorCommand c;
        c.mask = 1;
        c.stop = false;
        c.stepDue = true;
        c.logicalSteps = 1;
        check(!d.apply(c, &a, 0) && d.state() == DriverState::Fault,
              "no motion lease means no coil energization");
    }
    {
        GpioFake io;
        MotorDriver d;
        ResourceArbiter a;
        ready(a);
        a.acquireMotion(0);
        d.begin(&io, true, Board::NanoM, q);
        MotorCommand c;
        c.mask = 1;
        c.stop = false;
        c.stepDue = true;
        c.logicalSteps = 1;
        d.apply(c, &a, 0);
        c.mask = 3;
        c.logicalSteps = 2;
        check(!d.apply(c, &a, 1) && d.lastMask() == 0,
              "backend independently rejects a too-early catch-up phase");
    }
    {
        GpioFake io;
        MotorDriver d;
        ResourceArbiter a;
        ready(a);
        a.acquireMotion(0);
        d.begin(&io, true, Board::NanoM, q);
        MotorCommand c;
        c.mask = 1;
        c.stop = false;
        c.stepDue = true;
        c.logicalSteps = 1;
        d.apply(c, &a, 0xfffffff0U);
        c.mask = 3;
        c.logicalSteps = 2;
        check(d.apply(c, &a, 3) && !d.physicalKnown(),
              "motor elapsed-time rollover remains bounded and rotation unconfirmed");
        c.endpointProhibited = true;
        check(d.apply(c, &a, 4) && !d.lastMask(),
              "relevant raw endpoint request removes all coil drive");
    }
    {
        GpioFake io;
        RmtFake tx;
        ResourceArbiter a;
        ready(a);
        RgbDriver d;
        d.begin(&io, &tx, &a, rgbConfig(), true, q, 0);
        d.poll(0);
        tx.done(1);
        d.poll(1);
        d.request(scene);
        d.poll(50);
        auto off = scene;
        off.on = false;
        d.request(off);
        tx.done(51);
        d.poll(51);
        check(tx.submits == 3 && zero(tx.job.bytes),
              "master OFF bypasses normal frame rate limit after in-flight ON completes");
        tx.done(52);
        d.poll(52);
        check(d.state() == DriverState::Ready && !d.physicalKnown(),
              "master OFF completion retains unknown physical pixel state");
    }
    {
        GpioFake io;
        MotorDriver d;
        ResourceArbiter a;
        ready(a);
        a.acquireMotion(0);
        auto mapped = q;
        mapped.phaseMap[0] = 2;
        mapped.phaseMap[1] = 0;
        mapped.phaseMap[2] = 3;
        mapped.phaseMap[3] = 1;
        d.begin(&io, true, Board::NanoM, mapped);
        MotorCommand c;
        c.mask = 1;
        c.stop = false;
        c.stepDue = true;
        c.logicalSteps = 1;
        check(d.apply(c, &a, 0) && (io.bank & MotorDriver::ownedMask()) == (1U << 10),
              "reviewed phase permutation drives the specified physical winding only");
    }

    static_assert(kPixels == 7 && kFrameBytes == 21 && kSymbols == 169, "Actual ring contract");
    {
        std::uint8_t guarded[23];
        std::memset(guarded, 0xa5, sizeof(guarded));
        Scene ring;
        ring.on = true;
        ring.red = 255;
        ring.green = 128;
        ring.blue = 1;
        ring.brightness = 255;
        check(encodeFrame(ring, 255, q.timing, guarded + 1, 21) && guarded[1] == 128 &&
                  guarded[2] == 255 && guarded[3] == 1 && guarded[21] == 1 && guarded[0] == 0xa5 &&
                  guarded[22] == 0xa5,
              "seven-pixel exact21-byte GRB frame preserves both buffer canaries");
        for (int b : std::vector<int>({0, 1, 128, 255})) {
            ring.brightness = b;
            encodeFrame(ring, 255, q.timing, guarded + 1, 21);
            check(guarded[1] == (128U * static_cast<unsigned>(b) + 127U) / 255U && guarded[2] == b,
                  "seven-pixel brightness boundary " + std::to_string(b));
        }
        ring.red = ring.green = ring.blue = 255;
        ring.brightness = 255;
        encodeFrame(ring, 32, q.timing, guarded + 1, 21);
        check(guarded[1] == 32 && guarded[21] == 32,
              "seven-pixel all-white cap reaches final color byte");
        ring.on = false;
        encodeFrame(ring, 255, q.timing, guarded + 1, 21);
        check(zero(guarded + 1) && guarded[0] == 0xa5 && guarded[22] == 0xa5,
              "seven-pixel all-off payload remains exactly21 bytes");
        for (int count : std::vector<int>({-1, 0, 1, 6, 8, 14, 16, 256})) {
            ring.pixels = count;
            check(!encodeFrame(ring, 255, q.timing, guarded + 1, 21),
                  "unreviewed pixel count rejected before sizing " + std::to_string(count));
        }
        ring.pixels = 7;
        check(!encodeFrame(ring, 255, q.timing, guarded + 1, 20) &&
                  !encodeFrame(ring, 255, q.timing, guarded + 1, 22) &&
                  !encodeFrame(ring, 255, q.timing, guarded + 1, 45),
              "seven-pixel codec rejects short,long and former45-byte payloads");
        Pulse protectedPulses[171];
        for (auto &x : protectedPulses) {
            x.high = 0xaaaa;
            x.low = 0x5555;
        }
        guarded[1] = 0x80;
        check(encodePulses(guarded + 1, 21, q.timing, protectedPulses + 1, 169) &&
                  protectedPulses[1].high == 26 && protectedPulses[2].high == 12 &&
                  protectedPulses[169].high == 0 && protectedPulses[169].low == 12000 &&
                  protectedPulses[0].high == 0xaaaa && protectedPulses[170].low == 0x5555,
              "seven-pixel168 data symbols plus latch preserve symbol buffer canaries");
        check(!encodePulses(guarded + 1, 21, q.timing, protectedPulses + 1, 168) &&
                  !encodePulses(guarded + 1, 21, q.timing, protectedPulses + 1, 170),
              "RMT count must match reviewed payload exactly");
        check(rgb::wireUs(7) == 510 && rgb::wireUs(15) == 750 && rgb::deadlineMs(7) == 10 &&
                  rgb::bytesFor(8) == 0 && rgb::symbolsFor(8) == 0 && sizeof(RgbJob().bytes) == 21,
              "payload,symbol and diagnostic deadline derive from reviewed pixel count");
    }
    for (unsigned pixels : std::vector<unsigned>({0, 8, 15})) {
        GpioFake io;
        RmtFake tx;
        ResourceArbiter a;
        ready(a);
        RgbDriver d;
        auto bad = q;
        bad.rgbPixels = static_cast<std::uint8_t>(pixels);
        check(!d.begin(&io, &tx, &a, rgbConfig(), true, bad, 0) && io.events.empty() && !tx.begins,
              "qualification count must match actual deployment ring " + std::to_string(pixels));
    }
    {
        GpioFake io;
        RmtFake tx;
        ResourceArbiter a;
        ready(a);
        RgbDriver d;
        auto bad = q;
        bad.timing = StripTiming::Unknown;
        check(!d.begin(&io, &tx, &a, rgbConfig(), true, bad, 0) && io.events.empty() && !tx.begins,
              "known seven-pixel quantity never manufactures chip revision qualification");
    }
    {
        GpioFake io;
        RmtFake tx;
        ResourceArbiter a;
        ready(a);
        RgbDriver d;
        d.begin(&io, &tx, &a, rgbConfig(), true, q, 0);
        d.poll(0);
        check(tx.submits == 1 && sizeof(tx.job.bytes) == 21 && zero(tx.job.bytes),
              "production initial all-off job contains only21 bytes");
        auto alternative = scene;
        alternative.pixels = 15;
        check(!d.request(alternative),
              "production owner rejects alternative count even though bounded codec supports it");
    }
    for (unsigned which = 0; which < 4; ++which) {
        GpioFake io;
        RelayDriver d;
        auto owned = q;
        owned.relay = RelayInterface::Rbs16464NpnSink;
        owned.relaySupply = owned.relayInput = owned.relayProtection = true;
        if (which == 0)
            owned.relaySupply = false;
        if (which == 1)
            owned.relayInput = false;
        if (which == 2)
            owned.relayProtection = false;
        if (which == 3)
            owned.revoked = true;
        auto c = relayConfig();
        c.interface = owned.relay;
        check(!d.begin(&io, c, true, owned) && io.events.empty(),
              "owned relay missing acceptance field denies physical calls " +
                  std::to_string(which));
    }
    {
        GpioFake io;
        RelayDriver d;
        auto owned = q;
        owned.relay = RelayInterface::Rbs16464NpnSink;
        owned.relaySupply = owned.relayInput = owned.relayProtection = true;
        auto c = relayConfig();
        c.interface = owned.relay;
        check(d.begin(&io, c, true, owned) && !d.lastLevel(0) && d.moduleInputLevel(0),
              "owned NPN sink preloads controllerLOW and commands moduleHIGH inactive");
        check(d.channel(0, 1) && d.lastLevel(0) && !d.moduleInputLevel(0) && !d.lastLevel(1),
              "owned relay ON is controllerHIGH but moduleLOW through external NPN");
        check(d.disable() && !d.lastLevel(0) && d.moduleInputLevel(0) && !d.physicalKnown(),
              "owned relay disable requests inactive but contacts remainUnknown");
    }
    {
        GpioFake io;
        RelayDriver d;
        auto direct = q;
        direct.relay = RelayInterface::Rbs16464DirectLow;
        direct.relaySupply = direct.relayInput = direct.relayProtection = true;
        auto c = relayConfig();
        c.interface = direct.relay;
        check(!d.begin(&io, c, true, direct) && io.events.empty(),
              "direct low-trigger profile needs additional logic/power-domain acceptance");
        direct.relayDirectLogicSafe = true;
        check(d.begin(&io, c, true, direct) && io.events[0] == "pre21=1" &&
                  io.events[1] == "pre47=1",
              "separately qualified direct profile preloadsHIGH before mode");
        check(d.channel(0, 1) && !d.lastLevel(0) && !d.moduleInputLevel(0) && d.lastLevel(1),
              "direct profile ON isLOW without changing other channel");
        check(d.channel(1, 1) && !d.lastLevel(0) && !d.lastLevel(1),
              "direct independent second-channel command preserves first logicalON");
        check(d.disable() && d.lastLevel(0) && d.lastLevel(1),
              "direct profile disable requests bothHIGH inactive");
    }
    {
        GpioFake io;
        RelayDriver d;
        auto owned = q;
        owned.relay = RelayInterface::Rbs16464NpnSink;
        owned.relaySupply = owned.relayInput = owned.relayProtection = true;
        check(!d.begin(&io, relayConfig(), true, owned) && io.events.empty(),
              "owned module cannot silently use Grove interface polarity");
    }
    {
        struct FailedGpio : GpioFake {
            bool preload(std::uint8_t, bool) override { return false; }
            bool write(std::uint8_t, bool) override { return false; }
        } io;
        RelayDriver d;
        check(!d.begin(&io, relayConfig(), true, q) && !d.levelKnown(0) && !d.levelKnown(1),
              "unsuccessful relay setup never fabricates last successful GPIO levels");
    }
    for (unsigned which = 0; which < 2; ++which) {
        GpioFake io;
        RmtFake tx;
        ResourceArbiter a;
        ready(a);
        RgbDriver d;
        d.begin(&io, &tx, &a, rgbConfig(), true, q, 0);
        d.poll(0);
        tx.done(1);
        d.poll(1);
        d.request(scene);
        d.poll(50);
        tx.done(which ? 49 : 55);
        d.poll(51);
        check(d.state() == DriverState::Fault && a.state() == Resource::Quarantined,
              "RMT future or pre-job completion timestamp cannot prove terminal success " +
                  std::to_string(which));
    }

    std::printf("Production driver results: %u passed, %u failed\n", passed, failed);
    return failed ? 1 : 0;
}
