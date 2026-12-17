#pragma once
#include "../src/hardware/output_drivers.h"
#include "../src/hardware/async_bh1750.h"
#include <vector>
#include <string>
#include <cstring>

// Deliberately fictional numeric fixtures used only with native spies.
// They are NOT qualification evidence and are never linked into deployment.
inline hardware::Qualification syntheticProfile() {
    hardware::Qualification q;
    q.board = hardware::Board::NanoM;
    q.revision = 1;
    q.record = 7;
    q.relay = hardware::RelayInterface::Grove103020132Lvc2t45;
    q.relayElectrical = true;
    q.relayPowerSequence = true;
    q.timing = hardware::StripTiming::Ws2812bV6V15;
    q.shifter = hardware::LevelShifter::Hct125NpnOe;
    q.stripIdentity = q.stripElectrical = q.hctPowerSafe = true;
    q.brightnessCap = 255;
    q.rgbPixels = hardware::kPixels;
    q.motor = hardware::MotorInterface::Uln2003FourPhase;
    q.motorElectrical = q.wiring = q.phaseOrder = q.direction = q.limits = q.mechanics = q.thermal =
        true;
    q.travelOpenSteps = 100;
    q.travelCloseSteps = 110;
    q.stopMarginSteps = 10;
    q.maxSteps = 200;
    q.safeSteps = 250;
    q.stepIntervalMs = 3;
    q.measuredOpenMs = 400;
    q.measuredCloseMs = 450;
    q.timeoutMs = 1000;
    q.measuredStopMs = 5;
    q.bh1750 = true;
    return q;
}
struct GpioFake : hardware::GpioTransport {
    std::vector<std::string> events;
    std::string failEvent;
    std::uint32_t bank = 1U << 18;
    bool record(const std::string &event) {
        events.push_back(event);
        return event != failEvent;
    }
    bool preload(std::uint8_t p, bool v) override {
        return record("pre" + std::to_string(p) + "=" + (v ? "1" : "0"));
    }
    bool output(std::uint8_t p) override { return record("mode" + std::to_string(p)); }
    bool write(std::uint8_t p, bool v) override {
        return record("write" + std::to_string(p) + "=" + (v ? "1" : "0"));
    }
    bool orderedMask(std::uint32_t clear, std::uint32_t set) override {
        const bool ok = record("mask" + std::to_string(clear) + ":" + std::to_string(set));
        if (ok) {
            bank &= ~clear;
            bank |= set;
        }
        return ok;
    }
};
struct RmtFake : hardware::RmtTransport {
    unsigned begins = 0, submits = 0, aborts = 0;
    bool startOk = true, submitOk = true, isReady = true, haveReply = false;
    hardware::RgbJob job;
    hardware::RgbReply reply;
    bool begin() override {
        ++begins;
        return startOk;
    }
    bool ready() const override { return isReady; }
    bool submit(const hardware::RgbJob &value) override {
        ++submits;
        job = value;
        return submitOk;
    }
    bool take(hardware::RgbReply &value) override {
        if (!haveReply)
            return false;
        value = reply;
        haveReply = false;
        return true;
    }
    void abort(std::uint32_t) override { ++aborts; }
    void done(std::uint32_t now, bool ok = true, bool quiet = true) {
        reply.id = job.id;
        reply.lease = job.lease;
        reply.success = ok;
        reply.quiescent = quiet;
        reply.completedAt = now;
        haveReply = true;
    }
};
struct I2cFake : hardware::I2cTransport {
    unsigned begins = 0, submits = 0;
    bool startOk = true, submitOk = true, haveReply = false;
    hardware::I2cJob job;
    hardware::I2cReply reply;
    bool begin() override {
        ++begins;
        return startOk;
    }
    bool submit(const hardware::I2cJob &value) override {
        ++submits;
        job = value;
        return submitOk;
    }
    bool take(hardware::I2cReply &value) override {
        if (!haveReply)
            return false;
        value = reply;
        haveReply = false;
        return true;
    }
    void done(std::uint32_t now, bool ok = true, std::uint16_t raw = 0) {
        reply.token = job.token;
        reply.generation = job.generation;
        reply.completedAt = now;
        reply.success = ok;
        reply.raw = raw;
        reply.quiescent = true;
        haveReply = true;
    }
};
