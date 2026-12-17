# Deferred physical qualification - S2C

No connection, port probing, upload, sampling or energization is authorized in S2C. Seven gates remain false; immutable qualification defaults have unknown IDs, record/revision zero and no measured calibration. User reports a later instructor-approved physical evaluation period; submitted-artifact amendment rules remain separate.

Before any separately authorized hardware work, identify actual part markings/revisions and use a borrowed meter, current-limited supply and scope. Inspect Nano R8/memory/SJ1/USB paths, external positive separation, DC protection/ratings and common-ground returns. Never power Nano VIN from 5V or tie laptop/external positives.

Qualify each independent PIR, KY-018 divider/polarity/calibration and GY-302 regulator/DVI/pullups/address. For CSM40510F, establish COM/NC/NO by manufacturer drawing, actual markings and power-removed continuity; verify both endpoints, open wire, noise and the limitations of shorts/welded NC. Do not invent numerical pad IDs or low-current reliability.

For RBS16464, obtain accepted module VCC limits before choosing REG1. Trace driver/flyback, measure input thresholds/current, OFF/individual/both-channel current, reset/brownout/both rail orders, contact continuity and low-voltage load behavior. NPN sinks are neither galvanic isolation nor unconditional unpowered-input protection. The <=5mA sink contract and independent nominal3V supply are conditional design assumptions, not measurements. No trial 5V or Nano3V3 powering.

Identify exact seven-pixel ring/LED revision and HCT manufacturer. Qualify TTL/data/OE behavior, reset/latch/GRB waveform, both rail orders/back-power, inrush/current and brightness cap. The Soldered board BOM's generic WS2812B description does not prove V6. OE disabled or zero frame does not prove dark pixels.

Qualify five individual LED branches/MOSFET/default-OFF behavior, then ULN input/clamp wiring, motor voltage/windings/phase order/direction and secured mechanism. Record travel steps/time both ways, interval/budgets, stopping latency/margin, thermal limits and release backdrive before entering a commissioned profile. No physical homing from assumed direction.

Device tests must cover STOP/raw limits, stuck I2C, RMT abort/quiescence, resource contention, Wi-Fi/clock loss, NVS/cache interference, reset and no replay. Measure actual memory watermarks and latencies. Host tests and CPU separation do not establish physical timing. Retain part/circuit/source IDs, setup/instruments, measurements, acceptance criteria and reviewer/date. No HTTP/NVS route creates qualification.
