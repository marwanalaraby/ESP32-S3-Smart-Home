# M2 lighting module

Current S2B code: independent PIR/LDR controller and sensor adapter, real Branch B relay GPIO backend, real 45-byte WS2812B codec/RMT worker, and GPIO38 isolated OE sequencing. Physical activation remains false and qualification unknown. Requested/computed/last-written/transport/physical states are separate; without feedback, physical is Unknown.

Networking, dashboard, SNTP, Berlin weekly schedules and persistent configuration are implemented in shared services. [Current M2 documentation](../../../docs/m2-implementation.md) and [driver contracts](../../../docs/production-drivers.md) describe ownership, profiles and remaining electrical blockers. Earlier round records describing these services/drivers as deferred are historical. No physical circuit test occurred.
