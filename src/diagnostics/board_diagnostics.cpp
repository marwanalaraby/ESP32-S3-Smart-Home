#include <Arduino.h>
#include <esp32s3/spiram.h>
#include <esp_system.h>
#include <esp_heap_caps.h>
#include "app_config.h"
#include "gpio_config.h"
#include "target_contract.h"
#include "nvs_startup_policy.h"

// Separate, compile-only commissioning image. No feature adapters, application
// configuration/Wi-Fi, GPIO reads/writes, LED animation or I2C. Framework NVS
// startup remains, with the no-autoformat guard linked explicitly.
// Native USB is its only external interface. Round 7A does NOT upload it.
namespace {
std::uint32_t lastLine=0;
unsigned row=0;
const char* const names[]={"E2 PIR/A3","E2 LED/D2","M2 PIR/D3","M2 LDR/A0",
    "M2 relay1/D10","M2 relay2/D12","M2 strip/D4","M2 OE/D11","M6 SDA/A4","M6 SCL/A5",
    "M6 IN1/D5","M6 IN2/D6","M6 IN3/D7","M6 IN4/D8","M6 OPEN/A6","M6 CLOSED/A7"};
}
void setup() {
    Serial.begin(115200);
    Serial.setTxTimeoutMs(0);
}
void loop() {
    const auto now=millis();
    if (!Serial || static_cast<std::uint32_t>(now-lastLine)<250) return;
    char line[160]; int length=0;
    switch(row) {
    case 0: length=snprintf(line,sizeof(line),"[DIAG] %s | no peripheral I/O | native GPIO API\n",board_profile::kName); break;
    case 1: length=snprintf(line,sizeof(line),"[DIAG] chip=%s rev=%u reset=%d NVS init=%d\n",ESP.getChipModel(),static_cast<unsigned>(ESP.getChipRevision()),static_cast<int>(esp_reset_reason()),startup_storage::observedInitializationResult()); break;
    case 2: length=snprintf(line,sizeof(line),"[DIAG] flash=%u expected=%u speed=%u\n",ESP.getFlashChipSize(),app_config::kExpectedFlashBytes,ESP.getFlashChipSpeed()); break;
    case 3: length=snprintf(line,sizeof(line),"[DIAG] PSRAM initialized=%u capacity=%u expected=%u\n",psramFound()?1U:0U,psramFound()?esp_spiram_get_size():0U,app_config::kExpectedPsramBytes); break;
    case 4: length=snprintf(line,sizeof(line),"[DIAG] free heap=%u free PSRAM=%u min internal heap=%u\n",ESP.getFreeHeap(),ESP.getFreePsram(),heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)); break;
    default: {
        const auto i=row-5;
        length=snprintf(line,sizeof(line),"[DIAG] %s -> GPIO%u (table only; pin not sampled/driven)\n",names[i],board_pins::kAssignedPins[i]);
        break;
    }
    }
    if (length>0 && length<static_cast<int>(sizeof(line)) && Serial.availableForWrite()>=length &&
        Serial.write(reinterpret_cast<const uint8_t*>(line),length)==static_cast<std::size_t>(length)) {
        lastLine=now; row=(row+1)%20;
    }
}
