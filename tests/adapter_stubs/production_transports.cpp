#include "Arduino.h"
#include "../../src/hardware/esp_transports.h"
namespace hardware {
class GpioSpy final : public GpioTransport {
  public:
    bool preload(std::uint8_t, bool) override {
        ++transport_spy::writes;
        return true;
    }
    bool output(std::uint8_t) override {
        ++transport_spy::pinModes;
        return true;
    }
    bool write(std::uint8_t, bool) override {
        ++transport_spy::writes;
        return true;
    }
    bool orderedMask(std::uint32_t, std::uint32_t) override {
        ++transport_spy::writes;
        return true;
    }
};
class RmtSpy final : public RmtTransport {
  public:
    bool begin() override {
        ++transport_spy::rmtCalls;
        return false;
    }
    bool submit(const RgbJob &) override {
        ++transport_spy::rmtCalls;
        return false;
    }
    bool take(RgbReply &) override {
        ++transport_spy::rmtCalls;
        return false;
    }
    void abort(std::uint32_t) override { ++transport_spy::rmtCalls; }
};
class I2cSpy final : public I2cTransport {
  public:
    bool begin() override {
        ++transport_spy::wireCalls;
        return false;
    }
    bool submit(const I2cJob &) override {
        ++transport_spy::wireCalls;
        return false;
    }
    bool take(I2cReply &) override {
        ++transport_spy::wireCalls;
        return false;
    }
};
GpioTransport &productionGpio() {
    static GpioSpy io;
    return io;
}
RmtTransport &productionRmt() {
    static RmtSpy io;
    return io;
}
I2cTransport &productionI2c() {
    static I2cSpy io;
    return io;
}
Board compiledBoard() { return Board::NanoM; }
} // namespace hardware
