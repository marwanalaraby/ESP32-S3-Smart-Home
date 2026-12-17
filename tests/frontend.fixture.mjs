// Synthetic browser/API contract fixture only. This is not device evidence,
// production dashboard fallback data, or a credential provisioned on hardware.
export function makeServices() {
  return {
    schema: 1, sequence: 0, epoch: 1, revision: 1,
    storage: { state: 'ready', ready: true, writable: true, pending: false },
    time: { trusted: false, reason: 'not_synchronized', timezone: 'Europe/Berlin', generation: 0, utc: null, local: null, last_sync_utc: null },
    configuration: { e2_timeout_ms: 10000,
      m2: { timeout_ms: 10000, threshold: 1800, hysteresis: 200, polarity: 'higher', calibrated: false, automatic: false, r1: false, r2: false, strip: false, r: 255, g: 255, b: 255, brightness: 64 },
      m6: { dark_lux: 100, bright_lux: 500, stable_ms: 2000, cooldown_ms: 5000, automatic: false } },
    schedules: [], operations: [], scheduled_results: [],
  };
}
export function makeStatus() {
  return {
    schema: 1, session: '0123456789abcdef0123456789abcdef', sequence: 1,
    system: { firmware: 'Browser fixture / 0.7.1-s2c', uptime_ms: 12345000, free_heap: 187000, free_psram: 8000000, hardware_ready: false, resource_arbiter: 'idle', commissioning_schema: 1, physical_qualification_available: false },
    network: { state: 'connected', connected: true, ip: '192.0.2.10', epoch: 1, retry_ms: 0 },
    e2: { initialized: true, phase: 'ready', motion: null, light_logical: false, timeout_ms: 10000,
      hardware_enabled: false, sensor_available: false, sensor_valid: false, physical: 'unknown' },
    m2: { initialized: true, mode: 'manual', pir: { available: false, valid: false, warming: true, motion: null },
      ldr: { available: false, valid: false, raw: null, ambient: 'unknown', calibrated: false },
      requested: { relay1: false, relay2: false, strip: false, red: 255, green: 255, blue: 255, brightness: 64 },
      computed: { relay1: false, relay2: false, strip: false, red: 255, green: 255, blue: 255, brightness: 64 },
      physical: { relay1: 'unknown', relay2: 'unknown', strip: 'unknown', feedback_available: false, hardware_enabled: false, relay_component: 'rbs16464_hl52_3v', relay_interface: 'rbs16464_npn_sink', rgb_component: 'ws2812b_ring_7', rgb_pixels: 7, rgb_payload_bytes: 21, rgb_symbols: 169, rgb_revision_qualified: false, relay_driver_implemented: true, strip_driver_implemented: true, relay_driver_compiled: true, strip_driver_compiled: true, last_gpio1: null, last_gpio2: null, module_input1_commanded: null, module_input2_commanded: null } },
    m6: { initialized: true, mode: 'manual', state: 'unknown_position', position: 'unknown', lux: null,
      light: { available: false, valid: false, fresh: false },
      limits: { available: false, valid: false, fresh: false, debounced: false, open: null, closed: null, endpoint: 'unknown' },
      motor: { direction: 'stopped', energize: false, driver_available: false }, fault: 'none', reason: 'limits_unavailable', stop_hold: false,
      physical: { state: 'unknown', hardware_enabled: false, driver_implemented: true, driver_compiled: true, qualified: false, transport: 'hardware_disabled', transmission_attempted: false } },
    results: [],
  };
}
