#pragma once
#include <cstddef>
#include <cstdint>
#include "nano_pinout.h"

namespace nano_board {
constexpr std::uint8_t kInvalidPin=255;
constexpr std::uint8_t kDigital[] = {NANO_GPIO_D0,NANO_GPIO_D1,NANO_GPIO_D2,NANO_GPIO_D3,
    NANO_GPIO_D4,NANO_GPIO_D5,NANO_GPIO_D6,NANO_GPIO_D7,NANO_GPIO_D8,NANO_GPIO_D9,
    NANO_GPIO_D10,NANO_GPIO_D11,NANO_GPIO_D12,NANO_GPIO_D13};
constexpr std::uint8_t kAnalog[] = {NANO_GPIO_A0,NANO_GPIO_A1,NANO_GPIO_A2,NANO_GPIO_A3,
    NANO_GPIO_A4,NANO_GPIO_A5,NANO_GPIO_A6,NANO_GPIO_A7};
constexpr std::uint8_t digital(unsigned index) { return index<14?kDigital[index]:kInvalidPin; }
constexpr std::uint8_t analog(unsigned index) { return index<8?kAnalog[index]:kInvalidPin; }
// Translate a number used by the stock Nano Arduino-numbering profile for
// documentation/tests only. NEVER pass these indices directly to our GPIO API.
constexpr std::uint8_t fromArduinoNumber(unsigned number) {
    return number<14?digital(number):number>=17 && number<=24?analog(number-17):kInvalidPin;
}
constexpr bool headerAccessible(std::uint8_t pin) {
    return pin<=14 || pin==17 || pin==18 || pin==21 || pin==38 || pin==43 || pin==44 || pin==46 || pin==47 || pin==48;
}
constexpr bool projectAllowed(std::uint8_t pin) {
    // Excludes straps 0/3/45/46, USB19/20, memory26..37, UART43/44,
    // onboard SCK LED48, inaccessible crystal/JTAG and HIGH-glitch GPIO18.
    return (pin>=1 && pin<=14 && pin!=3) || pin==17 || pin==21 || pin==38 || pin==47;
}
constexpr int adc1Channel(std::uint8_t pin) { return pin>=1 && pin<=10?pin-1:-1; }
} // namespace nano_board

namespace board_profile {
#if defined(SMART_HOME_TARGET_LEGACY_N8R8)
constexpr char kName[]="Legacy ESP32-S3 DevKit N8R8 (not the delivered board)";
constexpr std::uint32_t kFlashBytes=8U*1024U*1024U;
constexpr bool kNativeUsbConsole=false;
#else
constexpr char kName[]="Waveshare ESP32-S3-Nano-M / SKU 26752";
constexpr std::uint32_t kFlashBytes=16U*1024U*1024U;
constexpr bool kNativeUsbConsole=true;
#endif
constexpr std::uint32_t kPsramBytes=8U*1024U*1024U;
} // namespace board_profile
