# Outstanding components and tools - S2B

No purchasing or physical activation is authorized. Confirm actual inventory first; ordered is not received, and received is not qualified. The user owns no multimeter. Borrow laboratory instruments, including a meter, scope, current-limited supply and soldering/inspection equipment before physical tests.

- Proposed Branch B: Seeed 103020132 relay, SN74LVC2T45DCUR, VSSOP adapter, Grove pigtail, decouplers, bias resistors and two separate indicator loads. These are not claimed owned or instructor-approved. The existing nominal 3 V BESTEP module remains unsupported.
- Confirm the 15-pixel strip revision, HCT125N, two NC switches, five white LEDs, individual 330-ohm resistors and regulated 5 V / 3 A supply. Identify actual manufacturer, pin order, quantities and ratings.
- E2 candidate: IRLML2502 on a soldered SOT-23 adapter, 330-ohm gate resistor and 100k pulldown. RGB candidate: 2N3904, 2.2k base resistor, 100k base bias, 10k OE pullup, 330-ohm data resistor and reviewed 10k data biases.
- Sensor/motor/limit series and bias resistors, optional I2C pullups after inspection of onboard resistors, local bypass and reservoir capacitors.
- Qualified DC main/branch fuses and holders, accessible actuator disconnect, rated barrel/terminals, distribution expansion, insulation, labels and strain relief. Do not route aggregate actuator current through breadboards or Dupont jumpers.
- Rigid motor/switch mounts, coupler, spool, guides, stops and secured mechanics against release backdrive. Measure travel, stopping margin and thermal operation before commissioning.

HCT rail-loss/back-power behavior and actual strip identity remain unresolved. No software flag substitutes for qualification. See [inventory](hardware-inventory.md), [power](power-distribution.md) and [production contracts](production-drivers.md). S3 must establish exact BOM and ratings before the final KiCad diagram; no replacement purchases are implied.
