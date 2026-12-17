#include "gpio_config.h"
#include "app_config.h"
#include "e2_config.h"
#include "m2_hardware_config.h"
#include "m6_hardware_config.h"
#include "nvs_startup_policy.h"
// Reproduce Arduino binary.h's legacy names before loading our variant.
#define B0 0
#define B1 1
#include "../variants/waveshare_esp32_s3_nano/pins_arduino.h"
#include <cstdio>

namespace {
unsigned passed=0,failed=0;
void check(bool value,const char* name) { std::printf("%s: %s\n",value?"PASS":"FAIL",name); if(value)++passed;else++failed; }
}
int main() {
    // Frozen reference from schematic JP1/JP2, independently checked against
    // actual variant aliases and the API-number conversion used in docs.
    const unsigned referenceD[]={44,43,5,6,7,8,9,10,17,18,21,38,47,48};
    const unsigned referenceA[]={1,2,3,4,11,12,13,14};
    const unsigned variantD[]={D0,D1,D2,D3,D4,D5,D6,D7,D8,D9,D10,D11,D12,D13};
    const unsigned variantA[]={A0,A1,A2,A3,A4,A5,A6,A7};
    for (unsigned i=0;i<14;++i) check(nano_board::digital(i)==referenceD[i] && variantD[i]==referenceD[i] &&
        nano_board::fromArduinoNumber(i)==referenceD[i],"printed D header maps to the correct native API pin");
    for (unsigned i=0;i<8;++i) check(nano_board::analog(i)==referenceA[i] && variantA[i]==referenceA[i] &&
        nano_board::fromArduinoNumber(i+17)==referenceA[i],"printed A header maps to the correct native API pin");
    check(PIN_BOOT_B0==46 && PIN_BOOT_B1==0 && !board_pins::allowed(PIN_BOOT_B0) && !board_pins::allowed(PIN_BOOT_B1),"printed boot pads remain excluded despite having explicit nonconflicting aliases");
    check(nano_board::fromArduinoNumber(14)==255 && nano_board::fromArduinoNumber(16)==255 &&
        nano_board::fromArduinoNumber(25)==255 && nano_board::digital(14)==255 && nano_board::analog(8)==255,"invalid Nano indices do not become GPIOs or onboard RGB channels");
    check(D5==8 && D5!=5 && A4==11 && A4!=21,"ambiguous numeric Nano indices are deliberately not the GPIO API contract");
    bool reserved=true;
    const unsigned excluded[]={0,3,15,16,18,19,20,26,27,28,29,30,31,32,33,34,35,36,37,39,40,41,42,43,44,45,46,48,255};
    for (auto pin:excluded) if (board_pins::allowed(static_cast<std::uint8_t>(pin))) reserved=false;
    check(reserved,"straps USB memory UART LEDs inaccessible and high-glitch pins are rejected");
    check(board_pins::kAssignmentCount==16 && board_pins::validAssignments(board_pins::kAssignedPins,16),"all sixteen Nano assignments are unique and project-eligible");
    check(board_pins::kM2StripEnable==D11 && D11==38,"RGB OE is independently assigned to nativeGPIO38/D11");
    const std::uint8_t duplicate[]={4,4},usb[]={4,19},strap[]={4,3},inaccessible[]={4,16},led[]={4,48};
    check(!board_pins::validAssignments(duplicate,2) && !board_pins::validAssignments(usb,2) &&
        !board_pins::validAssignments(strap,2) && !board_pins::validAssignments(inaccessible,2) &&
        !board_pins::validAssignments(led,2),"invalid proposed wiring cannot pass the production assignment validator");
    check(board_pins::kE2Pir==A3 && board_pins::kM2Pir==D3 && board_pins::kE2Pir!=board_pins::kM2Pir,"TA PIR condition has separate header pins and separate GPIOs");
    check(board_pins::kM2Ldr==A0 && nano_board::adc1Channel(board_pins::kM2Ldr)==0 &&
        nano_board::adc1Channel(11)==-1 && nano_board::adc1Channel(0)==-1,"LDR remains ADC1 channel zero and ADC2 cannot substitute");
    check(board_pins::kM6Sda==SDA && SDA==11 && board_pins::kM6Scl==SCL && SCL==12,"BH1750 uses Nano A4 A5 without remapping");
    check(board_pins::kM6MotorIn1==D5 && board_pins::kM6MotorIn2==D6 &&
        board_pins::kM6MotorIn3==D7 && board_pins::kM6MotorIn4==D8,"motor inputs occupy consecutive printed D5 through D8");
    check(board_pins::kM6LimitOpen==A6 && board_pins::kM6LimitClosed==A7,"limit inputs use adjacent analog-capable digital headers");
    check(app_config::kExpectedFlashBytes==16777216 && app_config::kExpectedPsramBytes==8388608 &&
        board_profile::kNativeUsbConsole,"intended target capacity and serial profile match Nano not legacy DevKit");
    check(!e2_config::kHardwareIoEnabled && !m2_hardware_config::kSensorReadingsEnabled &&
        !m2_hardware_config::kRelayHardwareEnabled && !m2_hardware_config::kStripHardwareEnabled &&
        !m6_hardware_config::kBh1750HardwareEnabled && !m6_hardware_config::kLimitHardwareEnabled &&
        !m6_hardware_config::kMotorHardwareEnabled,"board migration cannot enable any physical feature path");
    check(startup_storage::initializationResult(0,10,11,12)==0 &&
        startup_storage::initializationResult(13,10,11,12)==13,"NVS startup guard preserves success and unrelated errors");
    check(startup_storage::initializationResult(10,10,11,12)==12 &&
        startup_storage::initializationResult(11,10,11,12)==12,"NVS full-page and newer-version errors cannot trigger framework reformat");
    check(B0==0 && B1==1 && PIN_BOOT_B0==46 && PIN_BOOT_B1==0,"boot-pad aliases coexist with actual Arduino binary literal macros");
    std::printf("Nano pin results: %u passed, %u failed\n",passed,failed);
    return failed?1:0;
}
