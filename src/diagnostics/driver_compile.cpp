// COMPILE-ONLY verification image. Never upload as part of software verification.
// The linker retains this probe; setup/loop never invoke it. Even an accidental
// probe call uses the real default-false gates and uncommissioned profile.
#include <Arduino.h>
#include "target_contract.h"
#include "gpio_config.h"
#include "commissioned_profile.h"
#include "hardware/esp_transports.h"
#include "features/m2_lighting/m2_outputs.h"
#include "features/m6_curtains/m6_motor.h"

extern "C" __attribute__((used, noinline)) unsigned smart_home_driver_compile_probe() {
    auto &gpio = hardware::productionGpio();
    auto &rmt = hardware::productionRmt();
    auto &i2c = hardware::productionI2c();
    static hardware::ResourceArbiter arbiter;
    static m2::Outputs room;
    static m6::MotorOutputs motor;
    static hardware::AsyncBh1750 sensor;
    room.attach(&gpio, &rmt, &arbiter, hardware::compiledBoard(), commissioned::profile());
    room.begin(0);
    room.apply({false, false, false, 0, 0, 0, 0}, 0);
    motor.attach(&gpio, &arbiter, hardware::compiledBoard(), commissioned::profile());
    motor.begin();
    motor.apply({0, false, false, false, 0, m6::Direction::Stopped}, 0);
    sensor.begin(0, &i2c, false, commissioned::profile());
    m6::LightFrame sample;
    std::uint32_t at = 0;
    sensor.poll(0, sample, at);
    return static_cast<unsigned>(room.status().relayTransport) +
           static_cast<unsigned>(motor.status().transportState);
}
void setup() {}
void loop() { delay(1); } // No probe, GPIO, peripheral worker or network startup.
