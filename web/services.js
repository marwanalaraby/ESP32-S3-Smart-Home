import { timeoutFromSeconds, hexToRgb, rgbToHex, humanize } from './app.js';

const uint = (v, max = 0xffffffff) => Number.isInteger(v) && v >= 0 && v <= max;
const object = v => v !== null && typeof v === 'object' && !Array.isArray(v);
const bool = v => typeof v === 'boolean';
const text = v => typeof v === 'string' && v.length <= 160;
const scene = v => object(v) && ['r1', 'r2', 'strip'].every(k => bool(v[k])) && ['r', 'g', 'b', 'brightness'].every(k => uint(v[k], 255));

export function validServices(v) {
  if (!object(v) || v.schema !== 1 || !uint(v.sequence) || !uint(v.epoch) || !uint(v.revision) || !v.revision) return false;
  if (!object(v.storage) || !text(v.storage.state) || !['ready', 'writable', 'pending'].every(k => bool(v.storage[k]))) return false;
  const t = v.time;
  if (!object(t) || !bool(t.trusted) || !text(t.reason) || t.timezone !== 'Europe/Berlin' || !uint(t.generation) ||
      !(t.utc === null || (Number.isSafeInteger(t.utc) && t.utc >= 1704067200 && t.utc < 2145916800)) ||
      !(t.last_sync_utc === null || Number.isSafeInteger(t.last_sync_utc)) || !(t.local === null || /^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}$/.test(t.local))) return false;
  if (t.trusted && (t.utc === null || t.local === null)) return false;
  if (!t.trusted && (t.utc !== null || t.local !== null)) return false;
  const c = v.configuration;
  if (!object(c) || !uint(c.e2_timeout_ms, 3600000) || c.e2_timeout_ms < 1 || !object(c.m2) || !object(c.m6)) return false;
  const l = c.m2, m = c.m6;
  if (!scene(l) || l.r1 || l.r2 || l.strip || !uint(l.timeout_ms, 3600000) || !l.timeout_ms || !uint(l.threshold, 4095) ||
      !uint(l.hysteresis, 4095) || !l.hysteresis || l.threshold - l.hysteresis < 0 || l.threshold + l.hysteresis > 4095 ||
      !['higher', 'lower'].includes(l.polarity) || !bool(l.calibrated) || !bool(l.automatic)) return false;
  if (!uint(m.dark_lux, 54612) || !uint(m.bright_lux, 54612) || m.dark_lux >= m.bright_lux || !uint(m.stable_ms, 600000) ||
      !m.stable_ms || !uint(m.cooldown_ms, 60000) || m.cooldown_ms < 5000 || !bool(m.automatic)) return false;
  if (!Array.isArray(v.schedules) || v.schedules.length > 16 || !v.schedules.every(s => object(s) && uint(s.id) && s.id > 0 &&
      ['m2', 'm6'].includes(s.target) && (s.target === 'm2' ? s.action === 'scene' && scene(s) : ['open', 'close'].includes(s.action)) &&
      uint(s.hour, 23) && uint(s.minute, 59) && uint(s.days, 127) && s.days > 0 && bool(s.enabled) && bool(s.execution_ready) &&
      (s.next_utc === null || Number.isSafeInteger(s.next_utc)))) return false;
  if (new Set(v.schedules.map(s => s.id)).size !== v.schedules.length) return false;
  return Array.isArray(v.operations) && v.operations.length <= 8 && v.operations.every(o => object(o) && uint(o.id) && uint(o.epoch) &&
    ['storage_committed', 'storage_failed', 'rejected', 'unchanged'].includes(o.result) && text(o.reason) && uint(o.revision));
}
export function daysLabel(mask) {
  const names = ['Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun'];
  return mask === 127 ? 'Every day' : names.filter((_, i) => mask & (1 << i)).join(', ');
}
export function schedulePayload(values, revision) {
  if (!uint(revision) || !revision || !['m2', 'm6'].includes(values.target) || !uint(values.hour, 23) ||
      !uint(values.minute, 59) || !uint(values.days, 127) || !values.days || !bool(values.enabled)) throw new Error('Choose a valid time and at least one weekday.');
  const p = { operation: values.id ? 'update' : 'create', revision, target: values.target, action: values.target === 'm2' ? 'scene' : values.action,
    hour: values.hour, minute: values.minute, days: values.days, enabled: values.enabled };
  if (values.id) { if (!uint(values.id) || values.id < 1) throw new Error('Invalid schedule identity.'); p.id = values.id; }
  if (p.target === 'm2') {
    if (values.action !== 'scene' || !scene(values)) throw new Error('Choose a valid lighting scene, relay, RGB and brightness settings.');
    for (const k of ['r1', 'r2', 'strip', 'r', 'g', 'b', 'brightness']) p[k] = values[k];
  } else if (!['open', 'close'].includes(p.action)) throw new Error('Choose Open or Close.');
  if (JSON.stringify(p).length > 256) throw new Error('This request exceeds the device limit.');
  return p;
}

export function createServicesPanel({ document: doc, window: win, api, context, fresh }) {
  const $ = id => doc.getElementById(id);
  const state = { data: null, busy: false, pending: null, serial: 0, destroyed: false, abort: null, lastSuccess: -Infinity, dirty: new Map(), editRevision: null, editing: 0 };
  const listeners = [];
  state.feedbackGroup = null;
  for (const group of ['e2', 'm2', 'm6', 'schedule']) {
    const feedback = doc.createElement('p'); feedback.className = 'service-save-feedback'; feedback.dataset.serviceFeedback = group;
    feedback.setAttribute('role', 'status'); feedback.setAttribute('aria-live', 'polite');
    $(group === 'schedule' ? 'schedule-form' : `settings-${group}`).append(feedback);
  }
  const on = (el, event, fn) => { el.addEventListener(event, fn); listeners.push([el, event, fn]); };
  const set = (id, value) => { $(id).textContent = String(value); };
  const message = (value, error = false) => {
    set('services-message', value); $('services-message').dataset.tone = error ? 'error' : 'info';
    doc.querySelectorAll('[data-service-feedback]').forEach(el => { if (el.dataset.serviceFeedback === state.feedbackGroup) { el.textContent = value; el.dataset.tone = error ? 'error' : 'info'; } });
  };
  const localTime = utc => utc === null ? 'Not available' : new Intl.DateTimeFormat('en-GB', { timeZone: 'Europe/Berlin', dateStyle: 'medium', timeStyle: 'short' }).format(new Date(utc * 1000));
  function controls() {
    const ready = fresh() && win.performance.now() - state.lastSuccess < 4500 && state.data?.storage.ready && state.data?.storage.writable && !state.pending;
    doc.querySelectorAll('[data-service-control]').forEach(el => { el.disabled = !ready; });
    $('schedule-scene').querySelectorAll('[data-service-control]').forEach(el => { el.disabled = !ready || $('schedule-target').value !== 'm2'; });
    $('schedule-action').disabled = !ready || $('schedule-target').value === 'm2';
    $('services-refresh').disabled = !context().authenticated || state.busy;
  }
  function fillSettings() {
    const c = state.data.configuration;
    if (!state.dirty.has('e2')) $('setting-e2-timeout').value = c.e2_timeout_ms / 1000;
    if (!state.dirty.has('m2')) {
      $('setting-m2-timeout').value = c.m2.timeout_ms / 1000; $('setting-m2-threshold').value = c.m2.threshold;
      $('setting-m2-hysteresis').value = c.m2.hysteresis; $('setting-m2-polarity').value = c.m2.polarity;
      $('setting-m2-calibrated').checked = c.m2.calibrated; $('setting-m2-automatic').checked = c.m2.automatic;
      $('setting-m2-color').value = rgbToHex({ red: c.m2.r, green: c.m2.g, blue: c.m2.b }); $('setting-m2-brightness').value = c.m2.brightness;
    }
    if (!state.dirty.has('m6')) {
      $('setting-m6-dark').value = c.m6.dark_lux; $('setting-m6-bright').value = c.m6.bright_lux;
      $('setting-m6-stable').value = c.m6.stable_ms / 1000; $('setting-m6-cooldown').value = c.m6.cooldown_ms / 1000;
      $('setting-m6-automatic').checked = c.m6.automatic;
    }
  }
  function render() {
    const data = state.data; if (!data) { controls(); return; }
    set('service-clock', data.time.trusted ? data.time.local.replace('T', ' · ') : 'Time not synchronized');
    set('service-sync', `${data.time.timezone} · ${humanize(data.time.reason)}`);
    set('service-last-sync', `Last synchronization: ${localTime(data.time.last_sync_utc)}`);
    set('service-storage', `${humanize(data.storage.state)} · revision ${data.revision}${data.storage.pending ? ' · saving' : ''}`);
    set('schedule-readiness', data.time.trusted ? 'Schedules retain all mode, sensor and actuator restrictions.' : 'Configured schedules are paused until the device has trusted time.');
    const list = $('schedule-list'); list.replaceChildren();
    if (!data.schedules.length) { const p = doc.createElement('p'); p.className = 'empty-history'; p.textContent = 'No schedules yet. Create a lighting scene or curtain action below.'; list.append(p); }
    for (const s of data.schedules) {
      const card = doc.createElement('article'); card.className = 'schedule-row';
      const detail = doc.createElement('div'), title = doc.createElement('strong'), sub = doc.createElement('p');
      title.textContent = `${s.target === 'm2' ? 'Room scene' : humanize(s.action) + ' curtains'} #${s.id} · ${String(s.hour).padStart(2, '0')}:${String(s.minute).padStart(2, '0')}`;
      sub.textContent = `${daysLabel(s.days)} · ${!s.enabled ? 'Disabled' : s.execution_ready ? 'Eligible for controller checks' : 'Configured / temporarily blocked'} · Next: ${localTime(s.next_utc)}`;
      detail.append(title, sub); card.append(detail);
      const actions = doc.createElement('div'); actions.className = 'schedule-actions';
      for (const [label, action] of [[s.enabled ? 'Disable' : 'Enable', 'enable'], ['Edit', 'edit'], ['Delete', 'delete']]) {
        const button = doc.createElement('button'); button.type = 'button'; button.className = 'button button-quiet'; button.dataset.serviceControl = '';
        button.textContent = label; button.setAttribute('aria-label', `${label} schedule ${s.id}`);
        button.addEventListener('click', () => {
          if (action === 'edit') edit(s);
          else if (action !== 'delete' || win.confirm(`Delete schedule #${s.id}? This removes its future occurrences.`))
            void save('/api/schedules', { operation: action, revision: state.data.revision, id: s.id, ...(action === 'enable' ? { enabled: !s.enabled } : {}) }, 'schedule');
        });
        actions.append(button);
      }
      card.append(actions); list.append(card);
    }
    fillSettings(); controls();
  }
  function resetEditor() {
    state.editing = 0; state.editRevision = null; $('schedule-form').reset(); set('schedule-form-title', 'Create a schedule');
    $('schedule-target').value = 'm2'; targetChanged();
  }
  function targetChanged() {
    const lighting = $('schedule-target').value === 'm2'; $('schedule-scene').hidden = !lighting; $('schedule-action-wrap').hidden = lighting;
    controls();
  }
  function edit(s) {
    state.editing = s.id; state.editRevision = state.data.revision;
    set('schedule-form-title', `Edit schedule #${s.id}`); $('schedule-target').value = s.target;
    $('schedule-time').value = `${String(s.hour).padStart(2, '0')}:${String(s.minute).padStart(2, '0')}`;
    $('schedule-action').value = s.action === 'close' ? 'close' : 'open'; $('schedule-enabled').checked = s.enabled;
    doc.querySelectorAll('[data-weekday]').forEach(el => { el.checked = Boolean(s.days & (1 << Number(el.dataset.weekday))); });
    if (s.target === 'm2') {
      for (const k of ['r1', 'r2', 'strip']) $(`schedule-${k}`).checked = s[k];
      $('schedule-color').value = rgbToHex({ red: s.r, green: s.g, blue: s.b }); $('schedule-brightness').value = s.brightness;
    }
    targetChanged(); $('schedule-form-title').scrollIntoView({ block: 'center' }); $('schedule-time').focus();
  }
  async function refresh() {
    const ctx = context(); if (state.busy || state.destroyed || !ctx.authenticated || !fresh() || doc.hidden) { controls(); return; }
    state.busy = true; const serial = ++state.serial; const controller = new win.AbortController(); state.abort = controller;
    const timer = win.setTimeout(() => controller.abort(), 3000);
    try {
      const { body } = await api('/api/configuration', { signal: controller.signal });
      const current = context();
      if (state.destroyed || serial !== state.serial || ctx.session !== current.session || doc.hidden) return;
      if (!validServices(body) || body.epoch !== current.epoch) throw new Error('Configuration response is invalid or from an old device session.');
      const advance = state.data ? (body.sequence - state.data.sequence) >>> 0 : 1;
      if (state.data && (body.revision < state.data.revision || (body.revision === state.data.revision && (!advance || advance >= 0x80000000)))) return;
      state.data = body; state.lastSuccess = win.performance.now();
      if (state.pending) {
        const operation = body.operations.find(o => o.id === state.pending.id && o.epoch === state.pending.epoch);
        if (operation) {
          if (operation.result === 'storage_committed' || operation.result === 'unchanged') {
            message(operation.result === 'unchanged' ? 'Settings already match. No flash write was needed.' : 'Saved to device storage. Physical operation remains unverified.');
            state.dirty.delete(state.pending.group); if (state.pending.group === 'schedule') resetEditor();
          } else message(`${humanize(operation.result)}: ${humanize(operation.reason)}. Your unsaved values are retained.`, true);
          state.pending = null;
        } else if (win.performance.now() - state.pending.at > 10000) { state.pending = null; message('Save outcome unconfirmed. Read stored values before trying again.', true); }
      }
      render();
    } catch (error) {
      if (serial === state.serial && !state.destroyed) message(`Configuration unavailable: ${error.message}`, true);
    } finally { win.clearTimeout(timer); if (serial === state.serial) { state.busy = false; state.abort = null; controls(); } }
  }
  async function save(path, payload, group) {
    state.feedbackGroup = group;
    if (!fresh() || win.performance.now() - state.lastSuccess >= 4500 || !state.data?.storage.writable || state.pending) { message('Fresh authenticated writable configuration is required.', true); return; }
    const ctx = context(), controller = new win.AbortController(), timer = win.setTimeout(() => controller.abort(), 3000);
    state.pending = { id: null, epoch: ctx.epoch, at: win.performance.now(), group }; controls(); message('Saving request… awaiting durable storage confirmation.');
    try {
      const { body, status } = await api(path, { method: 'POST', command: payload, session: ctx.session, signal: controller.signal });
      if (ctx.session !== context().session || state.destroyed) return;
      if (status !== 202 || body.ok !== true || !uint(body.id) || !body.id || body.session !== ctx.session) throw new Error('Save outcome was not confirmed.');
      state.pending.id = body.id; message('Request queued. Waiting for device storage confirmation.'); void refresh();
    } catch (error) { state.pending = null; message(`Save unconfirmed or rejected: ${error.message}. No automatic retry.`, true); }
    finally { win.clearTimeout(timer); controls(); }
  }
  for (const group of ['e2', 'm2', 'm6']) {
    const form = $(`settings-${group}`);
    on(form, 'input', () => { if (!state.dirty.has(group)) state.dirty.set(group, state.data?.revision); });
    on(form, 'change', () => { if (!state.dirty.has(group)) state.dirty.set(group, state.data?.revision); });
    on(form, 'submit', event => {
      event.preventDefault();
      state.feedbackGroup = group;
      try {
        const p = { target: group, revision: state.dirty.get(group) ?? state.data.revision };
        if (group === 'e2') p.timeout_ms = timeoutFromSeconds($('setting-e2-timeout').value);
        else if (group === 'm2') {
          const rgb = hexToRgb($('setting-m2-color').value);
          Object.assign(p, { timeout_ms: timeoutFromSeconds($('setting-m2-timeout').value), threshold: Number($('setting-m2-threshold').value),
            hysteresis: Number($('setting-m2-hysteresis').value), polarity: $('setting-m2-polarity').value, calibrated: $('setting-m2-calibrated').checked,
            automatic: $('setting-m2-automatic').checked, r: rgb.red, g: rgb.green, b: rgb.blue, brightness: Number($('setting-m2-brightness').value) });
          if (!Number.isInteger(p.threshold) || !Number.isInteger(p.hysteresis) || p.hysteresis < 1 || p.threshold - p.hysteresis < 0 || p.threshold + p.hysteresis > 4095) throw new Error('Threshold and hysteresis must fit the 0–4095 ADC range.');
        } else {
          Object.assign(p, { dark_lux: Number($('setting-m6-dark').value), bright_lux: Number($('setting-m6-bright').value),
            stable_ms: timeoutFromSeconds($('setting-m6-stable').value), cooldown_ms: timeoutFromSeconds($('setting-m6-cooldown').value), automatic: $('setting-m6-automatic').checked });
          if (!uint(p.dark_lux, 54612) || !uint(p.bright_lux, 54612) || p.dark_lux >= p.bright_lux || p.stable_ms > 600000 || p.cooldown_ms < 5000 || p.cooldown_ms > 60000) throw new Error('Use ordered light thresholds, stability up to 600 s and cooldown 5–60 s.');
        }
        void save('/api/configuration', p, group);
      } catch (error) { message(error.message, true); }
    });
  }
  on($('schedule-target'), 'change', targetChanged);
  on($('schedule-form'), 'input', () => { if (state.editRevision === null) state.editRevision = state.data?.revision; });
  on($('schedule-form'), 'submit', event => {
    event.preventDefault();
    state.feedbackGroup = 'schedule';
    try {
      const [hour, minute] = $('schedule-time').value.split(':').map(Number);
      let days = 0; doc.querySelectorAll('[data-weekday]').forEach(el => { if (el.checked) days |= 1 << Number(el.dataset.weekday); });
      const rgb = hexToRgb($('schedule-color').value);
      const values = { id: state.editing, target: $('schedule-target').value, action: $('schedule-target').value === 'm2' ? 'scene' : $('schedule-action').value, hour, minute, days,
        enabled: $('schedule-enabled').checked, r1: $('schedule-r1').checked, r2: $('schedule-r2').checked, strip: $('schedule-strip').checked,
        r: rgb.red, g: rgb.green, b: rgb.blue, brightness: Number($('schedule-brightness').value) };
      void save('/api/schedules', schedulePayload(values, state.editRevision ?? state.data.revision), 'schedule');
    } catch (error) { message(error.message, true); }
  });
  on($('schedule-cancel'), 'click', resetEditor);
  on($('services-refresh'), 'click', () => {
    if ((state.dirty.size || state.editRevision !== null) && !win.confirm('Discard unsaved changes and read stored device values?')) return;
    state.dirty.clear(); resetEditor(); state.data = null; void refresh();
  });
  on(doc, 'visibilitychange', () => { if (doc.hidden) { state.abort?.abort(); ++state.serial; state.busy = false; } controls(); });
  targetChanged(); controls();
  return { refresh, reset() { ++state.serial; state.abort?.abort(); state.busy = false; state.data = null; state.pending = null; state.lastSuccess = -Infinity; state.dirty.clear(); resetEditor();
      doc.querySelectorAll('[data-service-feedback]').forEach(el => { el.textContent = ''; }); state.feedbackGroup = null;
      set('service-clock', 'Time not synchronized'); set('service-sync', 'Europe/Berlin · awaiting authenticated device status');
      set('service-last-sync', 'Last synchronization: unknown'); set('service-storage', 'Storage status unknown'); $('schedule-list').replaceChildren(); controls(); },
    destroy() { this.reset(); state.destroyed = true; for (const [el, event, fn] of listeners) el.removeEventListener(event, fn); } };
}
