#ifndef SMART_HOME_NANO_PINS_ARDUINO_H
#define SMART_HOME_NANO_PINS_ARDUINO_H

#include <stdint.h>
#include "../../include/nano_pinout.h"

// Deliberately no BOARD_HAS_PIN_REMAP, factory recovery constructor, RGB
// startup animation or initVariant override. Every Arduino pin API uses GPIO.
#ifdef BOARD_HAS_PIN_REMAP
#error "This Waveshare variant requires native GPIO numbering without remapping"
#endif
#ifndef __cplusplus
#define constexpr const
#endif
static constexpr uint8_t D0=NANO_GPIO_D0, D1=NANO_GPIO_D1, D2=NANO_GPIO_D2, D3=NANO_GPIO_D3;
static constexpr uint8_t D4=NANO_GPIO_D4, D5=NANO_GPIO_D5, D6=NANO_GPIO_D6, D7=NANO_GPIO_D7;
static constexpr uint8_t D8=NANO_GPIO_D8, D9=NANO_GPIO_D9, D10=NANO_GPIO_D10, D11=NANO_GPIO_D11;
static constexpr uint8_t D12=NANO_GPIO_D12, D13=NANO_GPIO_D13;
static constexpr uint8_t A0=NANO_GPIO_A0, A1=NANO_GPIO_A1, A2=NANO_GPIO_A2, A3=NANO_GPIO_A3;
static constexpr uint8_t A4=NANO_GPIO_A4, A5=NANO_GPIO_A5, A6=NANO_GPIO_A6, A7=NANO_GPIO_A7;
// Arduino binary.h defines B0/B1 as binary literals. Do not export those
// conflicting names as pin aliases; printed boot pads use explicit names.
static constexpr uint8_t PIN_BOOT_B0=NANO_GPIO_B0, PIN_BOOT_B1=NANO_GPIO_B1;
static constexpr uint8_t LED_BUILTIN=D13;
static constexpr uint8_t TX=D1, RX=D0;
static constexpr uint8_t SDA=A4, SCL=A5;
static constexpr uint8_t SS=D10, MOSI=D11, MISO=D12, SCK=D13;
#ifndef __cplusplus
#undef constexpr
#endif
#endif
