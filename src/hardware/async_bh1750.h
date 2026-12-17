#pragma once
#include "../features/m6_curtains/m6_bh1750.h"
#include "qualification.h"

namespace hardware {
struct I2cJob {
    std::uint32_t token = 0, generation = 0;
    m6::BhAction action = {m6::BhActionKind::None, 0};
};
struct I2cReply {
    std::uint32_t token = 0, generation = 0, completedAt = 0;
    bool success = false, quiescent = false;
    std::uint16_t raw = 0;
};
class I2cTransport {
  public:
    virtual ~I2cTransport() {}
    virtual bool begin() = 0;
    virtual bool submit(const I2cJob &) = 0;
    virtual bool take(I2cReply &) = 0;
};
class AsyncBh1750 {
  public:
    bool begin(std::uint32_t now, I2cTransport *, bool gate, const Qualification &);
    bool poll(std::uint32_t now, m6::LightFrame &, std::uint32_t &acquiredAt);
    const m6::BhStatus &status() const { return protocol_.status(); }
    bool outstanding() const { return outstanding_; }
    bool quarantined() const { return quarantined_; }

  private:
    m6::Bh1750Protocol protocol_;
    I2cTransport *transport_ = nullptr;
    I2cJob active_;
    std::uint32_t generation_ = 0, next_ = 0, issued_ = 0, completed_ = 0, recoveryAt_ = 0;
    bool enabled_ = false, outstanding_ = false, expired_ = false, quarantined_ = false,
         recovery_ = false;
};
} // namespace hardware
