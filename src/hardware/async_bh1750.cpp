#include "async_bh1750.h"
namespace hardware {
bool AsyncBh1750::begin(std::uint32_t now, I2cTransport *tx, bool gate, const Qualification &q) {
    if (outstanding_ || generation_ == 0xffffffffU) {
        quarantined_ = true;
        return false;
    }
    ++generation_;
    transport_ = tx;
    enabled_ = gate && q.identity() && q.bh1750 && tx;
    quarantined_ = false;
    expired_ = false;
    recovery_ = false;
    completed_ = now;
    if (enabled_ && !transport_->begin())
        enabled_ = false;
    return protocol_.begin(now, m6::defaultBhConfig(), enabled_) && enabled_;
}
bool AsyncBh1750::poll(std::uint32_t now, m6::LightFrame &frame, std::uint32_t &acquiredAt) {
    if (enabled_ && !quarantined_) {
        I2cReply reply;
        if (transport_->take(reply)) {
            if (outstanding_ && reply.token == active_.token &&
                reply.generation == active_.generation) {
                if (!reply.quiescent)
                    quarantined_ = true;
                else {
                    outstanding_ = false;
                    const bool fresh =
                        !expired_ && static_cast<std::uint32_t>(now - issued_) < 25U &&
                        static_cast<std::uint32_t>(reply.completedAt - issued_) < 25U &&
                        static_cast<std::uint32_t>(now - reply.completedAt) < 25U;
                    if (fresh) {
                        protocol_.complete(reply.completedAt, reply.success, reply.raw);
                        completed_ = reply.completedAt;
                    } else {
                        if (!expired_ && static_cast<std::uint32_t>(now - issued_) < 25U)
                            protocol_.complete(now, false); // Invalid timestamp,not fresh data.
                        else
                            protocol_.next(now);
                        completed_ = now;
                        expired_ = true;
                        recovery_ = true;
                        recoveryAt_ = now;
                    }
                }
            }
            // Foreign and stale packets cannot overwrite a live operation.
        }
        if (outstanding_ && static_cast<std::uint32_t>(now - issued_) >= 25U) {
            protocol_.next(now);
            expired_ = true;
            completed_ = now;
            // Never issue another bus action until terminal quiescence arrives.
        }
        if (!outstanding_ &&
            (!recovery_ || static_cast<std::uint32_t>(now - recoveryAt_) >= 1000U)) {
            recovery_ = false;
            const auto action = protocol_.next(now);
            if (action.kind != m6::BhActionKind::None) {
                if (next_ == 0xffffffffU) {
                    quarantined_ = true;
                    protocol_.complete(now, false);
                } else {
                    active_.token = ++next_;
                    active_.generation = generation_;
                    active_.action = action;
                    issued_ = now;
                    expired_ = false;
                    if (transport_->submit(active_))
                        outstanding_ = true;
                    else {
                        protocol_.complete(now, false);
                        completed_ = now;
                    }
                }
            }
        }
    }
    acquiredAt = completed_;
    return protocol_.takeFrame(frame);
}
} // namespace hardware
