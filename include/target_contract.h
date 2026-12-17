#pragma once
#include "hardware_activation_contract.h"

// Included after Arduino.h so these assertions check the actual selected SDK
// and variant, rather than only duplicating platformio.ini text.
#if defined(SMART_HOME_TARGET_NANO)
#if !defined(ARDUINO_WAVESHARE_ESP32_S3_NANO) || !defined(BOARD_HAS_PSRAM)
#error "Nano target requires its Waveshare variant and PSRAM"
#endif
#if ARDUINO_USB_MODE != 1 || ARDUINO_USB_CDC_ON_BOOT != 1
#error "Nano target preserves native USB Serial/JTAG CDC"
#endif
#if defined(ARDUINO_USB_DFU_ON_BOOT) && ARDUINO_USB_DFU_ON_BOOT
#error "Nano target does not depend on Arduino factory DFU recovery"
#endif
#if !CONFIG_SPIRAM_MODE_OCT || !CONFIG_ESPTOOLPY_FLASHMODE_QIO
#error "Nano target requires the QIO flash / octal PSRAM SDK"
#endif
static_assert(D0==44 && D1==43 && D5==8 && D11==38 && D12==47 && D13==48,
              "Nano header aliases must be native GPIO values");
static_assert(A0==1 && A2==3 && A4==11 && A5==12 && PIN_BOOT_B0==46 && PIN_BOOT_B1==0,
              "Nano analog/boot labels must match the Waveshare schematic");
static_assert(digitalPinToGPIONumber(11)==11 && digitalPinToGPIONumber(8)==8,
              "Arduino GPIO arguments must not be remapped");
#endif
