#include "output_drivers.h"
#include <cstring>
namespace hardware {
bool RelayDriver::begin(GpioTransport *io, const RelayConfig &c, bool gate,
                        const Qualification &q) {
    if (initialized_) {
        disable();
        return false;
    }
    io_ = io;
    config_ = c;
    attempted_ = qualified_ = false;
    state_ = gate ? DriverState::Unqualified : DriverState::Disabled;
    if (!gate)
        return false;
    if (!q.relayReady() || c.board != Board::NanoM || c.interface != q.relay || c.pin1 != 21 ||
        c.pin2 != 47 || !io_)
        return false;
    qualified_ = initialized_ = attempted_ = true;
    const bool off = relayOffLevel(c.interface);
    // Both inactive latches must be established before either output mode.
    if (!io_->preload(c.pin1, off))
        return fail();
    levels_[0] = off;
    known_[0] = true;
    if (!io_->preload(c.pin2, off))
        return fail();
    levels_[1] = off;
    known_[1] = true;
    if (!io_->output(c.pin1) || !io_->output(c.pin2))
        return fail();
    state_ = DriverState::Ready;
    return true;
}
bool RelayDriver::fail() {
    if (io_ && initialized_) {
        const bool off = relayOffLevel(config_.interface);
        if (io_->write(config_.pin1, off)) {
            levels_[0] = off;
            known_[0] = true;
        }
        if (io_->write(config_.pin2, off)) {
            levels_[1] = off;
            known_[1] = true;
        }
    }
    state_ = DriverState::Fault;
    qualified_ = false;
    return false;
}
bool RelayDriver::channel(int channel, int on) {
    if (channel < 0 || channel > 1 || on < 0 || on > 1)
        return false;
    const bool off = relayOffLevel(config_.interface);
    return apply(channel == 0 ? on : (levels_[0] != off ? 1 : 0),
                 channel == 1 ? on : (levels_[1] != off ? 1 : 0));
}
bool RelayDriver::apply(int first, int second) {
    if (first < 0 || first > 1 || second < 0 || second > 1)
        return false;
    if (!qualified_ || state_ != DriverState::Ready)
        return false;
    const bool off = relayOffLevel(config_.interface);
    const bool levels[2] = {first ? !off : off, second ? !off : off};
    for (unsigned i = 0; i < 2; ++i) {
        if (known_[i] && levels[i] == levels_[i])
            continue;
        attempted_ = true;
        if (!io_->write(i ? config_.pin2 : config_.pin1, levels[i]))
            return fail();
        levels_[i] = levels[i];
        known_[i] = true;
    }
    return true;
}
bool RelayDriver::disable() {
    if (!initialized_) {
        state_ = DriverState::Disabled;
        return true;
    }
    attempted_ = true;
    const bool off = relayOffLevel(config_.interface);
    const bool a = io_->write(config_.pin1, off), b = io_->write(config_.pin2, off);
    if (a) {
        levels_[0] = off;
        known_[0] = true;
    }
    if (b) {
        levels_[1] = off;
        known_[1] = true;
    }
    if (!a || !b)
        return fail();
    qualified_ = false;
    state_ = DriverState::Disabled;
    return true;
}

bool encodeFrame(const Scene &s, unsigned cap, StripTiming timing, std::uint8_t *out,
                 std::size_t length) {
    if (!out || !rgb::reviewedPixels(static_cast<std::size_t>(s.pixels)) ||
        length != rgb::bytesFor(static_cast<std::size_t>(s.pixels)) ||
        timing != StripTiming::Ws2812bV6V15 || cap > 255 || s.red < 0 || s.red > 255 ||
        s.green < 0 || s.green > 255 || s.blue < 0 || s.blue > 255 || s.brightness < 0 ||
        s.brightness > 255)
        return false;
    const unsigned brightness =
        s.on ? (static_cast<unsigned>(s.brightness) < cap ? static_cast<unsigned>(s.brightness)
                                                          : cap)
             : 0U;
    const int colors[3] = {s.green, s.red, s.blue};
    for (std::size_t i = 0; i < length; ++i)
        out[i] = static_cast<std::uint8_t>(
            (static_cast<unsigned>(colors[i % 3]) * brightness + 127U) / 255U);
    return true;
}
bool encodePulses(const std::uint8_t *frame, std::size_t length, StripTiming timing, Pulse *out,
                  std::size_t count) {
    if (!frame || !out || !rgb::reviewedPixels(length / 3) || length % 3 ||
        count != length * 8 + 1 || timing != StripTiming::Ws2812bV6V15)
        return false;
    for (std::size_t i = 0; i < length * 8; ++i) {
        const bool one = (frame[i / 8] & (1U << (7U - static_cast<unsigned>(i % 8)))) != 0;
        out[i].high = one ? 26 : 12;
        out[i].low = one ? 24 : 38;
    }
    out[length * 8].high = 0;
    out[length * 8].low = 12000; // 300us LOW at25ns/tick.
    return true;
}
bool RgbDriver::begin(GpioTransport *io, RmtTransport *tx, ResourceArbiter *a, const RgbConfig &c,
                      bool gate, const Qualification &q, std::uint32_t now) {
    if (initialized_) {
        revoke();
        return false;
    }
    io_ = io;
    transport_ = tx;
    arbiter_ = a;
    config_ = c;
    state_ = gate ? DriverState::Unqualified : DriverState::Disabled;
    if (!gate)
        return false;
    if (!q.stripReady() || q.rgbPixels != kPixels || c.board != Board::NanoM || c.data != 7 ||
        c.enable != 38 || !io || !tx || !a)
        return false;
    qualified_ = true;
    cap_ = q.brightnessCap;
    timing_ = q.timing;
    initialized_ = true;
    attempted_ = true;
    // HIGH enables the reviewed NPN; LOW leaves /OE pulled to5V externally.
    if (!io_->preload(c.enable, false) || !io_->preload(c.data, false) || !io_->output(c.enable) ||
        !io_->output(c.data) || !transport_->begin()) {
        fault();
        return false;
    }
    initial_ = true;
    dirty_ = true;
    desired_ = Scene();
    lastSend_ = now - 50U;
    state_ = DriverState::Starting;
    return true;
}
void RgbDriver::fault() {
    if (initialized_ && io_)
        io_->write(config_.enable, false);
    if (inFlight_) {
        transport_->abort(active_.id);
        if (arbiter_)
            arbiter_->quarantine();
    }
    qualified_ = false;
    state_ = DriverState::Fault;
    dirty_ = false;
}
bool RgbDriver::request(const Scene &scene) {
    std::uint8_t checked[kFrameBytes];
    if (!qualified_ || shuttingDown_ || scene.pixels != static_cast<int>(kPixels) ||
        !encodeFrame(scene, cap_, timing_, checked, sizeof(checked)))
        return false;
    // One bounded latest intent. OFF supersedes a pending ON; no in-flight reuse.
    desired_ = scene;
    dirty_ = true;
    return true;
}
bool RgbDriver::send(std::uint32_t now, bool initial) {
    if (next_ == 0xffffffffU) {
        fault();
        return false;
    }
    RgbJob job;
    Scene scene = initial ? Scene() : desired_;
    if (!encodeFrame(scene, cap_, timing_, job.bytes, sizeof(job.bytes))) {
        fault();
        return false;
    }
    if (!initial && !shuttingDown_ && std::memcmp(lastBytes_, job.bytes, kFrameBytes) == 0) {
        dirty_ = false;
        return true;
    }
    if (!arbiter_->acquire(Resource::Rgb, now, job.lease))
        return false;
    job.id = ++next_;
    job.timing = timing_;
    if (!io_->write(config_.enable, true)) {
        arbiter_->cancelUndelivered(job.lease);
        fault();
        return false;
    }
    if (!transport_->submit(job)) {
        io_->write(config_.enable, false);
        arbiter_->cancelUndelivered(job.lease);
        fault();
        return false;
    }
    active_ = job;
    inFlight_ = true;
    lastSend_ = now;
    attempted_ = true;
    state_ = shuttingDown_ ? DriverState::Stopping : DriverState::Busy;
    if (!initial)
        dirty_ = false;
    return true;
}
void RgbDriver::poll(std::uint32_t now) {
    if (!initialized_ || !qualified_ || state_ == DriverState::Fault ||
        state_ == DriverState::Disabled)
        return;
    if (initial_ && !inFlight_ && !transport_->ready()) {
        if (static_cast<std::uint32_t>(now - lastSend_) >= 2000U)
            fault();
        return;
    }
    RgbReply reply;
    if (transport_->take(reply) && inFlight_ && reply.id == active_.id &&
        reply.lease == active_.lease) {
        if (!reply.success || !reply.quiescent ||
            static_cast<std::uint32_t>(now - lastSend_) >= rgb::kDeadlineMs ||
            static_cast<std::uint32_t>(reply.completedAt - lastSend_) >= rgb::kDeadlineMs ||
            static_cast<std::uint32_t>(now - reply.completedAt) >= rgb::kDeadlineMs ||
            !arbiter_->complete(reply.lease, reply.quiescent)) {
            fault();
            return;
        }
        inFlight_ = false;
        lastFrame_ = reply.id;
        std::memcpy(lastBytes_, active_.bytes, kFrameBytes);
        if (initial_) {
            initial_ = false;
            state_ = DriverState::Ready;
        }
        bool allZero = true;
        for (auto byte : active_.bytes)
            if (byte)
                allZero = false;
        if (shuttingDown_ && allZero) {
            if (!io_->write(config_.enable, false)) {
                fault();
                return;
            }
            // RMT worker owns data after routing; it leaves the peripheral idleLOW.
            qualified_ = false;
            state_ = DriverState::Disabled;
            return;
        }
        state_ = DriverState::Ready;
    }
    if (inFlight_) {
        if (static_cast<std::uint32_t>(now - lastSend_) >= rgb::kDeadlineMs)
            fault();
        return;
    }
    if (dirty_ && (initial_ || shuttingDown_ || !desired_.on || desired_.brightness == 0 ||
                   static_cast<std::uint32_t>(now - lastSend_) >= 50))
        send(now, initial_);
}
void RgbDriver::shutdown() {
    if (!initialized_ || !qualified_)
        return;
    desired_ = Scene();
    dirty_ = true;
    shuttingDown_ = true;
}
void RgbDriver::revoke() {
    if (!initialized_) {
        state_ = DriverState::Disabled;
        return;
    }
    // Qualification loss does not authorize another frame into an unsafe rail.
    fault();
}

namespace {
const std::uint8_t phases[] = {1, 3, 2, 6, 4, 12, 8, 9};
const std::uint8_t motorPins[] = {8, 9, 10, 17};
} // namespace
bool MotorDriver::validMask(unsigned value) {
    if (value == 0)
        return true;
    for (auto p : phases)
        if (p == value)
            return true;
    return false;
}
std::uint32_t MotorDriver::electricalMask(unsigned value) const {
    std::uint32_t result = 0;
    for (unsigned i = 0; i < 4; ++i)
        if (value & (1U << i))
            result |= 1U << motorPins[profile_.phaseMap[i]];
    return result;
}
bool MotorDriver::begin(GpioTransport *io, bool gate, Board board, const Qualification &q) {
    if (initialized_) {
        revoke();
        return false;
    }
    io_ = io;
    state_ = gate ? DriverState::Unqualified : DriverState::Disabled;
    if (!gate)
        return false;
    if (!io || board != Board::NanoM || !q.motorReady())
        return false;
    profile_ = q;
    qualified_ = true;
    initialized_ = true;
    attempted_ = true;
    for (auto p : motorPins)
        if (!io_->preload(p, false))
            return fail();
    for (auto p : motorPins)
        if (!io_->output(p))
            return fail();
    mask_ = 0;
    state_ = DriverState::Ready;
    return true;
}
bool MotorDriver::fail() {
    if (io_ && initialized_)
        io_->orderedMask(ownedMask(), 0);
    mask_ = 0;
    qualified_ = false;
    state_ = DriverState::Fault;
    return false;
}
bool MotorDriver::release() {
    if (!initialized_) {
        mask_ = 0;
        active_ = false;
        return true;
    }
    attempted_ = true;
    if (!io_->orderedMask(ownedMask(), 0))
        return fail();
    mask_ = 0;
    active_ = false;
    steps_ = 0;
    if (state_ != DriverState::Fault)
        state_ = qualified_ ? DriverState::Ready : DriverState::Disabled;
    return state_ != DriverState::Fault;
}
bool MotorDriver::apply(const MotorCommand &c, ResourceArbiter *arbiter, std::uint32_t now) {
    if (!initialized_)
        return false;
    if (c.fault)
        return fail();
    if (c.stop || c.endpointProhibited || !c.mask)
        return release();
    if (!qualified_ || !profile_.motorReady() || state_ == DriverState::Fault || !arbiter ||
        !arbiter->motionHeld() || !validMask(c.mask) || c.logicalSteps > profile_.maxSteps)
        return fail();
    if (!active_) {
        active_ = true;
        run_ = arbiter->lease();
        started_ = now;
        steps_ = 0;
        opening_ = c.opening;
    }
    if (!(run_ == arbiter->lease()) || opening_ != c.opening ||
        static_cast<std::uint32_t>(now - started_) >= profile_.timeoutMs || c.logicalSteps < steps_)
        return fail();
    if (!c.stepDue) {
        if (c.mask != mask_ || c.logicalSteps != steps_)
            return fail();
        return true;
    }
    if (c.logicalSteps != steps_ + 1 ||
        (steps_ && static_cast<std::uint32_t>(now - lastStep_) < profile_.stepIntervalMs))
        return fail(); // No skipped/catch-up phases.
    if (mask_) {
        unsigned old = 0, next = 0;
        for (unsigned i = 0; i < 8; ++i) {
            if (phases[i] == mask_)
                old = i;
            if (phases[i] == c.mask)
                next = i;
        }
        if (next != ((old + (opening_ ? 1U : 7U)) & 7U))
            return fail();
    }
    attempted_ = true;
    const auto old = electricalMask(mask_), next = electricalMask(c.mask);
    if (!io_->orderedMask(old & ~next, next & ~old))
        return fail();
    mask_ = c.mask;
    steps_ = c.logicalSteps;
    lastStep_ = now;
    state_ = DriverState::Busy;
    return true;
}
} // namespace hardware
