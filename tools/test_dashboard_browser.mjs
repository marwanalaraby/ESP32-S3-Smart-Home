#!/usr/bin/env node
// Real-browser checks of the production UI against a synthetic localhost API.
// No ESP32, real Wi-Fi credentials, physical sensors or actuators are involved.
import assert from 'node:assert/strict';
import { createServer } from 'node:http';
import { readFile, mkdir } from 'node:fs/promises';
import { existsSync } from 'node:fs';
import { fileURLToPath, pathToFileURL } from 'node:url';
import path from 'node:path';
import { makeStatus } from '../tests/frontend.fixture.mjs';

const root = path.dirname(path.dirname(fileURLToPath(import.meta.url)));
const option = name => { const index = process.argv.indexOf(name); return index < 0 ? undefined : process.argv[index + 1]; };
if (process.argv.includes('--help')) {
  console.log('Usage: node tools/test_dashboard_browser.mjs --playwright PATH_TO_PLAYWRIGHT_CORE_INDEX_MJS [--browser PATH_TO_EXISTING_EDGE_OR_CHROME] [--out OUTPUT_DIRECTORY]');
  console.log('Development-only simulated localhost API; no ESP32, real credentials or physical hardware.');
  process.exit(0);
}
const modulePath = option('--playwright') || process.env.PLAYWRIGHT_MODULE_PATH;
if (!modulePath) throw new Error('Pass --playwright PATH_TO_PLAYWRIGHT_CORE_INDEX_MJS (local development dependency only).');
const { chromium } = await import(pathToFileURL(path.resolve(modulePath)).href);
const browserPath = option('--browser') || [
  'C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe',
  'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
].find(candidate => existsSync(candidate));
if (!browserPath) throw new Error('Pass --browser PATH_TO_EXISTING_CHROMIUM_BROWSER. No browser is downloaded by this test.');
const output = path.resolve(option('--out') || path.join(root, '.pio', 'frontend-tests'));
await mkdir(output, { recursive: true });
const token = 'T'.repeat(32); // Test-only token accepted only by the synthetic fixture.
const fixture = { status: makeStatus(), requests: [], statusCount: 0, id: 0, getFailure: false,
  commandFailure: false, holdResults: false, commandDelay: 0, getDelay: 0 };
const files = new Map(await Promise.all(['index.html', 'styles.css', 'app.js'].map(async name => [name, await readFile(path.join(root, 'web', name))])));
function json(response, code, body) {
  if (response.destroyed) return;
  response.writeHead(code, { 'Content-Type': 'application/json', 'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff' });
  response.end(JSON.stringify(body));
}
const sleep = duration => new Promise(resolve => setTimeout(resolve, duration));
const server = createServer(async (request, response) => {
  const url = new URL(request.url, 'http://localhost');
  if (url.pathname === '/api/status' || url.pathname === '/api/commands') {
    if (request.headers.authorization !== `Bearer ${token}`) return json(response, 401, { ok: false, error: 'unauthorized', message: 'Fixture authentication rejected.' });
    if (url.pathname === '/api/status') {
      fixture.statusCount += 1;
      if (fixture.getDelay) await sleep(fixture.getDelay);
      if (fixture.getFailure) return json(response, 503, { ok: false, error: 'fixture_offline', message: 'Simulated device disconnection.' });
      fixture.status.sequence += 1;
      return json(response, 200, fixture.status);
    }
    let raw = '';
    for await (const chunk of request) raw += chunk;
    let command;
    try { command = JSON.parse(raw); } catch { return json(response, 400, { ok: false, error: 'bad_json', message: 'Fixture rejected malformed JSON.' }); }
    fixture.requests.push({ command, session: request.headers['x-session'], contentType: request.headers['content-type'] });
    if (request.headers['x-session'] !== fixture.status.session) return json(response, 409, { ok: false, error: 'session_changed', message: 'Fixture session changed.' });
    if (fixture.commandFailure) return json(response, 422, { ok: false, error: 'invalid_command', message: 'Fixture controller rejected this request.' });
    const id = ++fixture.id;
    if (!fixture.holdResults) fixture.status.results = [...fixture.status.results, { id, feature: command.feature, result: 'accepted', reason: 'none' }].slice(-8);
    if (fixture.commandDelay) await sleep(fixture.commandDelay);
    return json(response, 202, { ok: true, id, session: fixture.status.session });
  }
  const name = url.pathname === '/' ? 'index.html' : url.pathname.slice(1);
  if (!files.has(name)) { response.writeHead(404); response.end(); return; }
  response.writeHead(200, { 'Content-Type': name.endsWith('.html') ? 'text/html; charset=utf-8' : name.endsWith('.css') ? 'text/css' : 'text/javascript',
    'Content-Security-Policy': "default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data:; connect-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'",
    'X-Content-Type-Options': 'nosniff' });
  response.end(files.get(name));
});
await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
const origin = `http://127.0.0.1:${server.address().port}`;
const browser = await chromium.launch({ executablePath: browserPath, headless: true });
const page = await browser.newPage({ viewport: { width: 1440, height: 1100 }, reducedMotion: 'reduce' });
const errors = [];
const externalRequests = [];
page.on('pageerror', error => errors.push(error.message));
page.on('request', request => { if (!request.url().startsWith(origin) && !request.url().startsWith('data:')) externalRequests.push(request.url()); });
let passed = 0;
async function check(name, run) {
  await run(); ++passed; console.log(`PASS: ${name}`);
}
async function waitText(selector, value) {
  await page.waitForFunction(({ selector, value }) => document.querySelector(selector)?.textContent.includes(value), { selector, value });
}
async function refresh() {
  const before = fixture.statusCount;
  const sequenceBefore = await page.locator('#diagnostic-sequence').textContent();
  await page.locator('#refresh-button').click();
  await page.waitForFunction(sequenceBefore => document.getElementById('connection-label').textContent === 'Live status' &&
    document.getElementById('diagnostic-sequence').textContent !== sequenceBefore, sequenceBefore);
  assert.ok(fixture.statusCount > before);
}
async function commandClick(selector, expected) {
  const before = fixture.requests.length;
  await page.locator(selector).click();
  await page.waitForFunction(() => !document.getElementById('refresh-button').disabled);
  await page.waitForTimeout(80);
  assert.equal(fixture.requests.length, before + 1);
  assert.deepEqual(fixture.requests.at(-1).command, expected);
  assert.equal(fixture.requests.at(-1).session, fixture.status.session);
  assert.equal(fixture.requests.at(-1).contentType, 'application/json');
}
async function connect() {
  await page.locator('#connect-button').click();
  await page.locator('#access-token').fill(token);
  await page.locator('#connect-form button[type=submit]').click();
  await waitText('#connection-label', 'Live status');
}

console.log('Synthetic localhost API + existing headless browser. This is not ESP32/device testing.');
try {
  await page.goto(origin);
  await check('initial state has no fabricated sensor data and disables every control', async () => {
    await waitText('#connection-label', 'Not connected');
    assert.equal(await page.locator('#stop-button').isDisabled(), true);
    assert.equal(await page.locator('[data-action=open]').isDisabled(), true);
    assert.equal(await page.locator('[data-toggle=relay1]').isDisabled(), true);
    assert.equal(await page.locator('#m6-position').textContent(), 'Position unknown');
    assert.equal(fixture.statusCount, 0);
  });
  await check('login uses memory-only Bearer authentication and clears the token field', async () => {
    await connect();
    assert.equal(await page.locator('#access-token').inputValue(), '');
    assert.equal(await page.evaluate(() => localStorage.length + sessionStorage.length), 0);
    assert.ok(!page.url().includes(token));
    assert.equal(await page.locator('#stop-button').isEnabled(), true);
    assert.equal(await page.locator('#summary-sensors').textContent(), '0 / 5');
    assert.equal(await page.locator('#sensor-m2-state').textContent(), 'Unavailable');
    await waitText('#system-firmware', 'Browser fixture');
  });
  await check('unknown feedback stays unknown and 202 does not optimistically toggle a relay', async () => {
    await commandClick('[data-toggle=relay1]', { feature: 'm2', action: 'relay', channel: 1, value: true });
    assert.equal(await page.locator('[data-toggle=relay1]').getAttribute('aria-checked'), 'false');
    await waitText('#command-list', 'physical state unverified');
    await waitText('#m2-relay1-computed', 'Physical: Unknown');
    await waitText('#m6-physical', 'Unknown');
  });
  await check('all lighting controls send exact flat boolean channel RGB and brightness payloads', async () => {
    await commandClick('[data-toggle=relay2]', { feature: 'm2', action: 'relay', channel: 2, value: true });
    await commandClick('[data-toggle=strip]', { feature: 'm2', action: 'strip', value: true });
    await commandClick('[data-action=master][data-value=true]', { feature: 'm2', action: 'master', value: true });
    await commandClick('[data-action=master][data-value=false]', { feature: 'm2', action: 'master', value: false });
    await page.locator('#m2-color').evaluate(input => { input.value = '#12a5ef'; input.dispatchEvent(new Event('input', { bubbles: true })); });
    await commandClick('#color-form button', { feature: 'm2', action: 'color', red: 18, green: 165, blue: 239 });
    await page.locator('#m2-brightness').evaluate(input => { input.value = '107'; input.dispatchEvent(new Event('input', { bubbles: true })); });
    await commandClick('#brightness-form button', { feature: 'm2', action: 'brightness', value: 107 });
  });
  await check('hallway timeout is configured in seconds and sent as exact milliseconds', async () => {
    await page.locator('#e2-timeout').fill('12.5');
    await commandClick('#timeout-form button', { feature: 'e2', action: 'timeout', value: 12500 });
  });
  await check('mode controls send approved enums and automatic mode disables manual lighting edits', async () => {
    await commandClick('[data-feature=m2][data-action=mode][data-value=automatic]', { feature: 'm2', action: 'mode', value: 'automatic' });
    fixture.status.m2.mode = 'automatic'; await refresh();
    assert.equal(await page.locator('[data-toggle=relay1]').isDisabled(), true);
    assert.equal(await page.locator('#color-form button').isDisabled(), true);
    assert.equal(await page.locator('[data-feature=m2][data-value=automatic]').getAttribute('aria-pressed'), 'true');
    await commandClick('[data-feature=m2][data-action=mode][data-value=manual]', { feature: 'm2', action: 'mode', value: 'manual' });
    fixture.status.m2.mode = 'manual'; await refresh();
    assert.equal(await page.locator('[data-toggle=relay1]').isEnabled(), true);
  });
  await check('curtain open close stop and mode controls use only authorized command fields', async () => {
    for (const action of ['open', 'close', 'stop']) await commandClick(`[data-feature=m6][data-action=${action}]`, { feature: 'm6', action });
    await commandClick('[data-feature=m6][data-action=mode][data-value=automatic]', { feature: 'm6', action: 'mode', value: 'automatic' });
    assert.equal(await page.locator('#m6-position').textContent(), 'Position unknown');
    assert.equal(await page.locator('.curtain-illustration').textContent().then(text => text.includes('%')), false);
  });
  await check('fault recovery requires explicit confirmation and never creates a homing command', async () => {
    fixture.status.m6.fault = 'motion_timeout'; fixture.status.m6.reason = 'fault_latched'; await refresh();
    const before = fixture.requests.length;
    await page.locator('#recovery-button').click();
    assert.equal(await page.locator('#recovery-dialog').evaluate(dialog => dialog.open), true);
    assert.equal(fixture.requests.length, before);
    await page.locator('#recovery-cancel').click(); assert.equal(fixture.requests.length, before);
    await page.locator('#recovery-button').click();
    await commandClick('#recovery-confirm', { feature: 'm6', action: 'clear_fault' });
    assert.equal(fixture.requests.some(item => item.command.action === 'home'), false);
  });
  await check('real zero lux renders as zero while unavailable data remains unavailable', async () => {
    fixture.status.m6.lux = 0; fixture.status.m6.light = { available: true, valid: true, fresh: true };
    fixture.status.m2.ldr.raw = 0; fixture.status.m2.ldr.available = true;
    await refresh(); await waitText('#m6-lux', '0 lx'); await waitText('#sensor-ldr-value', '0 ADC counts');
    fixture.status.m6.light.valid = false; await refresh(); await waitText('#m6-lux', 'Unavailable');
  });
  await check('device-provided strings are text not HTML or script', async () => {
    fixture.status.system.firmware = '<img src=x onerror=alert(1)>';
    await refresh();
    assert.equal(await page.locator('#system-firmware').textContent(), fixture.status.system.firmware);
    assert.equal(await page.locator('#system-firmware img').count(), 0);
    fixture.status.system.firmware = 'Browser fixture · not a device'; await refresh();
  });
  await check('unqualified stale limits do not imply an endpoint or a current switch assertion', async () => {
    fixture.status.m6.limits = { available: true, valid: true, fresh: true, debounced: true, open: true, closed: false, endpoint: 'open' };
    await refresh(); await waitText('#sensor-limit-value', 'Open'); await waitText('#m6-open-limit', 'Asserted');
    // The production status serializer clears endpoint evidence when stale.
    fixture.status.m6.limits.fresh = false; fixture.status.m6.limits.endpoint = 'unknown';
    await refresh(); await waitText('#sensor-limit-value', 'Unknown'); await waitText('#m6-open-limit', 'Unknown');
    assert.equal(await page.locator('#m6-open-limit').getAttribute('data-active'), 'false');
    // Also defend against an inconsistent stale snapshot retaining old evidence.
    fixture.status.m6.limits.endpoint = 'open';
    await refresh(); assert.equal(await page.locator('#sensor-limit-value').textContent(), 'Unknown');
    fixture.status.m6.limits = makeStatus().m6.limits;
    await refresh();
  });
  await check('connection loss disables ordinary commands but authenticated STOP remains available', async () => {
    fixture.getFailure = true;
    await page.locator('#refresh-button').click(); await waitText('#connection-label', 'Connection lost');
    assert.equal(await page.locator('[data-action=open]').isDisabled(), true);
    assert.equal(await page.locator('[data-toggle=relay1]').isDisabled(), true);
    assert.equal(await page.locator('#stop-button').isEnabled(), true);
    const before = fixture.requests.length;
    await page.locator('#stop-button').click();
    await page.waitForTimeout(100);
    assert.equal(fixture.requests.length, before + 1);
    assert.deepEqual(fixture.requests.at(-1).command, { feature: 'm6', action: 'stop' });
    fixture.getFailure = false; await refresh();
  });
  await check('HTTP rejection is reported and never retried automatically', async () => {
    fixture.commandFailure = true;
    const before = fixture.requests.length;
    await page.locator('[data-action=open]').click(); await waitText('#action-notice', 'Fixture controller rejected');
    await page.waitForTimeout(1700);
    assert.equal(fixture.requests.length, before + 1);
    fixture.commandFailure = false;
  });
  await check('a timed-out POST is unconfirmed and is not replayed', async () => {
    fixture.commandDelay = 3500;
    const before = fixture.requests.length;
    await page.locator('[data-action=close]').click();
    await waitText('#action-notice', 'Request outcome unconfirmed');
    await page.waitForTimeout(1700);
    assert.equal(fixture.requests.length, before + 1);
    fixture.commandDelay = 0;
  });
  await check('missing ring-buffer acknowledgement becomes unconfirmed rather than successful', async () => {
    fixture.holdResults = true;
    await commandClick('[data-action=open]', { feature: 'm6', action: 'open' });
    await waitText('#command-list li:first-child', 'Queued');
    await page.waitForTimeout(8300);
    await waitText('#command-list li:first-child', 'Outcome unconfirmed');
    fixture.holdResults = false;
  });
  await check('session changes do not replay requests or restore old intent', async () => {
    fixture.holdResults = true;
    await commandClick('[data-action=close]', { feature: 'm6', action: 'close' });
    const before = fixture.requests.length;
    fixture.status.session = 'fedcba9876543210fedcba9876543210'; fixture.status.sequence = 0; fixture.status.results = [];
    await refresh(); await waitText('#action-notice', 'session changed');
    await waitText('#command-list li:first-child', 'Outcome unconfirmed');
    assert.equal(fixture.requests.length, before);
    fixture.holdResults = false;
  });
  await check('hidden-tab lifecycle pauses polling and refreshes before re-enabling controls', async () => {
    await page.evaluate(() => { Object.defineProperty(document, 'hidden', { configurable: true, get: () => true }); document.dispatchEvent(new Event('visibilitychange')); });
    const before = fixture.statusCount;
    await page.waitForTimeout(1800);
    assert.equal(fixture.statusCount, before);
    assert.equal(await page.locator('[data-action=open]').isDisabled(), true);
    assert.equal(await page.locator('#stop-button').isEnabled(), true);
    await page.evaluate(() => { Object.defineProperty(document, 'hidden', { configurable: true, get: () => false }); document.dispatchEvent(new Event('visibilitychange')); });
    await waitText('#connection-label', 'Live status');
    assert.ok(fixture.statusCount > before);
  });
  await check('desktop and mobile layouts fit their viewport with keyboard-focusable controls', async () => {
    fixture.status = makeStatus(); fixture.status.sequence = 1000; await refresh();
    for (const [name, width, height] of [['desktop', 1440, 1100], ['mobile', 390, 844]]) {
      await page.setViewportSize({ width, height });
      await page.waitForTimeout(150);
      const size = await page.evaluate(() => ({ full: document.documentElement.scrollWidth, viewport: document.documentElement.clientWidth }));
      assert.ok(size.full <= size.viewport, `${name} overflow: ${size.full} > ${size.viewport}`);
      await page.screenshot({ path: path.join(output, `dashboard-simulated-${name}.png`), fullPage: true });
    }
    await page.locator('#stop-button').focus();
    assert.equal(await page.locator('#stop-button').evaluate(button => document.activeElement === button), true);
    assert.equal(await page.locator('[data-toggle=relay1]').getAttribute('role'), 'switch');
  });
  await check('logout clears credentials and pending intent and rejects a late status response', async () => {
    fixture.getDelay = 300;
    await page.locator('#refresh-button').click();
    await page.locator('#logout-button').click();
    await page.waitForTimeout(500);
    await waitText('#connection-label', 'Not connected');
    assert.equal(await page.locator('#stop-button').isDisabled(), true);
    await waitText('#command-list', 'No requests');
    assert.equal(await page.evaluate(() => localStorage.length + sessionStorage.length), 0);
    fixture.getDelay = 0;
    await connect(); await page.reload();
    await waitText('#connection-label', 'Not connected');
    assert.equal(await page.locator('#stop-button').isDisabled(), true);
  });
  await check('production assets make no external requests and emit no browser exceptions', async () => {
    assert.deepEqual(externalRequests, []);
    assert.deepEqual(errors, []);
  });
  console.log(`Browser checks: ${passed} passed, 0 failed. Screenshots: ${output}`);
} finally {
  await browser.close();
  server.closeAllConnections();
  await new Promise(resolve => server.close(resolve));
}
