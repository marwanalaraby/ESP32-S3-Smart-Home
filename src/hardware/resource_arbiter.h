#pragma once
#include <cstdint>
#include "rgb_contract.h"

namespace hardware {
enum class Resource : std::uint8_t { Boot, Idle, Motion, Flash, Rgb, Quarantined };
struct Lease {
    std::uint32_t epoch = 0, token = 0;
    Resource kind = Resource::Boot;
    bool operator==(const Lease &b) const {
        return epoch == b.epoch && token == b.token && kind == b.kind;
    }
};
class MovementPermission {
  public:
    virtual ~MovementPermission() {}
    virtual bool acquireMotion(std::uint32_t now) = 0;
    virtual bool motionHeld() const = 0;
    virtual bool canStartMotion() const = 0;
};

// Only the application loop calls this object. Workers receive immutable leases,
// never a pointer to the arbiter. Deadline expiry never releases a live resource.
class ResourceArbiter : public MovementPermission {
  public:
    bool begin(std::uint32_t epoch, std::uint32_t now) {
        if (begun_ || !epoch)
            return false;
        begun_ = true;
        current_.epoch = epoch;
        since_ = now;
        return true;
    }
    bool bootComplete(std::uint32_t epoch, bool quiescent) {
        if (!begun_ || current_.kind != Resource::Boot || epoch != current_.epoch || !quiescent)
            return false;
        current_.kind = Resource::Idle;
        return true;
    }
    bool acquireMotion(std::uint32_t now) override {
        // Active repeated commands are handled by the core without reacquiring.
        // A new run must never inherit an unreleased previous motion lease.
        Lease unused;
        return acquire(Resource::Motion, now, unused);
    }
    bool motionHeld() const override { return current_.kind == Resource::Motion; }
    bool canStartMotion() const override {
        return current_.kind == Resource::Idle || current_.kind == Resource::Motion;
    }
    bool acquire(Resource kind, std::uint32_t now, Lease &result) {
        if (!begun_ || current_.kind != Resource::Idle ||
            (kind != Resource::Motion && kind != Resource::Flash && kind != Resource::Rgb))
            return false;
        if (next_ == 0xffffffffU) {
            quarantine();
            return false;
        }
        current_.kind = kind;
        current_.token = ++next_;
        since_ = now;
        result = current_;
        return true;
    }
    bool complete(const Lease &value, bool quiescent) {
        if (current_.kind == Resource::Idle || current_.kind == Resource::Boot ||
            current_.kind == Resource::Quarantined || !(value == current_) || !quiescent)
            return false;
        current_.kind = Resource::Idle;
        return true;
    }
    bool cancelUndelivered(const Lease &value) { return complete(value, true); }
    void quarantine() { current_.kind = Resource::Quarantined; }
    void poll(std::uint32_t now) {
        if (!begun_)
            return;
        const auto kind = current_.kind;
        const std::uint32_t bound = kind == Resource::Rgb ? rgb::kDeadlineMs : 2000U;
        if ((kind == Resource::Boot || kind == Resource::Flash || kind == Resource::Rgb) &&
            static_cast<std::uint32_t>(now - since_) >= bound)
            quarantine();
    }
    const Lease &lease() const { return current_; }
    Resource state() const { return current_.kind; }
    const char *name() const {
        return current_.kind == Resource::Idle     ? "idle"
               : current_.kind == Resource::Motion ? "motion"
               : current_.kind == Resource::Flash  ? "flash"
               : current_.kind == Resource::Rgb    ? "rgb"
               : current_.kind == Resource::Boot   ? "boot_blocked"
                                                   : "quarantined";
    }

  private:
    Lease current_;
    std::uint32_t next_ = 0, since_ = 0;
    bool begun_ = false;
};
} // namespace hardware
