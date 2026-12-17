#pragma once

#include "m2_logic.h"
#include "../../hardware/output_drivers.h"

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
    bool relayDriverCompiled, stripDriverCompiled, qualified;
    bool relay1LastWritten, relay2LastWritten;
    bool relayWriteAttempted, stripWriteAttempted;
    bool relay1LevelKnown, relay2LevelKnown, moduleInput1Commanded, moduleInput2Commanded;
    bool stripQualified;
    hardware::DriverState relayTransport, stripTransport;
};

// Production relay/RGB facade over the real, independently tested sequencers.
// Computed intent and successful transport never establish physical feedback.
class Outputs {
  public:
    Outputs();
    void attach(hardware::GpioTransport *, hardware::RmtTransport *, hardware::ResourceArbiter *,
                hardware::Board, const hardware::Qualification &);
    void begin(std::uint32_t now = 0);
    void apply(const LightingState &computed, std::uint32_t now = 0);
    const OutputStatus &status() const { return status_; }

  private:
    OutputStatus status_;
    hardware::RelayDriver relay_;
    hardware::RgbDriver strip_;
    hardware::GpioTransport *io_ = nullptr;
    hardware::RmtTransport *tx_ = nullptr;
    hardware::ResourceArbiter *arbiter_ = nullptr;
    hardware::Board board_ = hardware::Board::Unknown;
    const hardware::Qualification *qualification_ = &hardware::uncommissioned();
};
} // namespace m2
