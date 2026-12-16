# Power distribution and budget - Round 7A

**Design proposal, not wiring approval. No voltage/current/temperature has been measured.** All loads remain low-voltage DC, disconnected and software-inhibited. Never use relay contact mains ratings as project permission.

## Nano power paths

The [actual-board schematic](https://files.waveshare.com/wiki/ESP32-S3-Nano/ESP32-S3-Nano-Schematic.pdf) shows VUSB feeding VIN through D3 PMEG6020AELRX, with SJ1 drawn CLOSED across that path. The VBUS header is the USB-positive net, not an independently regulated/protected5 V output. A closed jumper can bypass diode reverse isolation. Delivered revision/jumper state must be checked; do not cut/rework it without a separate reviewed procedure.

[Waveshare](https://docs.waveshare.com/ESP32-S3-Nano) specifies VIN 6..21 V. [MP2322](https://www.monolithicpower.com/en/products/power-management/switching-converters-controllers/mp2322.html) IC specifications do not independently qualify the whole board outside that range. The3.3 V converter's1 A headline is not spare capacity for coils or strip loads. Board current, thermal margin and reverse-current behavior remain unknown.

| Mode | Positive supplies | Allowed design boundary for later review |
| --- | --- | --- |
| Board-only development | PC USB to Nano only | Nothing external on VIN/VBUS/3V3 or signal pins; first commissioning mode |
| Later isolated-subsystem development | PC USB powers Nano; separate regulated external5 V powers actuator/sensor branches | Common reference ground after checks; **no join of either positive rail to Nano VIN/VBUS/3V3**; verified interfaces/sequence prevent signal back-power |
| Future standalone full system | One verified external source feeds approved USB power connector/cable for Nano and separate fused branches | No PC-positive source connected; do not improvise a VIN 5 V feed. USB/data power separation needs a separately reviewed adapter if simultaneous debugging is needed |
| VIN alternative | Correctly regulated documented VIN supply, with all USB-positive paths safely isolated | Not selected for this5 V project; no instruction to add a higher-voltage source now |

A common ground is not permission to join two power outputs. Do not use a normal USB cable plus external VIN/VBUS power as a power selector. A data-only/power-isolating arrangement must be verified for this native USB controller; labels alone do not prove it safe. Peripheral outputs can also back-power an unpowered Nano or HCT through signal protection diodes. Power down/disconnect signal branches or use qualified isolation before either side loses its rail.

## Branch distribution

Proposed topology for a later approved assembly:

```text
verified5 V source -> main DC fuse -> master disconnect -> +5 V distribution
                                                     -> strip branch fuse -> strip/HCT5 V
                                                     -> motor branch fuse -> ULN2003/motor5 V
                                                     -> relay branch fuse -> approved3.0 V regulator -> relay VCC
                                                     -> sensor/light branches as individually reviewed
                                                     -> approved USB power feed only in standalone mode
source GND -> ground distribution -> separate load returns and Nano/sensor reference
```

Keep motor/strip/relay returns out of Nano ground jumpers and sensor wiring. Place power-entry capacitors at loads, not at the far end of long breadboard rails. Route I2C/limit/PIR signals away from coil/data-current loops. Do not use solderless breadboard rails or thin Dupont leads for aggregate strip, motor, relay or 3 A supply current. Use the breadboards for verified signal and low-current indicator circuits.

The existing0.5 mm2 copper pair is suitable to evaluate for short low-voltage distribution, subject to insulation, terminations, heating and fuse ratings. With copper resistivity assumed0.0175 ohm mm2/m, a pair with one-way lengthL has approximately 0.07L ohm. At0.5 m and 3 A, drop is 0.105 V; at 1 m,0.21 V, before connector losses. This is a room-temperature estimate, not a cable measurement. Do not use the entire10 m as a high-current extension.

The [WAGO221-415 specification](https://www.wago.com/global/installation-terminal-blocks-and-connectors/splicing-connector-with-levers/p/221-415) accepts the planned fine-stranded0.5 mm2 conductor; follow its11 mm strip-length data and inspect no exposed strands. A five-way connector has five electrically common terminals, not five positive/negative pairs. Two blocks can form one positive and one ground junction but may not provide enough separate returns/branches. The selected expanded star layout needs at least seven connection positions per rail; two additional linked five-way blocks (or a suitable fused DC distribution block) address this. Never put positive and ground into the same commoned connector.

## Conservative planning budget

All values below are **engineering allowances/reference calculations**, not received-part maxima. Simultaneous full-white strip, two motor phases, both relays and wireless activity are included. The relay row is an explicit0.30 A reserve at nominal 3 V, not a JQC3F/HL-52 rating.

| Branch | Planning basis | Equivalent source5 V current |
| --- | --- | ---: |
|15-pixel strip |15x60 mA traditional full-white assumption; actual revision unknown |0.900 A|
|5 V motor and driver |Two-phase reference, rounded allowance including indicators |0.250 A|
|Relay3 V branch |3 V x0.30 A / (5 V x0.80 assumed converter efficiency) |0.225 A|
|Nano/controller |Reserve including wireless/carrier, equivalent source current |0.500 A|
|Sensors |Conservative reserve; confirm PIRs and breakout overhead |0.050 A|
|Buffer/interface logic |Includes HCT static/switching and bias allowance |0.020 A|
|Five white LED branches |Rounded external-light allowance |0.050 A|
|**Subtotal**|Explicit sum|**1.995 A /9.975 W**|
|**With25% reserve**|1.995x1.25|**2.494 A /12.47 W**|

The stated5 V3 A adapter exceeds this assumed budget, **but adequacy is not established** until actual peaks, rail tolerance, current limits, conversion efficiency, thermal conditions and inrush are recorded. In PC-USB development the controller is supplied separately and must not be accidentally joined to the external-positive rail. Currents from 3 V and 5 V rails must be converted by power/efficiency before summation.

The [Kiatronics/Welten5 V motor reference](https://robotix.ah-oui.org/user_docs/dos08/28BYJ-48.pdf) lists50 ohm +/-7% at 25 C. At an assumed5.25 V and 46.5 ohm, two coils draw at most about 0.226 A ignoring driver drop; four accidentally energized coils would be about 0.452 A plus board overhead. Neither describes a measured received motor. The existing logical planner allows one/two phases, but a wiring/driver fault can invalidate that model. ULN saturation loss reduces motor torque and heats the driver; both require measurement.

Use the full strip reserve for electrical design even if future software caps brightness. A proposed initial brightness cap of32/255 and all-off startup reduce intended demand, but invalid data, retained pixel state or firmware faults can bypass software expectations. No brightness cap or RGB backend is currently driving hardware.

## Protection and shutdown

Provide a DC-rated main fuse no greater than the weakest supply/wire/connector path permits, plus separately protected load branches. Candidate values for measurement review are main<=3 A, strip1..1.5 A, motor0.5 A and relay-converter input0.5 A; choose final characteristics after measuring continuous/inrush demand and actual wiring ratings. Fuses protect conductors, not delicate GPIOs, and a3 A supply may current-limit before a fuse opens. Prefer a current-limited bench source for first tests, borrowed if needed.

Use an accessible DC-rated actuator-supply disconnect and lightweight mechanical stops; software/network STOP is cooperative and cannot remove power from a failed transistor. Determine safe behavior when the motor releases, not just when coils energize. Shutdown should first request safe OFF/STOP, then remove actuator power while interfaces remain in reviewed safe states; avoid signals into an unpowered controller/buffer. Brownout/reset must not restore modes, position or active intent. Verify sequences with loads disconnected before any physical feature test.
