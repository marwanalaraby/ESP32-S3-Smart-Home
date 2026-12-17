#pragma once
#include <cstddef>
#include <cstdint>
#include "qualification.h"
#include "resource_arbiter.h"

namespace hardware {
enum class DriverState : std::uint8_t {
    Disabled,
    Unqualified,
    Starting,
    Ready,
    Busy,
    Stopping,
    Fault
};
inline const char *stateName(DriverState s) {
    return s == DriverState::Disabled      ? "hardware_disabled"
           : s == DriverState::Unqualified ? "qualification_required"
           : s == DriverState::Starting    ? "initializing"
           : s == DriverState::Ready       ? "ready"
           : s == DriverState::Busy        ? "busy"
           : s == DriverState::Stopping    ? "stopping"
                                           : "transport_fault";
}
class GpioTransport {
  public:
    virtual ~GpioTransport() {}
    virtual bool preload(std::uint8_t pin, bool high) = 0;
    virtual bool output(std::uint8_t pin) = 0;
    virtual bool write(std::uint8_t pin, bool high) = 0;
    // Both masks are restricted to the motor-owned bank0 bits. Clear precedes set.
    virtual bool orderedMask(std::uint32_t clear, std::uint32_t set) = 0;
};
struct RelayConfig {
    Board board = Board::Unknown;
    RelayInterface interface = RelayInterface::Unknown;
    std::uint8_t pin1 = 21, pin2 = 47;
};
class RelayDriver {
  public:
    bool begin(GpioTransport *, const RelayConfig &, bool gate, const Qualification &);
    bool channel(int channel, int on);
    bool apply(int first, int second);
    bool disable();
    void revoke() {
        qualified_ = false;
        disable();
    }
    DriverState state() const { return state_; }
    bool attempted() const { return attempted_; }
    bool initialized() const { return initialized_; }
    bool lastLevel(unsigned channel) const { return channel < 2 ? levels_[channel] : false; }
    bool levelKnown(unsigned channel) const { return channel < 2 && known_[channel]; }
    bool moduleInputLevel(unsigned channel) const {
        return config_.interface == RelayInterface::Rbs16464NpnSink ? !lastLevel(channel)
                                                                    : lastLevel(channel);
    }
    bool physicalKnown() const { return false; }

  private:
    bool fail();
    GpioTransport *io_ = nullptr;
    RelayConfig config_;
    DriverState state_ = DriverState::Disabled;
    bool initialized_ = false, attempted_ = false, qualified_ = false;
    bool levels_[2] = {false, false}, known_[2] = {false, false};
};

constexpr std::size_t kPixels = rgb::kConfiguredPixels;
constexpr std::size_t kFrameBytes = rgb::bytesFor(kPixels), kSymbols = rgb::symbolsFor(kPixels);
struct Scene {
    int red = 0, green = 0, blue = 0, brightness = 0, pixels = static_cast<int>(kPixels);
    bool on = false;
};
struct Pulse {
    std::uint16_t high = 0, low = 0;
};
bool encodeFrame(const Scene &, unsigned cap, StripTiming, std::uint8_t *, std::size_t);
bool encodePulses(const std::uint8_t *, std::size_t, StripTiming, Pulse *, std::size_t);
struct RgbJob {
    std::uint32_t id = 0;
    Lease lease;
    StripTiming timing = StripTiming::Unknown;
    std::uint8_t bytes[kFrameBytes] = {};
};
struct RgbReply {
    std::uint32_t id = 0;
    Lease lease;
    bool success = false, quiescent = false;
    std::uint32_t completedAt = 0;
};
class RmtTransport {
  public:
    virtual ~RmtTransport() {}
    // All SDK configuration and transactions are performed in the worker.
    virtual bool begin() = 0;
    virtual bool ready() const { return true; }
    virtual bool submit(const RgbJob &) = 0;
    virtual bool take(RgbReply &) = 0;
    virtual void abort(std::uint32_t id) = 0;
};
struct RgbConfig {
    Board board = Board::Unknown;
    std::uint8_t data = 7, enable = 38;
};
class RgbDriver {
  public:
    bool begin(GpioTransport *, RmtTransport *, ResourceArbiter *, const RgbConfig &, bool gate,
               const Qualification &, std::uint32_t now);
    bool request(const Scene &);
    void poll(std::uint32_t now);
    void shutdown();
    void revoke();
    DriverState state() const { return state_; }
    bool attempted() const { return attempted_; }
    bool physicalKnown() const { return false; }
    bool inFlight() const { return inFlight_; }
    bool qualified() const { return qualified_; }
    std::uint32_t lastFrame() const { return lastFrame_; }

  private:
    void fault();
    bool send(std::uint32_t now, bool initial);
    GpioTransport *io_ = nullptr;
    RmtTransport *transport_ = nullptr;
    ResourceArbiter *arbiter_ = nullptr;
    RgbConfig config_;
    DriverState state_ = DriverState::Disabled;
    StripTiming timing_ = StripTiming::Unknown;
    std::uint8_t cap_ = 0;
    Scene desired_;
    RgbJob active_;
    std::uint8_t lastBytes_[kFrameBytes] = {};
    bool initialized_ = false, qualified_ = false, inFlight_ = false, initial_ = true;
    bool dirty_ = false, shuttingDown_ = false, attempted_ = false;
    std::uint32_t next_ = 0, lastFrame_ = 0, lastSend_ = 0;
};

struct MotorCommand {
    std::uint8_t mask = 0;
    bool stepDue = false, stop = true, fault = false, endpointProhibited = false;
    bool opening = true;
    std::uint32_t logicalSteps = 0;
};
class MotorDriver {
  public:
    bool begin(GpioTransport *, bool gate, Board, const Qualification &);
    bool apply(const MotorCommand &, ResourceArbiter *, std::uint32_t now);
    bool release();
    void revoke() {
        qualified_ = false;
        release();
    }
    DriverState state() const { return state_; }
    bool attempted() const { return attempted_; }
    bool physicalKnown() const { return false; }
    std::uint8_t lastMask() const { return mask_; }
    bool released() const { return !mask_ && state_ != DriverState::Fault; }
    static bool validMask(unsigned mask);
    static constexpr std::uint32_t ownedMask() {
        return (1U << 8) | (1U << 9) | (1U << 10) | (1U << 17);
    }

  private:
    bool fail();
    std::uint32_t electricalMask(unsigned logical) const;
    GpioTransport *io_ = nullptr;
    Qualification profile_;
    DriverState state_ = DriverState::Disabled;
    Lease run_;
    bool initialized_ = false, qualified_ = false, attempted_ = false, active_ = false,
         opening_ = true;
    std::uint8_t mask_ = 0;
    std::uint32_t started_ = 0, steps_ = 0, lastStep_ = 0;
};
} // namespace hardware
