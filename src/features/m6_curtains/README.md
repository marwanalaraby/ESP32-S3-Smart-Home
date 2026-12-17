# M6 curtains module

Current S2C code: existing FSM/limits/light qualification/half-step planner, real ULN2003 masked GPIO backend, common resource permission and asynchronous BH1750 transport. Default motor/limit/BH1750 gates remain false; direction, wiring, mechanical/thermal acceptance and measured travel/stopping data are uncommissioned. No boot homing or physical motion occurred.

Shared Wi-Fi/dashboard, time, schedules and persistence are implemented. [Current M6 documentation](../../../docs/m6-implementation.md), [architecture](../../../docs/architecture.md) and [driver contracts](../../../docs/production-drivers.md) distinguish code/compilation from physical acceptance. Older deferred-service/inhibited-backend descriptions are historical, not current status.
