import test from 'node:test';
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { makeStatus, makeServices } from './frontend.fixture.mjs';
import * as services from '../web/services.js';

// Import the actual production module without changing the project's module type
// or adding a package/runtime dependency. No document/window means no auto-mount.
const source = await readFile(new URL('../web/app.js', import.meta.url), 'utf8');
const app = await import(`data:text/javascript;base64,${Buffer.from(source).toString('base64')}`);

test('access tokens require exactly the approved URL-safe 32..64 character range', () => {
  assert.equal(app.validToken('a'.repeat(32)), true);
  assert.equal(app.validToken('A_9-'.repeat(16)), true);
  for (const value of ['', 'a'.repeat(31), 'a'.repeat(65), ' '.repeat(32), 'a'.repeat(31) + '/', 'a'.repeat(31) + '\n', null, 123]) {
    assert.equal(app.validToken(value), false);
  }
});

test('timeout seconds convert exactly to validated integer milliseconds', () => {
  assert.equal(app.timeoutFromSeconds('0.001'), 1);
  assert.equal(app.timeoutFromSeconds('12.5'), 12500);
  assert.equal(app.timeoutFromSeconds('3600'), 3600000);
  for (const value of ['', '0', '-1', '3600.001', '1.0001', 'NaN', 'Infinity', '1e3', 'abc']) {
    assert.throws(() => app.timeoutFromSeconds(value));
  }
});

test('E2 timeout payload uses the exact flat API shape', () => {
  assert.deepEqual(app.makeCommand('e2', 'timeout', { value: 10000 }), { feature: 'e2', action: 'timeout', value: 10000 });
  for (const value of [0, -1, 3600001, 1.1, '10000', NaN]) assert.throws(() => app.makeCommand('e2', 'timeout', { value }));
});

test('manual/automatic enum values are validated for both feature modes', () => {
  for (const feature of ['m2', 'm6']) for (const value of ['manual', 'automatic']) {
    assert.deepEqual(app.makeCommand(feature, 'mode', { value }), { feature, action: 'mode', value });
  }
  for (const value of ['Manual', 'auto', '', 1, null]) assert.throws(() => app.makeCommand('m2', 'mode', { value }));
});

test('lighting toggles use booleans and one-based relay channels', () => {
  assert.deepEqual(app.makeCommand('m2', 'relay', { channel: 2, value: true }), { feature: 'm2', action: 'relay', channel: 2, value: true });
  assert.deepEqual(app.makeCommand('m2', 'master', { value: false }), { feature: 'm2', action: 'master', value: false });
  assert.deepEqual(app.makeCommand('m2', 'strip', { value: true }), { feature: 'm2', action: 'strip', value: true });
  for (const channel of [0, 3, 1.5, '1']) assert.throws(() => app.makeCommand('m2', 'relay', { channel, value: true }));
  for (const value of [0, 1, 'true', 'false', null]) assert.throws(() => app.makeCommand('m2', 'master', { value }));
});

test('RGB and brightness values never narrow invalid numbers', () => {
  assert.deepEqual(app.makeCommand('m2', 'color', { red: 18, green: 165, blue: 239 }), { feature: 'm2', action: 'color', red: 18, green: 165, blue: 239 });
  assert.deepEqual(app.makeCommand('m2', 'brightness', { value: 0 }), { feature: 'm2', action: 'brightness', value: 0 });
  for (const value of [-1, 256, 1.5, NaN, Infinity, '64']) {
    assert.throws(() => app.makeCommand('m2', 'brightness', { value }));
    assert.throws(() => app.makeCommand('m2', 'color', { red: value, green: 0, blue: 0 }));
  }
});

test('curtain safety commands contain no invented value or GPIO parameter', () => {
  for (const action of ['open', 'close', 'stop', 'clear_fault']) {
    assert.deepEqual(app.makeCommand('m6', action, { value: true, pin: 10 }), { feature: 'm6', action });
  }
  for (const action of ['home', 'gpio', 'clock_verified']) assert.throws(() => app.makeCommand('m6', action));
  assert.throws(() => app.makeCommand('e2', 'master', { value: true }));
});

test('RGB hex conversion handles boundaries and rejects malformed colors', () => {
  assert.deepEqual(app.hexToRgb('#00Ff80'), { red: 0, green: 255, blue: 128 });
  assert.equal(app.rgbToHex({ red: 18, green: 165, blue: 239 }), '#12a5ef');
  for (const hex of ['red', '#fff', '#zzzzzz', null, '<script>']) assert.throws(() => app.hexToRgb(hex));
});

test('complete status contract accepts zero sensor readings and unknown physical feedback', () => {
  const status = makeStatus();
  assert.equal(app.validStatus(status), true);
  status.m6.lux = 0;
  status.m6.light = { available: true, valid: true, fresh: true };
  status.m2.ldr = { available: true, valid: true, raw: 0, ambient: 'dark', calibrated: true };
  assert.equal(app.validStatus(status), true);
});

test('malformed or incomplete snapshots cannot unlock controls', () => {
  for (const patch of [s => s.schema = 2, s => s.session = 'bad\r\nheader', s => s.session = 'g'.repeat(32),
    s => s.session = 'a'.repeat(31), s => s.session = 'a'.repeat(33), s => s.sequence = -1, s => s.sequence = 0x100000000,
    s => s.system.free_heap = null, s => delete s.m2.physical, s => s.m2.requested.relay1 = 1,
    s => s.m2.ldr.raw = -1, s => s.m6.lux = NaN, s => s.m6.limits.open = 'true',
    s => s.m6.physical.transmission_attempted = null, s => s.results = Array(9).fill({})]) {
    const status = makeStatus(); patch(status); assert.equal(app.validStatus(status), false);
  }
  assert.equal(app.validStatus(null), false);
  assert.equal(app.validStatus({ schema: 1 }), false);
});

test('result ring requires valid IDs features results and bounded size', () => {
  const status = makeStatus();
  status.results = [{ id: 1, feature: 'm6', result: 'requires_settling', reason: 'requires_settling' }];
  assert.equal(app.validStatus(status), true);
  status.results[0].result = 'physically_completed';
  assert.equal(app.validStatus(status), false);
});

test('older or repeated same-session status never overwrites newer data', () => {
  const current = makeStatus(); current.sequence = 20;
  for (const sequence of [0, 19, 20]) { const next = makeStatus(); next.sequence = sequence; assert.equal(app.acceptsStatus(current, next), false); }
  const next = makeStatus(); next.sequence = 21;
  assert.equal(app.acceptsStatus(current, next), true);
  next.session = 'fedcba9876543210fedcba9876543210'; next.sequence = 0;
  assert.equal(app.acceptsStatus(current, next), true);
  assert.equal(app.acceptsStatus(null, makeStatus()), true);
});

test('uint32 sequence wrap advances while delayed pre-wrap and half-range snapshots are rejected', () => {
  const current = makeStatus(); current.sequence = 0xfffffffe;
  const next = makeStatus(); next.sequence = 1;
  assert.equal(app.acceptsStatus(current, next), true);
  assert.equal(app.acceptsStatus(next, current), false);
  current.sequence = 0;
  next.sequence = 0x80000000;
  assert.equal(app.acceptsStatus(current, next), false);
  next.sequence = 0x7fffffff;
  assert.equal(app.acceptsStatus(current, next), true);
});

test('freshness expires at the exact boundary and hidden or offline status is read-only', () => {
  const state = { authenticated: true, connection: 'connected', lastSuccessMs: 100, nowMs: 4599, hidden: false };
  assert.equal(app.controlsFresh(state), true);
  assert.equal(app.controlsFresh({ ...state, nowMs: 4600 }), false);
  assert.equal(app.controlsFresh({ ...state, hidden: true }), false);
  assert.equal(app.controlsFresh({ ...state, connection: 'offline' }), false);
  assert.equal(app.controlsFresh({ ...state, authenticated: false }), false);
  assert.equal(app.controlsFresh({ ...state, nowMs: 99 }), false);
});

test('uptime formatting preserves actual zero and does not fabricate unavailable values', () => {
  assert.equal(app.formatUptime(0), '0m 0s');
  assert.equal(app.formatUptime(61000), '1m 1s');
  assert.equal(app.formatUptime(90061000), '1d 1h 1m');
  assert.equal(app.formatUptime(null), '—');
  assert.equal(app.formatUptime(-1), '—');
});

test('production frontend contains no persistent token storage or unsafe HTML sink', () => {
  assert.doesNotMatch(source, /localStorage|sessionStorage|document\.cookie|innerHTML|insertAdjacentHTML/);
  assert.doesNotMatch(source, /[?&](?:token|password|authorization)=/i);
  assert.match(source, /credentials: 'omit'/);
  assert.match(source, /redirect: 'error'/);
});

test('service view accepts safe persisted defaults while clock is explicitly untrusted', () => {
  const value = makeServices();
  assert.equal(services.validServices(value), true);
  assert.equal(value.time.utc, null);
  assert.equal(value.time.local, null);
});
test('service view rejects fabricated trust and unsafe restored settings', () => {
  for (const change of [v => { v.time.trusted = true; }, v => { v.time.local = '2026-12-16T08:30:00'; },
    v => { v.configuration.m2.strip = true; }, v => { v.configuration.m6.dark_lux = 600; },
    v => { v.configuration.m2.hysteresis = 4000; }, v => { v.time.timezone = 'browser'; }]) {
    const value = makeServices(); change(value); assert.equal(services.validServices(value), false);
  }
});
test('weekday recurrence labels preserve Monday bit order and seven-day semantics', () => {
  assert.equal(services.daysLabel(127), 'Every day');
  assert.equal(services.daysLabel(31), 'Mon, Tue, Wed, Thu, Fri');
  assert.equal(services.daysLabel(64), 'Sun');
});
test('curtain schedule payload has exact validated fields with server-created identity', () => {
  const value = { target: 'm6', action: 'open', hour: 8, minute: 30, days: 31, enabled: true };
  assert.deepEqual(services.schedulePayload(value, 3), { operation: 'create', revision: 3, target: 'm6', action: 'open', hour: 8, minute: 30, days: 31, enabled: true });
  assert.equal(services.schedulePayload({ ...value, id: 8, action: 'close' }, 4).operation, 'update');
});
test('full lighting scenes retain booleans colors and brightness without output coercion', () => {
  const value = { target: 'm2', action: 'scene', hour: 23, minute: 59, days: 127, enabled: false,
    r1: false, r2: true, strip: false, r: 0, g: 255, b: 128, brightness: 0 };
  const result = services.schedulePayload(value, 4294967294);
  assert.equal(result.r1, false); assert.equal(result.r2, true); assert.equal(result.brightness, 0);
  assert.ok(JSON.stringify(result).length <= 256);
  assert.throws(() => services.schedulePayload({ ...value, r: 256 }, 1));
  assert.throws(() => services.schedulePayload({ ...value, r1: 1 }, 1));
});
test('invalid schedule recurrence actions identities and revisions reject before POST', () => {
  const value = { target: 'm6', action: 'close', hour: 18, minute: 0, days: 127, enabled: true };
  for (const changes of [{ hour: 24 }, { minute: -1 }, { days: 0 }, { days: 128 }, { action: 'home' }, { target: 'e2' }, { id: -1 }, { enabled: 'true' }])
    assert.throws(() => services.schedulePayload({ ...value, ...changes }, 1));
  assert.throws(() => services.schedulePayload(value, 0));
});
test('service status rejects duplicate IDs and unbounded schedule or operation collections', () => {
  const value = makeServices();
  const s = { id: 1, target: 'm6', action: 'open', hour: 8, minute: 0, days: 127, enabled: true, next_utc: null, execution_ready: false };
  value.schedules = [s]; assert.equal(services.validServices(value), true);
  value.schedules = [s, { ...s }]; assert.equal(services.validServices(value), false);
  value.schedules = Array.from({ length: 17 }, (_, i) => ({ ...s, id: i + 1 })); assert.equal(services.validServices(value), false);
  value.schedules = []; value.operations = Array(9).fill({ id: 1, epoch: 1, result: 'storage_committed', reason: 'saved', revision: 2 });
  assert.equal(services.validServices(value), false);
});
test('persistence results distinguish queued execution from storage success and failure', () => {
  for (const result of ['storage_committed', 'storage_failed', 'rejected', 'unchanged']) {
    const v = makeServices(); v.operations = [{ id: 1, epoch: 1, result, reason: 'test_fixture', revision: 1 }];
    assert.equal(services.validServices(v), true);
  }
  const v = makeServices(); v.operations = [{ id: 1, epoch: 1, result: 'physically_successful', reason: 'fake', revision: 1 }];
  assert.equal(services.validServices(v), false);
});
test('service module has no persistent token store or raw HTML injection path', async () => {
  const value = await readFile(new URL('../web/services.js', import.meta.url), 'utf8');
  assert.doesNotMatch(value, /localStorage|sessionStorage|document\.cookie|innerHTML|insertAdjacentHTML/);
});
