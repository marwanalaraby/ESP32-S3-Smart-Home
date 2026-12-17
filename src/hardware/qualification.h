#pragma once
#include <cstdint>
#include <cstddef>
#include "rgb_contract.h"

namespace hardware {
enum class Board : std::uint8_t { Unknown, NanoM };
enum class RelayInterface : std::uint8_t {
    Unknown,
    Grove103020132Lvc2t45,
    Rbs16464NpnSink,
    Rbs16464DirectLow
};
inline bool rbsInterface(RelayInterface i) {
    return i == RelayInterface::Rbs16464NpnSink || i == RelayInterface::Rbs16464DirectLow;
}
inline bool relayOffLevel(RelayInterface i) { return i == RelayInterface::Rbs16464DirectLow; }
inline const char *relayInterfaceName(RelayInterface i) {
    return i == RelayInterface::Rbs16464NpnSink         ? "rbs16464_npn_sink"
           : i == RelayInterface::Rbs16464DirectLow     ? "rbs16464_direct_low"
           : i == RelayInterface::Grove103020132Lvc2t45 ? "grove103020132_lvc2t45"
                                                        : "unknown";
}
enum class StripTiming : std::uint8_t { Unknown, Ws2812bV6V15 };
enum class LevelShifter : std::uint8_t { Unknown, Hct125NpnOe };
enum class MotorInterface : std::uint8_t { Unknown, Uln2003FourPhase };

// Engineering schema, not measured defaults. No NVS/HTTP path can create this.
// A record ID is provenance, not cryptographic or electrical certification.
struct Qualification {
    std::uint32_t schema = 1, revision = 0, record = 0;
    Board board = Board::Unknown;
    bool revoked = false;
    bool e2Pir = false, e2Leds = false, m2Sensors = false, bh1750 = false, limits = false;
    RelayInterface relay = RelayInterface::Unknown;
    bool relayElectrical = false, relayPowerSequence = false;
    // Exact module supply/input/flyback acceptance, not inferred from coil marking.
    bool relaySupply = false, relayInput = false, relayProtection = false;
    bool relayDirectLogicSafe = false; // Required only for a separately reviewed direct interface.
    StripTiming timing = StripTiming::Unknown;
    LevelShifter shifter = LevelShifter::Unknown;
    bool stripIdentity = false, stripElectrical = false, hctPowerSafe = false;
    std::uint8_t brightnessCap = 0;
    std::uint8_t rgbPixels = 0; // Unknown received/reviewed configuration denies activation.
    MotorInterface motor = MotorInterface::Unknown;
    bool motorElectrical = false, wiring = false, phaseOrder = false, direction = false;
    bool mechanics = false, thermal = false;
    std::uint32_t travelOpenSteps = 0, travelCloseSteps = 0, stopMarginSteps = 0;
    std::uint32_t maxSteps = 0, safeSteps = 0, stepIntervalMs = 0;
    std::uint32_t measuredOpenMs = 0, measuredCloseMs = 0, timeoutMs = 0;
    std::uint32_t measuredStopMs = 0;
    std::uint8_t phaseMap[4] = {0, 1, 2, 3};
    bool identity() const {
        return schema == 1 && revision && record && board == Board::NanoM && !revoked;
    }
    bool relayReady() const {
        if (!identity() || !relayElectrical || !relayPowerSequence)
            return false;
        if (relay == RelayInterface::Grove103020132Lvc2t45)
            return true; // Unowned fallback.
        return rbsInterface(relay) && relaySupply && relayInput && relayProtection &&
               (relay != RelayInterface::Rbs16464DirectLow || relayDirectLogicSafe);
    }
    bool stripReady() const {
        return identity() && rgb::reviewedPixels(rgbPixels) &&
               timing == StripTiming::Ws2812bV6V15 && shifter == LevelShifter::Hct125NpnOe &&
               stripIdentity && stripElectrical && hctPowerSafe;
    }
    bool motorReady() const {
        if (!identity() || motor != MotorInterface::Uln2003FourPhase || !motorElectrical ||
            !wiring || !phaseOrder || !direction || !limits || !mechanics || !thermal ||
            !travelOpenSteps || !travelCloseSteps || !stopMarginSteps || !measuredStopMs ||
            !stepIntervalMs || stepIntervalMs > 0x7fffffffU || !measuredOpenMs ||
            !measuredCloseMs || timeoutMs <= measuredOpenMs || timeoutMs <= measuredCloseMs ||
            timeoutMs > 0x7fffffffU || maxSteps > 0x7fffffffU || safeSteps < maxSteps ||
            stopMarginSteps >= maxSteps || travelOpenSteps >= maxSteps - stopMarginSteps ||
            travelCloseSteps >= maxSteps - stopMarginSteps)
            return false;
        unsigned seen = 0;
        for (auto v : phaseMap) {
            if (v > 3 || (seen & (1U << v)))
                return false;
            seen |= 1U << v;
        }
        return seen == 15;
    }
};
inline const Qualification &uncommissioned() {
    static const Qualification q;
    return q;
}
template <bool Enabled, Board Target, unsigned ProfileSchema, unsigned ProfileRecord>
struct ActivationContract {
    static_assert(!Enabled || Target == Board::NanoM,
                  "Physical activation requires the actual Nano target");
    static_assert(!Enabled || (ProfileSchema == 1 && ProfileRecord != 0),
                  "Physical activation requires a reviewed commissioning record");
};
} // namespace hardware
