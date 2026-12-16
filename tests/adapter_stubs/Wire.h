#pragma once
#include "Arduino.h"
struct WireSpy {
    void setTimeOut(unsigned) { ++transport_spy::wireCalls; }
    bool begin(std::uint8_t,std::uint8_t,std::uint32_t) { ++transport_spy::wireCalls; return false; }
    void beginTransmission(std::uint8_t) { ++transport_spy::wireCalls; }
    std::size_t write(std::uint8_t) { ++transport_spy::wireCalls; return 0; }
    std::uint8_t endTransmission(bool) { ++transport_spy::wireCalls; return 4; }
    std::size_t requestFrom(std::uint8_t,std::size_t,bool) { ++transport_spy::wireCalls; return 0; }
    int available() { ++transport_spy::wireCalls; return 0; }
    int read() { ++transport_spy::wireCalls; return -1; }
};
extern WireSpy Wire;
