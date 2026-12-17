#pragma once
#include "output_drivers.h"
#include "async_bh1750.h"

namespace hardware {
// Functions return Arduino SDK implementations on ESP32 and injected spies in
// native adapter tests. Merely obtaining an object never performs physical I/O.
GpioTransport &productionGpio();
RmtTransport &productionRmt();
I2cTransport &productionI2c();
Board compiledBoard();
} // namespace hardware
