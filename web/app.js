export const POLL_INTERVAL_MS = 1500;
export const STATUS_FRESHNESS_MS = 4500;
export const REQUEST_TIMEOUT_MS = 3000;
export const RESULT_WAIT_MS = 8000;

export function validToken(value) {
  return typeof value === 'string' && /^[A-Za-z0-9_-]{32,64}$/.test(value);
}

export function timeoutFromSeconds(value) {
  const text = String(value).trim();
  if (!/^\d+(?:\.\d{1,3})?$/.test(text)) throw new Error('Use seconds with up to three decimal places.');
  const milliseconds = Math.round(Number(text) * 1000);
  if (!Number.isSafeInteger(milliseconds) || milliseconds < 1 || milliseconds > 3600000) {
    throw new Error('Choose a timeout between 0.001 and 3600 seconds.');
  }
  return milliseconds;
}

function integer(value, min, max, label) {
  if (!Number.isInteger(value) || value < min || value > max) throw new Error(`${label} is outside its allowed range.`);
  return value;
}

export function makeCommand(feature, action, values = {}) {
  const command = { feature, action };
  if ((feature === 'm2' || feature === 'm6') && action === 'mode') {
    if (!['manual', 'automatic'].includes(values.value)) throw new Error('Choose Manual or Automatic mode.');
    return { ...command, value: values.value };
  }
  if (feature === 'e2' && action === 'timeout') return { ...command, value: integer(values.value, 1, 3600000, 'Timeout') };
  if (feature === 'm2' && ['master', 'strip', 'relay'].includes(action)) {
    if (typeof values.value !== 'boolean') throw new Error('An ON or OFF value is required.');
    if (action === 'relay') return { ...command, channel: integer(values.channel, 1, 2, 'Relay channel'), value: values.value };
    return { ...command, value: values.value };
  }
  if (feature === 'm2' && action === 'brightness') return { ...command, value: integer(values.value, 0, 255, 'Brightness') };
  if (feature === 'm2' && action === 'color') return {
    ...command, red: integer(values.red, 0, 255, 'Red'), green: integer(values.green, 0, 255, 'Green'), blue: integer(values.blue, 0, 255, 'Blue'),
  };
  if (feature === 'm6' && ['open', 'close', 'stop', 'clear_fault'].includes(action)) return command;
  throw new Error('This control is not supported.');
}

export function hexToRgb(hex) {
  if (typeof hex !== 'string' || !/^#[0-9a-f]{6}$/i.test(hex)) throw new Error('Choose a valid RGB color.');
  return { red: parseInt(hex.slice(1, 3), 16), green: parseInt(hex.slice(3, 5), 16), blue: parseInt(hex.slice(5, 7), 16) };
}

export function rgbToHex(value) {
  const bytes = [value?.red, value?.green, value?.blue];
  return bytes.every(v => Number.isInteger(v) && v >= 0 && v <= 255)
    ? `#${bytes.map(v => v.toString(16).padStart(2, '0')).join('')}` : '#ffffff';
}

export function humanize(value) {
  if (typeof value !== 'string' || !value) return 'Unknown';
  return value.replace(/_/g, ' ').replace(/^./, c => c.toUpperCase());
}

export function formatUptime(milliseconds) {
  if (!Number.isFinite(milliseconds) || milliseconds < 0) return '—';
  const seconds = Math.floor(milliseconds / 1000);
  const days = Math.floor(seconds / 86400);
  const hours = Math.floor(seconds % 86400 / 3600);
  const minutes = Math.floor(seconds % 3600 / 60);
  return days ? `${days}d ${hours}h ${minutes}m` : hours ? `${hours}h ${minutes}m` : `${minutes}m ${seconds % 60}s`;
}

const object = value => value !== null && typeof value === 'object' && !Array.isArray(value);
const bool = value => typeof value === 'boolean';
const unsigned = value => Number.isSafeInteger(value) && value >= 0;
const shortString = value => typeof value === 'string' && value.length <= 128;
const optionalBool = value => value === null || bool(value);
const mode = value => value === 'manual' || value === 'automatic';
function lightingState(value) {
  return object(value) && ['relay1', 'relay2', 'strip'].every(key => bool(value[key])) &&
    ['red', 'green', 'blue', 'brightness'].every(key => Number.isInteger(value[key]) && value[key] >= 0 && value[key] <= 255);
}

export function validStatus(value) {
  if (!object(value) || value.schema !== 1 || typeof value.session !== 'string' ||
      !/^[0-9a-f]{32}$/i.test(value.session) || !unsigned(value.sequence) || value.sequence > 0xffffffff) return false;
  const { system: s, network: n, e2: e, m2: l, m6: c, results } = value;
  if (![s, n, e, l, c].every(object)) return false;
  if (!shortString(s.firmware) || !['uptime_ms', 'free_heap', 'free_psram'].every(key => unsigned(s[key])) || !bool(s.hardware_ready)) return false;
  if (!shortString(n.state) || !bool(n.connected) || !(n.ip === null || shortString(n.ip)) || !unsigned(n.epoch) || !unsigned(n.retry_ms)) return false;
  if (!bool(e.initialized) || !shortString(e.phase) || !optionalBool(e.motion) || !bool(e.light_logical) ||
      !unsigned(e.timeout_ms) || !['hardware_enabled', 'sensor_available', 'sensor_valid'].every(key => bool(e[key])) || !shortString(e.physical)) return false;
  if (!bool(l.initialized) || !mode(l.mode) || ![l.pir, l.ldr, l.physical].every(object) ||
      !lightingState(l.requested) || !lightingState(l.computed)) return false;
  if (!['available', 'valid', 'warming'].every(key => bool(l.pir[key])) || !optionalBool(l.pir.motion)) return false;
  if (!['available', 'valid', 'calibrated'].every(key => bool(l.ldr[key])) ||
      !(l.ldr.raw === null || (Number.isInteger(l.ldr.raw) && l.ldr.raw >= 0 && l.ldr.raw <= 4095)) ||
      !['unknown', 'dark', 'bright'].includes(l.ldr.ambient)) return false;
  if (!['relay1', 'relay2', 'strip'].every(key => shortString(l.physical[key])) ||
      !bool(l.physical.feedback_available) || !bool(l.physical.hardware_enabled)) return false;
  if (!bool(c.initialized) || !mode(c.mode) || !shortString(c.state) || !shortString(c.position) ||
      !(c.lux === null || (Number.isFinite(c.lux) && c.lux >= 0)) || ![c.light, c.limits, c.motor, c.physical].every(object)) return false;
  if (!['available', 'valid', 'fresh'].every(key => bool(c.light[key]) && bool(c.limits[key])) ||
      !bool(c.limits.debounced) || !optionalBool(c.limits.open) || !optionalBool(c.limits.closed) || !shortString(c.limits.endpoint)) return false;
  if (!shortString(c.motor.direction) || !bool(c.motor.energize) || !bool(c.motor.driver_available) ||
      !shortString(c.fault) || !shortString(c.reason) || !bool(c.stop_hold)) return false;
  if (!shortString(c.physical.state) || !['hardware_enabled', 'driver_implemented', 'transmission_attempted'].every(key => bool(c.physical[key]))) return false;
  return Array.isArray(results) && results.length <= 8 && results.every(result => object(result) && unsigned(result.id) &&
    ['e2', 'm2', 'm6'].includes(result.feature) && ['accepted', 'rejected', 'already_at_target', 'requires_settling', 'expired', 'cancelled'].includes(result.result) && shortString(result.reason));
}

export function acceptsStatus(current, incoming) {
  if (!validStatus(incoming)) return false;
  if (!current || current.session !== incoming.session) return true;
  // The device counter is uint32. Accept only the forward half of its range,
  // including wraparound, so a delayed older snapshot cannot restore old data.
  const delta = (incoming.sequence - current.sequence) >>> 0;
  return delta !== 0 && delta < 0x80000000;
}

export function controlsFresh({ authenticated, connection, lastSuccessMs, nowMs, hidden }) {
  return Boolean(authenticated && connection === 'connected' && !hidden && Number.isFinite(lastSuccessMs) &&
    nowMs >= lastSuccessMs && nowMs - lastSuccessMs < STATUS_FRESHNESS_MS);
}

class ApiFailure extends Error {
  constructor(message, status = 0, definitive = false) { super(message); this.status = status; this.definitive = definitive; }
}

export function createDashboard({ document: doc, window: win, fetchImpl = win.fetch.bind(win), now = () => win.performance.now() }) {
  const $ = id => doc.getElementById(id);
  const state = { token: '', authenticated: false, session: '', latest: null, connection: 'disconnected', lastSuccessMs: -Infinity,
    generation: 0, requestSerial: 0, appliedSerial: 0, pollBusy: false, pollTimer: null, getAbort: null,
    sending: false, stopping: false, intents: [], dirty: new Set(), destroyed: false, wantsPoll: false };
  let servicesPanel = null;
  if (doc.getElementById('scheduling')) {
    import('/services.js').then(module => {
      if (state.destroyed) return;
      servicesPanel = module.createServicesPanel({ document: doc, window: win, api: request, fresh,
        context: () => ({ authenticated: state.authenticated, session: state.session, epoch: state.latest?.network.epoch, latest: state.latest }) });
      if (state.latest) void servicesPanel.refresh();
    }).catch(() => { doc.getElementById('services-message').textContent = 'Schedule interface unavailable. Local controls remain independent.'; });
  }
  const listeners = [];
  const on = (target, event, handler) => { target.addEventListener(event, handler); listeners.push([target, event, handler]); };
  const text = (id, value) => { $(id).textContent = String(value); };
  const onOff = value => value === true ? 'On' : value === false ? 'Off' : 'Unknown';
  const motion = (value, available, valid) => !available || !valid || typeof value !== 'boolean' ? 'Unknown' : value ? 'Detected' : 'Still';
  const validity = (available, valid, fresh = true) => !available ? 'Unavailable' : !fresh ? 'Available / stale' : valid ? 'Available / valid' : 'Available / unverified';
  const luxText = c => c.light.available && c.light.valid && c.light.fresh && Number.isFinite(c.lux) ? `${c.lux.toLocaleString(undefined, { maximumFractionDigits: 1 })} lx` : 'Unavailable';

  function notice(message, tone = 'info') {
    $('action-notice').hidden = !message;
    $('action-notice').dataset.tone = tone;
    text('action-notice', message);
  }
  function fresh() {
    return controlsFresh({ authenticated: state.authenticated, connection: state.connection,
      lastSuccessMs: state.lastSuccessMs, nowMs: now(), hidden: doc.hidden });
  }
  function syncControls() {
    const ready = fresh() && !state.sending;
    doc.querySelectorAll('[data-command-control]').forEach(control => { control.disabled = !ready; });
    doc.querySelectorAll('[data-manual-control]').forEach(control => { control.disabled = !ready || state.latest?.m2.mode !== 'manual'; });
    $('stop-button').disabled = !state.authenticated || !state.session || state.stopping;
    $('refresh-button').disabled = !state.token || state.pollBusy || doc.hidden;
    $('recovery-button').disabled = !ready || !state.latest || state.latest.m6.fault === 'none';
    $('recovery-confirm').disabled = !ready || !state.latest || state.latest.m6.fault === 'none';
    $('connect-button').hidden = state.authenticated;
    $('logout-button').hidden = !state.token;
    $('connect-button').disabled = Boolean(state.token && state.connection === 'connecting');
  }
  function connectionView() {
    let display = state.connection;
    if (state.authenticated && doc.hidden) display = 'paused';
    else if (display === 'connected' && !fresh()) display = 'stale';
    const messages = {
      disconnected: ['Not connected', 'Connect with your device access token to view live status.'],
      connecting: ['Connecting', 'Connecting to the device. Controls stay unavailable until fresh status arrives.'],
      connected: ['Live status', 'Connected locally. Commands follow controller safety checks; physical feedback is shown separately.'],
      offline: ['Connection lost', 'Connection lost. Last status is read-only. Requests are never retried automatically; STOP can still be attempted.'],
      stale: ['Status stale', 'Status is stale. Refresh before sending controls. STOP remains available with your authenticated session.'],
      paused: ['Updates paused', 'Updates are paused while this tab is hidden. Refreshing resumes when you return.'],
    };
    const [label, message] = messages[display] || messages.disconnected;
    text('connection-label', label);
    text('connection-message', message);
    $('connection-pill').dataset.state = display;
    $('connection-banner').dataset.state = display;
    if (state.latest) {
      const age = Math.max(0, Math.floor((now() - state.lastSuccessMs) / 1000));
      text('update-age', display === 'connected' ? age < 1 ? 'Updated just now' : `Updated ${age}s ago` : `Last status ${age}s ago · ${label.toLowerCase()}`);
    } else text('update-age', 'Waiting for device status');
    syncControls();
  }
  function badge(id, label, tone = '') { text(id, label); $(id).dataset.tone = tone; }
  function modes(feature, value) {
    doc.querySelectorAll(`[data-feature="${feature}"][data-action="mode"]`).forEach(button => button.setAttribute('aria-pressed', String(button.dataset.value === value)));
  }
  function renderStatus(status) {
    const { system: s, network: n, e2: e, m2: l, m6: c } = status;
    text('summary-network', n.connected ? 'Connected' : humanize(n.state));
    text('summary-ip', n.ip || 'IP address unavailable');
    text('device-address', n.ip ? `ESP32-S3 · ${n.ip}` : 'ESP32-S3 · local device');
    const availableCount = [e.sensor_available, l.pir.available, l.ldr.available, c.light.available, c.limits.available].filter(Boolean).length;
    $('summary-sensors').replaceChildren(doc.createTextNode(`${availableCount} `), Object.assign(doc.createElement('em'), { textContent: '/ 5' }));
    text('summary-hardware', s.hardware_ready ? 'Ready per device' : 'Outputs inhibited');
    text('summary-hardware-detail', s.hardware_ready ? 'Physical feedback remains separate' : 'Physical operation remains unverified');
    badge('e2-phase', humanize(e.phase), e.sensor_valid ? '' : 'warning');
    text('e2-motion', motion(e.motion, e.sensor_available, e.sensor_valid));
    text('e2-logical', onOff(e.light_logical));
    text('e2-physical', humanize(e.physical));
    text('e2-validity', validity(e.sensor_available, e.sensor_valid));
    text('e2-hardware', e.hardware_enabled ? 'Hardware I/O enabled per device · verify feedback' : 'Hardware I/O inhibited · physical operation unverified');
    text('e2-timeout-current', `${e.timeout_ms / 1000} seconds`);
    const timeoutValue = String(e.timeout_ms / 1000);
    if (state.dirty.has('e2-timeout') && $('e2-timeout').value === timeoutValue) state.dirty.delete('e2-timeout');
    if (!state.dirty.has('e2-timeout') && doc.activeElement !== $('e2-timeout')) $('e2-timeout').value = timeoutValue;

    modes('m2', l.mode); badge('m2-mode-badge', humanize(l.mode));
    for (const key of ['relay1', 'relay2', 'strip']) {
      doc.querySelector(`[data-toggle="${key}"]`).setAttribute('aria-checked', String(l.requested[key]));
      const physical = l.physical.feedback_available ? humanize(l.physical[key]) : 'Unknown';
      text(`m2-${key}-computed`, `Computed: ${onOff(l.computed[key])} · Physical: ${physical}`);
    }
    const serverHex = rgbToHex(l.requested);
    if ($('m2-color').value.toLowerCase() === serverHex) state.dirty.delete('m2-color');
    if (!state.dirty.has('m2-color') && doc.activeElement !== $('m2-color')) $('m2-color').value = serverHex;
    if (Number($('m2-brightness').value) === l.requested.brightness) state.dirty.delete('m2-brightness');
    if (!state.dirty.has('m2-brightness') && doc.activeElement !== $('m2-brightness')) $('m2-brightness').value = String(l.requested.brightness);
    renderDrafts();
    text('m2-motion', l.pir.warming ? 'PIR warming up' : `Motion ${motion(l.pir.motion, l.pir.available, l.pir.valid).toLowerCase()}`);
    text('m2-ambient', l.ldr.available && l.ldr.valid ? `Ambient ${humanize(l.ldr.ambient).toLowerCase()}` : 'Ambient unknown');
    text('m2-calibration', l.ldr.calibrated ? 'Calibration confirmed' : 'Calibration unverified');
    text('m2-control-hint', l.mode === 'manual' ? 'Switches show requested settings. Computed and physical states are reported separately.' : 'Automatic mode owns lighting decisions. Select Manual to edit requests.');

    modes('m6', c.mode);
    badge('m6-state-badge', humanize(c.state), c.fault !== 'none' ? 'error' : c.motor.driver_available ? '' : 'warning');
    text('m6-position', c.physical.state === 'unknown' ? 'Position unknown' : `Position: ${humanize(c.position)}`);
    text('m6-motor', `Logical endpoint: ${humanize(c.position)} · ${c.motor.driver_available ? 'driver available' : 'motor inhibited'}`);
    text('m6-lux', luxText(c));
    text('m6-request', `${humanize(c.motor.direction)} · ${c.motor.energize ? 'energize requested' : 'no energize request'}`);
    text('m6-physical', humanize(c.physical.state));
    text('m6-reason', humanize(c.reason));
    const credibleLimits = c.limits.available && c.limits.valid && c.limits.fresh;
    for (const [key, name] of [['open', 'Open'], ['closed', 'Closed']]) {
      const level = credibleLimits && typeof c.limits[key] === 'boolean' ? c.limits[key] ? 'Asserted' : 'Not asserted' : 'Unknown';
      text(`m6-${key}-limit`, `${name} input: ${level}`);
      $(`m6-${key}-limit`).dataset.active = String(credibleLimits && c.limits[key] === true);
    }
    text('m6-fault', c.fault === 'none' ? 'No latched controller fault' : `Fault: ${humanize(c.fault)}`);
    $('m6-fault').parentElement.dataset.fault = String(c.fault !== 'none');
    text('recovery-detail', `Fault: ${humanize(c.fault)} · ${humanize(c.reason)}`);

    text('sensor-e2-value', motion(e.motion, e.sensor_available, e.sensor_valid));
    text('sensor-e2-state', validity(e.sensor_available, e.sensor_valid));
    text('sensor-m2-value', motion(l.pir.motion, l.pir.available, l.pir.valid));
    text('sensor-m2-state', l.pir.available && l.pir.warming ? 'Available / warming' : validity(l.pir.available, l.pir.valid));
    text('sensor-ldr-value', l.ldr.available && l.ldr.raw !== null ? `${l.ldr.raw} ADC counts` : 'Unavailable');
    text('sensor-ldr-state', `${validity(l.ldr.available, l.ldr.valid)}${l.ldr.calibrated ? '' : ' · uncalibrated'}`);
    text('sensor-lux-value', luxText(c));
    text('sensor-lux-state', validity(c.light.available, c.light.valid, c.light.fresh));
    text('sensor-limit-value', credibleLimits && c.limits.debounced ? humanize(c.limits.endpoint) : 'Unknown');
    text('sensor-limit-state', `${validity(c.limits.available, c.limits.valid, c.limits.fresh)}${c.limits.debounced ? ' · stable' : ''}`);
    text('system-firmware', s.firmware);
    text('system-uptime', formatUptime(s.uptime_ms));
    text('system-memory', `${(s.free_heap / 1024).toFixed(1)} KiB`);
    text('system-psram', `${(s.free_psram / 1024).toFixed(1)} KiB`);
    text('system-features', `E2 ${e.initialized ? 'ready' : 'not ready'} · M2 ${l.initialized ? 'ready' : 'not ready'} · M6 ${c.initialized ? 'ready' : 'not ready'}`);
    text('system-hardware', s.hardware_ready ? 'Ready per device' : 'Inhibited / unverified');
    text('diagnostic-state', humanize(n.state)); text('diagnostic-epoch', n.epoch);
    text('diagnostic-retry', `${n.retry_ms} ms`); text('diagnostic-sequence', status.sequence);
    connectionView();
  }
  function renderDrafts() {
    text('m2-color-value', `${$('m2-color').value.toUpperCase()}${state.dirty.has('m2-color') ? ' · draft' : ''}`);
    text('m2-brightness-value', `${$('m2-brightness').value} / 255${state.dirty.has('m2-brightness') ? ' · draft' : ''}`);
  }
  function renderHistory() {
    const list = $('command-list'); list.replaceChildren();
    if (!state.intents.length) {
      const item = doc.createElement('li'); item.className = 'empty-history'; item.textContent = 'No requests in this browser session.'; list.append(item); return;
    }
    for (const intent of [...state.intents].reverse()) {
      const item = doc.createElement('li');
      const label = doc.createElement('span'); label.textContent = `${intent.feature.toUpperCase()} · ${humanize(intent.action)}${intent.id === null ? '' : ` #${intent.id}`}`;
      const result = doc.createElement('span');
      const names = { sending: 'Sending request', queued: 'Queued · awaiting controller', accepted: 'Controller accepted · physical state unverified',
        already_at_target: 'Controller reports logical target', requires_settling: 'Requires settling · send a new request later',
        rejected: 'Controller rejected', expired: 'Expired · not replayed', cancelled: 'Cancelled · not replayed',
        unconfirmed: 'Outcome unconfirmed · no automatic retry' };
      result.textContent = `${names[intent.result] || 'Unconfirmed'}${intent.reason ? ` · ${humanize(intent.reason)}` : ''}`;
      item.append(label, result); list.append(item);
    }
  }
  function reconcileResults(status) {
    for (const intent of state.intents) {
      if (intent.session !== status.session || intent.id === null) continue;
      const result = status.results.find(item => item.id === intent.id && item.feature === intent.feature);
      if (result) {
        const changed = intent.result !== result.result;
        intent.result = result.result; intent.reason = result.reason;
        if (changed && intent === state.intents[state.intents.length - 1]) {
          const outcome = result.result === 'accepted' ? 'Controller accepted' : humanize(result.result);
          notice(`Request #${intent.id}: ${outcome.toLowerCase()}${result.reason ? ` · ${humanize(result.reason)}` : ''}. Physical operation remains unverified.`,
            ['rejected', 'expired', 'cancelled'].includes(result.result) ? 'error' : 'info');
        }
      }
      else if (intent.result === 'queued' && now() - intent.atMs >= RESULT_WAIT_MS) intent.result = 'unconfirmed';
    }
    renderHistory();
  }
  function schedulePoll(delay = POLL_INTERVAL_MS) {
    if (state.pollTimer !== null) win.clearTimeout(state.pollTimer);
    state.pollTimer = null;
    if (!state.token || state.destroyed || doc.hidden) return;
    state.pollTimer = win.setTimeout(() => { state.pollTimer = null; void poll(); }, delay);
  }
  async function request(path, { method = 'GET', command, signal, session = state.session } = {}) {
    const headers = { Authorization: `Bearer ${state.token}`, Accept: 'application/json' };
    if (command) { headers['Content-Type'] = 'application/json'; headers['X-Session'] = session; }
    let response;
    try { response = await fetchImpl(path, { method, headers, body: command ? JSON.stringify(command) : undefined,
      signal, cache: 'no-store', credentials: 'omit', mode: 'same-origin', redirect: 'error', referrerPolicy: 'no-referrer' }); }
    catch { throw new ApiFailure(signal?.aborted ? 'Request timed out or was cancelled.' : 'The device could not be reached.'); }
    let body;
    try { body = await response.json(); }
    catch { throw new ApiFailure('The device returned an unreadable response.', response.status, response.status >= 400 && response.status < 500); }
    if (!response.ok) throw new ApiFailure(typeof body.message === 'string' ? body.message.slice(0, 200) : 'The device rejected this request.', response.status, response.status >= 400 && response.status < 500);
    return { body, status: response.status };
  }
  async function poll() {
    if (!state.token || state.destroyed || doc.hidden) return false;
    if (state.pollBusy) { state.wantsPoll = true; return false; }
    state.pollBusy = true; state.wantsPoll = false;
    const generation = state.generation; const serial = ++state.requestSerial;
    const controller = new win.AbortController(); state.getAbort = controller;
    const timer = win.setTimeout(() => controller.abort(), REQUEST_TIMEOUT_MS);
    syncControls();
    try {
      const { body } = await request('/api/status', { signal: controller.signal });
      if (generation !== state.generation || state.destroyed || doc.hidden || serial < state.appliedSerial) return false;
      if (!validStatus(body)) throw new ApiFailure('Status format is incompatible. Controls remain unavailable.');
      if (!acceptsStatus(state.latest, body)) return false;
      if (state.session && state.session !== body.session) {
        servicesPanel?.reset();
        for (const intent of state.intents) if (['queued', 'sending'].includes(intent.result)) intent.result = 'unconfirmed';
        state.dirty.clear();
        notice('The device session changed. Previous requests are unconfirmed and will not be replayed.');
      }
      state.appliedSerial = serial; state.authenticated = true; state.session = body.session;
      state.latest = body; state.lastSuccessMs = now(); state.connection = 'connected';
      reconcileResults(body); renderStatus(body); void servicesPanel?.refresh();
      return true;
    } catch (error) {
      if (generation !== state.generation || state.destroyed || doc.hidden) return false;
      if (error.status === 401) { clearConnection('Access token rejected. Connect again with the configured device token.'); return false; }
      state.connection = 'offline'; connectionView();
      text('connection-message', `${error.message} Last known status is read-only. No request is automatically replayed.`);
      return false;
    } finally {
      win.clearTimeout(timer);
      if (generation === state.generation) {
        state.pollBusy = false; state.getAbort = null; connectionView();
        schedulePoll(state.wantsPoll ? 0 : POLL_INTERVAL_MS);
      }
    }
  }
  function clearConnection(message = '') {
    state.generation += 1;
    state.getAbort?.abort();
    if (state.pollTimer !== null) win.clearTimeout(state.pollTimer);
    state.pollTimer = null; state.getAbort = null; state.pollBusy = false; state.wantsPoll = false;
    state.token = ''; state.authenticated = false; state.session = ''; state.latest = null;
    state.connection = 'disconnected'; state.lastSuccessMs = -Infinity; state.appliedSerial = 0;
    state.sending = false; state.stopping = false; state.intents = []; state.dirty.clear(); servicesPanel?.reset();
    $('access-token').value = '';
    if ($('recovery-dialog').open) $('recovery-dialog').close();
    resetDisplay(); renderHistory(); renderDrafts(); connectionView(); notice(message, message ? 'error' : 'info');
  }
  function resetDisplay() {
    const placeholders = { 'summary-network': 'Awaiting status', 'summary-ip': 'Authenticated local access', 'summary-hardware': 'Unverified',
      'summary-hardware-detail': 'No physical feedback received', 'e2-motion': 'Unknown', 'e2-logical': 'Unknown', 'e2-physical': 'Unknown',
      'e2-validity': 'Unverified', 'e2-timeout-current': '—', 'e2-hardware': 'Hardware status not received',
      'm2-motion': 'Motion unknown', 'm2-ambient': 'Ambient unknown', 'm2-calibration': 'Calibration unverified',
      'm6-position': 'Position unknown', 'm6-motor': 'Motor status unverified', 'm6-lux': 'Unavailable', 'm6-request': 'Unknown',
      'm6-physical': 'Unknown', 'm6-reason': 'Awaiting status', 'm6-fault': 'Fault status unknown',
      'sensor-e2-value': 'Unknown', 'sensor-e2-state': 'Awaiting status', 'sensor-m2-value': 'Unknown', 'sensor-m2-state': 'Awaiting status',
      'sensor-ldr-value': 'Unavailable', 'sensor-ldr-state': 'Awaiting status', 'sensor-lux-value': 'Unavailable', 'sensor-lux-state': 'Awaiting status',
      'sensor-limit-value': 'Unknown', 'sensor-limit-state': 'Awaiting status', 'system-firmware': '—', 'system-uptime': '—',
      'system-memory': '—', 'system-psram': '—', 'system-features': 'Awaiting status', 'system-hardware': 'Unverified',
      'diagnostic-state': '—', 'diagnostic-epoch': '—', 'diagnostic-retry': '—', 'diagnostic-sequence': '—', 'device-address': 'Local device dashboard' };
    for (const [id, value] of Object.entries(placeholders)) text(id, value);
    text('summary-sensors', '— / 5');
    for (const id of ['e2-phase', 'm2-mode-badge', 'm6-state-badge']) badge(id, 'Awaiting status');
    for (const key of ['relay1', 'relay2', 'strip']) {
      text(`m2-${key}-computed`, 'Computed: Unknown · Physical: Unknown');
      doc.querySelector(`[data-toggle="${key}"]`).setAttribute('aria-checked', 'false');
    }
    for (const key of ['open', 'closed']) { text(`m6-${key}-limit`, `${humanize(key)} input: Unknown`); $(`m6-${key}-limit`).dataset.active = 'false'; }
    doc.querySelectorAll('.segmented button').forEach(button => button.setAttribute('aria-pressed', 'false'));
    $('e2-timeout').value = ''; $('m2-color').value = '#ffffff'; $('m2-brightness').value = '64';
  }
  async function sendCommand(command) {
    const stop = command.feature === 'm6' && command.action === 'stop';
    if (!state.authenticated || !state.session || !state.token) { notice('Connect to the device before sending a request.', 'error'); return; }
    if (!stop && !fresh()) { notice('A fresh device status is required before sending this request.', 'error'); return; }
    if (stop ? state.stopping : state.sending) return;
    const generation = state.generation; const session = state.session;
    const intent = { id: null, session, feature: command.feature, action: command.action, result: 'sending', reason: '', atMs: now() };
    state.intents.push(intent); if (state.intents.length > 8) state.intents.shift();
    if (stop) state.stopping = true; else state.sending = true;
    renderHistory(); syncControls();
    const controller = new win.AbortController(); const timer = win.setTimeout(() => controller.abort(), REQUEST_TIMEOUT_MS);
    try {
      const { body, status } = await request('/api/commands', { method: 'POST', command, session, signal: controller.signal });
      if (generation !== state.generation || state.destroyed) return;
      if (status !== 202 || body.ok !== true || !unsigned(body.id) || body.session !== session || state.session !== session) {
        throw new ApiFailure('The request outcome could not be confirmed. Refresh status before sending another request.');
      }
      intent.id = body.id; intent.result = 'queued';
      notice(`Request #${body.id} queued. Waiting for the controller result; physical operation is unverified.`);
      // Queue acceptance is not execution. Only a matching polled result can finish it.
      if (state.latest) reconcileResults(state.latest);
      void poll();
    } catch (error) {
      if (generation !== state.generation || state.destroyed) return;
      intent.result = error.definitive ? 'rejected' : 'unconfirmed';
      intent.reason = error.definitive ? error.message : '';
      notice(error.definitive ? error.message : 'Request outcome unconfirmed. It will not be retried automatically; check device status before sending again.', 'error');
      if (error.status === 401) clearConnection('Access token rejected. Connect again; requests will not be replayed.');
    } finally {
      win.clearTimeout(timer);
      if (generation === state.generation) {
        if (stop) state.stopping = false; else state.sending = false;
        renderHistory(); syncControls();
      }
    }
  }
  function execute(make) { try { void sendCommand(make()); } catch (error) { notice(error.message, 'error'); } }

  on($('connect-button'), 'click', () => { text('connect-error', ''); $('connect-error').hidden = true; $('connect-dialog').showModal(); $('access-token').focus(); });
  on($('connect-cancel'), 'click', () => { $('access-token').value = ''; $('connect-dialog').close(); });
  on($('connect-dialog'), 'cancel', () => { $('access-token').value = ''; });
  on($('connect-form'), 'submit', event => {
    event.preventDefault(); const token = $('access-token').value.trim();
    if (!validToken(token)) { text('connect-error', 'Use 32–64 letters, numbers, underscores or hyphens.'); $('connect-error').hidden = false; return; }
    clearConnection(); state.token = token; $('access-token').value = '';
    state.connection = 'connecting'; $('connect-dialog').close(); connectionView(); void poll();
  });
  on($('logout-button'), 'click', () => clearConnection());
  on($('refresh-button'), 'click', () => { void poll(); });
  on($('timeout-form'), 'submit', event => { event.preventDefault(); execute(() => makeCommand('e2', 'timeout', { value: timeoutFromSeconds($('e2-timeout').value) })); });
  for (const id of ['e2-timeout', 'm2-color', 'm2-brightness']) on($(id), 'input', () => { state.dirty.add(id); renderDrafts(); });
  on($('color-form'), 'submit', event => { event.preventDefault(); execute(() => makeCommand('m2', 'color', hexToRgb($('m2-color').value))); });
  on($('brightness-form'), 'submit', event => { event.preventDefault(); execute(() => makeCommand('m2', 'brightness', { value: Number($('m2-brightness').value) })); });
  doc.querySelectorAll('[data-feature][data-action]').forEach(button => on(button, 'click', () => {
    execute(() => makeCommand(button.dataset.feature, button.dataset.action,
      { value: button.dataset.action === 'mode' ? button.dataset.value : button.dataset.value === 'true' }));
  }));
  doc.querySelectorAll('[data-toggle]').forEach(button => on(button, 'click', () => {
    const key = button.dataset.toggle; const value = !(state.latest?.m2.requested[key] === true);
    execute(() => makeCommand('m2', key === 'strip' ? 'strip' : 'relay', { value, channel: key === 'relay1' ? 1 : 2 }));
  }));
  on($('recovery-button'), 'click', () => { if (fresh()) $('recovery-dialog').showModal(); });
  on($('recovery-cancel'), 'click', () => $('recovery-dialog').close());
  on($('recovery-confirm'), 'click', () => { $('recovery-dialog').close(); execute(() => makeCommand('m6', 'clear_fault')); });
  on(doc, 'visibilitychange', () => {
    if (doc.hidden) { if (state.pollTimer !== null) win.clearTimeout(state.pollTimer); state.pollTimer = null; state.getAbort?.abort(); }
    else if (state.token) { state.connection = 'connecting'; void poll(); }
    connectionView();
  });
  doc.querySelectorAll('.nav-link').forEach(link => on(link, 'click', () => { doc.querySelectorAll('.nav-link').forEach(item => item.classList.toggle('active', item === link)); }));
  on(win, 'pagehide', () => clearConnection());
  const ageTimer = win.setInterval(() => { if (!state.destroyed) { connectionView(); if (state.latest) reconcileResults(state.latest); } }, 500);
  resetDisplay(); renderHistory(); renderDrafts(); connectionView();
  return { destroy() { servicesPanel?.destroy(); state.destroyed = true; clearConnection(); win.clearInterval(ageTimer); for (const [target, event, handler] of listeners) target.removeEventListener(event, handler); },
    inspect() { return { authenticated: state.authenticated, connection: state.connection, session: state.session, fresh: fresh(), pendingCount: state.intents.filter(item => item.result === 'queued').length }; } };
}

if (typeof document !== 'undefined' && typeof window !== 'undefined') createDashboard({ document, window });
