#pragma once

#include "m2_logic.h"

namespace m2 {
enum class PhysicalState { Unknown, Off, On };

struct OutputStatus {
    LightingState lastComputedRequest;
    PhysicalState relay1;
    PhysicalState relay2;
    PhysicalState strip;
    bool relayHardwareEnabled;
    bool stripHardwareEnabled;
    bool relayDriverImplemented;
    bool stripDriverImplemented;
    bool physicalFeedbackAvailable;
    bool outputTransmissionAttempted;
};

// Production boundary for inhibited/unimplemented electrical backends.
// Recording a computed request must never be reported as a physical output.
class InhibitedOutputs {
public:
    InhibitedOutputs();
    void begin();
    void apply(const LightingState& computed);
    const OutputStatus& status() const { return status_; }

private:
    OutputStatus status_;
};
}  // namespace m2
