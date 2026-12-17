# M2 current implementation - S2C

M2 uses its own HC-SR501 PIR, a KY-018 on ADC1 GPIO1, the owned RBS16464 two-channel low-trigger module and the purchased seven-pixel WS2812B ring. Existing Manual/Automatic logic, scene/master/channel/color/brightness requests, LDR hysteresis/freshness/calibration, PIR warm-up/inactivity and schedules remain.

The selected relay interface is an independent qualified relay supply plus two external NPN sinks: GPIO21/47 HIGH -> module input LOW. Supply tolerance/input/clamp/reset/current remain unknown, so gates/profiles deny physical use. Direct-low GPIO handling is a different conditional profile requiring additional logic acceptance. Unpurchased Grove/LVC remains fallback only. Requested/computed state, last successful GPIO, commanded module input, transport success and actual contacts are separate; contacts remain Unknown.

RGB uses GPIO7/D4 RMT data and GPIO38/D11 isolated HCT/OE. Production payload is exactly 21 GRB bytes / 169 symbols; initial zero, brightness scaling, OFF/shutdown, one in-flight frame and bounded latest intent are tested. Actual chip revision is unknown; known V6 timing is not assigned by inference. HCT rail-loss/back-power remains blocked. Software/OE cannot prove physical darkness.

Networking, authenticated dashboard, SNTP, Berlin weekly schedules, durable claims and persistence are implemented. Sensor/relay/RGB gates remain false; default LDR calibration is unverified. E2 uses a physically separate PIR. No circuit or component was tested electrically.

See [driver contracts](production-drivers.md), [compatibility](actual-component-compatibility.md), [BOM](bom.md), [API](api-reference.md), [validation](validation.md) and [commissioning](hardware-commissioning.md). Legacy API keys named strip refer to the current ring; no unnecessary dashboard redesign was made.
