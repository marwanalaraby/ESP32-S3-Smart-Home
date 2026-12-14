# M6 - smart curtains / blinds

Round 4 implements pure curtain control, qualified BH1750/limit evidence, a bounded logical step planner, an inhibited motor backend and an Arduino owner. See [M6 implementation](../../../docs/m6-implementation.md) for the complete FSM, API, configuration, safety gates and test evidence.

The controller starts Manual/UnknownPosition with no motion. Endpoint evidence, requested movement and physical output status are separate. No motor GPIO driver exists; physical state remains unknown. BH1750 and limit acquisition are disabled, direction unverified and homing unconfigured. No physical homing, firmware upload or hardware test has occurred.

Future commands must be serialized through `Curtains::control()` in loop context. The module owns only its GPIO allocation and never changes E2/M2 state. Networking, civil-time service, physical commissioning and electrical motor implementation remain deferred.
