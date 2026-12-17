#include "m2_outputs.h"
#include "m2_hardware_config.h"
namespace m2 {
Outputs::Outputs() { begin(); }
void Outputs::attach(hardware::GpioTransport *io, hardware::RmtTransport *tx,
                     hardware::ResourceArbiter *a, hardware::Board b,
                     const hardware::Qualification &q) {
    io_ = io;
    tx_ = tx;
    arbiter_ = a;
    board_ = b;
    qualification_ = &q;
}
void Outputs::begin(std::uint32_t now) {
    status_ = {};
    status_.lastComputedRequest = {false, false, false, 255, 255, 255, 64};
    status_.relay1 = status_.relay2 = status_.strip = PhysicalState::Unknown;
    status_.relayDriverImplemented = status_.stripDriverImplemented = true;
    status_.relayDriverCompiled = status_.stripDriverCompiled = true;
    hardware::RelayConfig c;
    c.board = board_;
    c.interface = m2_hardware_config::kRelayInterface;
    relay_.begin(io_, c, m2_hardware_config::kRelayHardwareEnabled, *qualification_);
    hardware::RgbConfig rgb;
    rgb.board = board_;
    strip_.begin(io_, tx_, arbiter_, rgb, m2_hardware_config::kStripHardwareEnabled,
                 *qualification_, now);
    apply(status_.lastComputedRequest, now);
}
void Outputs::apply(const LightingState &computed, std::uint32_t now) {
    status_.lastComputedRequest = computed;
    if (qualification_->revoked) {
        relay_.revoke();
        strip_.revoke();
    }
    relay_.apply(computed.relay1On ? 1 : 0, computed.relay2On ? 1 : 0);
    hardware::Scene scene;
    scene.red = computed.red;
    scene.green = computed.green;
    scene.blue = computed.blue;
    scene.brightness = computed.brightness;
    scene.on = computed.stripOn;
    strip_.request(scene);
    strip_.poll(now);
    status_.relayTransport = relay_.state();
    status_.stripTransport = strip_.state();
    status_.relayHardwareEnabled =
        relay_.initialized() && m2_hardware_config::kRelayHardwareEnabled;
    status_.stripHardwareEnabled = m2_hardware_config::kStripHardwareEnabled && strip_.qualified();
    status_.stripQualified =
        qualification_->stripReady() && qualification_->rgbPixels == hardware::kPixels;
    status_.qualified = qualification_->relayReady() && status_.stripQualified;
    status_.relay1LastWritten = relay_.lastLevel(0);
    status_.relay2LastWritten = relay_.lastLevel(1);
    status_.relay1LevelKnown = relay_.levelKnown(0);
    status_.relay2LevelKnown = relay_.levelKnown(1);
    status_.moduleInput1Commanded = relay_.moduleInputLevel(0);
    status_.moduleInput2Commanded = relay_.moduleInputLevel(1);
    status_.outputTransmissionAttempted = relay_.attempted() || strip_.attempted();
    status_.relayWriteAttempted = relay_.attempted();
    status_.stripWriteAttempted = strip_.attempted();
}
} // namespace m2
