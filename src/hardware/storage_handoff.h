#pragma once
#include "resource_arbiter.h"
namespace hardware {
class StorageHandoff {
  public:
    bool reserve(ResourceArbiter &arbiter, std::uint32_t job, std::uint32_t now) {
        if (active_ || !job || !arbiter.acquire(Resource::Flash, now, lease_))
            return false;
        arbiter_ = &arbiter;
        job_ = job;
        active_ = true;
        return true;
    }
    bool enqueueFailed() {
        if (!active_ || !arbiter_->cancelUndelivered(lease_))
            return false;
        active_ = false;
        return true;
    }
    bool acknowledge(std::uint32_t job, const Lease &lease, bool quiescent) {
        if (!active_ || job != job_ || !(lease == lease_))
            return false;
        if (!quiescent) {
            arbiter_->quarantine();
            return false;
        }
        if (!arbiter_->complete(lease_, true))
            return false;
        active_ = false;
        return true;
    }
    const Lease &lease() const { return lease_; }
    std::uint32_t job() const { return job_; }
    bool active() const { return active_; }

  private:
    ResourceArbiter *arbiter_ = nullptr;
    Lease lease_;
    std::uint32_t job_ = 0;
    bool active_ = false;
};
} // namespace hardware
