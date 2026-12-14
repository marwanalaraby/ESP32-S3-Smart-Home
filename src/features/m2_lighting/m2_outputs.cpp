#include "m2_outputs.h"

#include "m2_hardware_config.h"

namespace m2 {
InhibitedOutputs::InhibitedOutputs() {
    begin();
}

void InhibitedOutputs::begin() {
    status_ = {{false, false, false, 255, 255, 255, 64},
               PhysicalState::Unknown, PhysicalState::Unknown, PhysicalState::Unknown,
               m2_hardware_config::kRelayHardwareEnabled,
               m2_hardware_config::kStripHardwareEnabled,
               false, false, false, false};
}

void InhibitedOutputs::apply(const LightingState& computed) {
    status_.lastComputedRequest = computed;
    // No pinMode, digitalWrite, strip begin/show, buffer-enable or library call.
    // Unknown feedback is intentional even when the requested state is OFF.
}
}  // namespace m2
