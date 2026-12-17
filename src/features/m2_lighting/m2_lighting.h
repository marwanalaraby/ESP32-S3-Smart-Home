#pragma once

#include "m2_logic.h"
#include "m2_outputs.h"

namespace m2 {
class Lighting {
public:
    void attachArbiter(hardware::ResourceArbiter* value) { arbiter_=value; }
    void begin(std::uint32_t nowMs);
    void update(std::uint32_t nowMs);
    const CoreStatus& status() const { return logic_.status(); }
    const OutputStatus& outputStatus() const { return outputs_.status(); }
    bool sensorReadingsEnabled() const;
    // Future command/time services must serialize these operations in loop context.
    // A dashboard payload must not provide its own trusted clock-validity assertion.
    LightingLogic& control() { return logic_; }

private:
    void reportStatus();
    hardware::ResourceArbiter* arbiter_=nullptr;
    LightingLogic logic_;
    Outputs outputs_;
    std::uint32_t lastPollMs_ = 0;
    int lastReportedSummary_ = -1;
};
}  // namespace m2
