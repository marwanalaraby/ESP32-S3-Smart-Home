#include "adapter_stubs/Arduino.h"
#include "adapter_stubs/Wire.h"
#include "../src/features/e2_hallway/e2_hallway.h"
#include "../src/features/m2_lighting/m2_lighting.h"
#include "../src/features/m6_curtains/m6_curtains.h"
#include <cstdio>

namespace transport_spy {
unsigned pinModes=0,reads=0,writes=0,adcCalls=0,wireCalls=0,rmtCalls=0;
std::uint32_t now=0;
void reset() { pinModes=reads=writes=adcCalls=wireCalls=rmtCalls=0; }
}
SerialSpy Serial;
WireSpy Wire;
namespace {
unsigned passed=0,failed=0;
void check(bool value,const char* name) { std::printf("%s: %s\n",value?"PASS":"FAIL",name); if(value)++passed;else++failed; }
bool untouched() { return !transport_spy::pinModes && !transport_spy::reads && !transport_spy::writes && !transport_spy::adcCalls && !transport_spy::wireCalls && !transport_spy::rmtCalls; }
}
int main() {
    e2::Hallway hallway; m2::Lighting room; m6::Curtains curtain;
    transport_spy::reset(); hallway.begin(0); room.begin(0); curtain.begin(0);
    check(untouched(),"actual Arduino adapter startup performs no GPIO ADC or I2C access while inhibited");
    check(!hallway.hardwareIoEnabled() && !room.sensorReadingsEnabled() && !room.outputStatus().outputTransmissionAttempted &&
        !curtain.outputStatus().transmissionAttempted,"actual adapter boundaries report disabled rather than successful physical initialization");
    check(room.status().mode==m2::Mode::Manual && curtain.status().mode==m6::Mode::Manual &&
        curtain.status().position==m6::Endpoint::Unknown && !curtain.status().motor.energize,"safe startup never rearms modes position or motion");
    for (unsigned t=0;t<=100000;t+=10) {
        transport_spy::now=t; hallway.update(t); room.update(t); curtain.update(t);
    }
    check(untouched(),"one hundred seconds of actual adapter polling cannot bypass disabled hardware gates");
    check(!room.status().pirValid && !room.status().ldrValid && !curtain.status().limits.available &&
        !curtain.status().light.available,"disabled adapters cannot fabricate sensor measurements from hostile spy return values");
    check(room.control().setMaster(true),"logical Manual lighting request still works through existing controller");
    transport_spy::now=100010; room.update(100010);
    check(room.status().computed.relay1On && room.status().computed.relay2On && room.status().computed.stripOn &&
        untouched() && !room.outputStatus().outputTransmissionAttempted,"logical all-on intent never transmits relay or RGB signals");
    check(curtain.control().command(100010,m6::Command::Open)==m6::Result::Rejected &&
        !curtain.status().motor.energize && untouched(),"unverified driver and limits prevent a motor request at the production owner");
    check(hallway.setTimeoutMs(1),"hallway timeout remains independently configurable without enabling I/O");
    hallway.begin(100020); room.begin(100020); curtain.begin(100020);
    check(untouched() && !room.status().computed.stripOn && !curtain.status().motor.energize &&
        curtain.status().position==m6::Endpoint::Unknown,"adapter reinitialization cannot restore active output intent or touch hardware");
    transport_spy::now=0xfffffff0U; hallway.update(transport_spy::now); room.update(transport_spy::now); curtain.update(transport_spy::now);
    transport_spy::now=25; hallway.update(25); room.update(25); curtain.update(25);
    check(untouched() && !curtain.outputStatus().transmissionAttempted,"millis rollover cannot revive a disabled physical transport");
    std::printf("Hardware adapter results: %u passed, %u failed\n",passed,failed);
    return failed?1:0;
}
