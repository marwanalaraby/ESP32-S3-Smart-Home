# M2 lighting

Actual S2C hardware: independent PIR/LDR, owned RBS16464 relay through conditional NPN sinks and a seven-pixel WS2812B ring (21 bytes / 169 symbols). Real GPIO/RMT sequencers are integrated; qualified physical gates remain false. Exact relay supply/input and ring/HCT power-order qualification remain pending. See [M2 implementation](../../../docs/m2-implementation.md), [contracts](../../../docs/production-drivers.md) and [actual BOM](../../../docs/bom.md). Legacy strip API names refer to the ring; shared networking/time/scheduling/persistence are implemented.
