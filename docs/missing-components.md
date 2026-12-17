# Additional parts and tools - S2C

Use the consolidated [practical BOM](bom.md). The actual purchased list is authoritative; no purchase occurred. The owned RBS relay is the main conditional design, with an independent regulator and two NPN sinks. Seeed/LVC is an unowned alternative, not a mandatory replacement. The owned RGB component is a seven-pixel ring.

Required assembly functions include a qualified E2 MOSFET/adapter, three NPN interfaces and their base/default-OFF bias resistors, limit/motor/PIR/data biases, relay supply and stability capacitors, protected distribution/DC disconnect, mechanical mounts and two separate relay demonstration loads. The ten owned 330-ohm resistors cover nine allocated positions; all five owned LEDs remain E2. Single owned 100nF bypass goes to HCT, single 1000uF reservoir to ring. Inspect onboard bypass/pullups before ordering duplicates.

Exact regulator supply limits/current/part/caps, fuse coordination and HCT power-order solution remain unresolved rather than replaced by guessed parts. Borrow a multimeter, current-limited supply, scope and soldering/inspection access. The user owns no multimeter. No extra sensor or bonus feature is proposed.
