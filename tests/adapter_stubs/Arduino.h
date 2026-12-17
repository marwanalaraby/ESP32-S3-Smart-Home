#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>

// Host transport spy, not an Arduino emulator. Any unexpected physical API
// access is counted. Feature adapters below are the real production sources.
namespace transport_spy {
extern unsigned pinModes,reads,writes,adcCalls,wireCalls,rmtCalls;
extern std::uint32_t now;
void reset();
}
constexpr int LOW=0,HIGH=1,INPUT=1,OUTPUT=2,INPUT_PULLDOWN=3,INPUT_PULLUP=4,ADC_11db=3;
inline void pinMode(std::uint8_t,int) { ++transport_spy::pinModes; }
inline int digitalRead(std::uint8_t) { ++transport_spy::reads; return HIGH; }
inline void digitalWrite(std::uint8_t,int) { ++transport_spy::writes; }
inline int analogRead(std::uint8_t) { ++transport_spy::adcCalls; return 4095; }
inline void analogReadResolution(int) { ++transport_spy::adcCalls; }
inline void analogSetPinAttenuation(std::uint8_t,int) { ++transport_spy::adcCalls; }
inline std::uint32_t millis() { return transport_spy::now; }
struct SerialSpy {
    int availableForWrite() const { return 0; }
    std::size_t write(const std::uint8_t*,std::size_t) { return 0; }
};
extern SerialSpy Serial;
