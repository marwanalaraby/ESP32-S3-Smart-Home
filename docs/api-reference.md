# Local HTTP API - Round 5

Base URL: `http://<actual-device-IPv4>/`, port 80. Networking remains disabled until ignored local credentials and a valid API token are configured. All physical hardware gates remain false. No physical Wi-Fi/HTTP test or upload has occurred. See [networking](networking.md), [security](security.md), [dashboard](dashboard.md) and [actual validation](validation.md).

## Endpoints and authentication

| Method / path | Purpose | Authorization |
| --- | --- | --- |
| GET `/` | Dashboard HTML | Public static shell; contains no status, credentials or fixture measurements |
| GET `/styles.css` | Local stylesheet | Public static asset |
| GET `/app.js` | Local JavaScript module | Public static asset |
| GET `/api/status` | Structured controller snapshot and recent command outcomes | `Authorization: Bearer <locally-provisioned-token>` |
| POST `/api/commands` | Validate and enqueue one command | Bearer plus `X-Session: <current-status-session>` and exact `Content-Type: application/json` |

Use the numeric device IP as Host. A present Origin must exactly match `http://` plus Host; no CORS access is granted. There are no direct GPIO, clock-validity, sensor-injection, hardware-enable or schedule endpoints. Query parameters are not supported. Static GET and status GET have no body. Unsupported paths/methods return a structured 404. HTTP errors close the client connection, including rejected unread bodies.

Requests are limited to 256 body bytes. The command grammar accepts one flat JSON object, quoted unescaped ASCII identifier keys/string enum values, booleans and decimal integer numbers. Whitespace is allowed. Duplicate keys, extra/missing fields, nested values, nulls, numeric strings, floats/exponents, leading zeroes, single quotes, non-ASCII/escaped identifiers and trailing data are rejected. This deliberately restricted command schema is not a general JSON document store. The pinned ArduinoJson 6.21.5 parser is used after a bounded strict grammar gate. Unsupported transfer encoding is rejected; use Content-Length. The underlying pinned HTTP server also enforces its compiled header/URI limits.

## Command schemas

Every object requires exactly `feature`, `action` and the additional fields listed. Keys may be reordered. No command field can assert trusted time, driver capability, endpoint evidence or fault clearance outside the existing controller's recovery rules.

| Feature | Action | Additional fields | Meaning / validation |
| --- | --- | --- | --- |
| `e2` | `timeout` | `value`: integer 1..3600000 | Milliseconds; changes the existing validated timeout without resetting motion history or warm-up |
| `m2` | `mode` | `value`: `manual` or `automatic` | Controller mode change; existing safe transition policy applies |
| `m2` | `master` | `value`: boolean | Manual master request |
| `m2` | `relay` | `channel`: integer 1 or 2; `value`: boolean | Maps to core channel 0/1; Manual only |
| `m2` | `strip` | `value`: boolean | Manual strip request |
| `m2` | `color` | `red`, `green`, `blue`: integers 0..255 | Manual RGB request |
| `m2` | `brightness` | `value`: integer 0..255 | Manual brightness request |
| `m6` | `mode` | `value`: `manual` or `automatic` | Explicit mode transition/rearm subject to fault policy |
| `m6` | `open`, `close`, `stop`, `clear_fault` | None | Existing curtain commands/recovery; no bypass of limits, direction, position, driver, deadline, settling or latched faults |

The API timeout maximum of one hour is an engineering interface limit, not a university numeric requirement. E2 exposes no manual hallway override. M2 manual requests are rejected by its controller in Automatic mode. M6 Open/Close require Manual mode; STOP is global and cannot clear faults. `clear_fault` requires the existing credible-input recovery checks and never resumes movement. Homing is not exposed: physical direction/mechanism remain unverified and homing unconfigured.

Example command bodies (placeholders only for authentication):

```json
{"feature":"e2","action":"timeout","value":15000}
```

```json
{"feature":"m2","action":"relay","channel":1,"value":true}
```

```json
{"feature":"m2","action":"color","red":36,"green":180,"blue":255}
```

```json
{"feature":"m6","action":"stop"}
```

## Acceptance, execution and recovery

A valid authenticated request receives HTTP 202 after enqueueing:

```json
{"ok":true,"id":1,"session":"<current-32-hex-character-session>"}
```

**202 means queued, not executed or physically successful.** The application loop dispatches through the existing E2/M2/M6 APIs. Poll `/api/status` for a matching session and `results` entry:

```json
{"id":1,"feature":"m6","result":"rejected","reason":"limits_unavailable"}
```

Result values are `accepted`, `already_at_target`, `requires_settling`, `rejected`, `expired` and `cancelled`. Reasons are stable snake-case diagnostics; M6 reasons originate from its controller. A controller-accepted command is still only logical intent. Current physical status remains Unknown.

The queue holds four ordinary commands and a separate authenticated M6 STOP slot. STOP is dispatched first and cancels pending M6 work, including mode changes that could otherwise rearm it. STOP bypasses the normal authorized-request rate bucket, while retaining authentication, session, origin and size checks. The bucket allows 12 authorized requests per second globally. HTTP/network saturation can still delay a remote STOP; this is not an independent emergency stop mechanism.

Commands expire at age >=1000 ms, including across `millis()` rollover. Network events and session rotation invalidate retained intent; the revision authenticated for a request must still match when enqueueing and when dispatch starts. No old command is retried or replayed after reconnect/reset. The eight-entry result ring is bounded and may lose an older acknowledgement; an absent result means unconfirmed, not successful. IDs are scoped to a session and are not an idempotency/retry mechanism. Clients must not automatically retry POST, even after timeout or a lost response. An action committed before a disconnect remains subject to local controller policy; Wi-Fi loss does not rewrite feature state.

## Status schema

Top-level fields are `schema: 1`, current `session` (32 hex characters), snapshot `sequence`, `system`, `network`, `e2`, `m2`, `m6` and `results`. Snapshots are produced every 250 ms; the API refuses a copy older than 1500 ms or from an old network revision. The browser polls every 1500 ms and identifies old/stale responses separately.

| Object | Fields / semantics |
| --- | --- |
| `system` | `firmware`, 64-bit `uptime_ms`, `free_heap`, `free_psram`, `hardware_ready` (false until physical commissioning) |
| `network` | `state`, `connected`, `ip` (null when disconnected), `epoch`, `retry_ms` |
| `e2` | `initialized`, `phase`, `motion` (null when unavailable/unverified), `light_logical`, `timeout_ms`, `hardware_enabled`, `sensor_available`, `sensor_valid`, `physical` |
| `m2.pir` | `available`, `valid`, `warming`, `motion` (boolean only when available/valid; otherwise null) |
| `m2.ldr` | `available`, `valid`, `raw` (0..4095 only when available/valid; otherwise null), `ambient` (`unknown`, `dark`, `bright`), `calibrated` |
| `m2` | `initialized`, `mode`, `requested` (stored Manual settings), `computed` (actual logical decision), `physical` |
| Lighting state objects | `relay1`, `relay2`, `strip` booleans; `red`, `green`, `blue`, `brightness` 0..255 |
| `m2.physical` | `relay1`, `relay2`, `strip` (Unknown without feedback), `feedback_available`, `hardware_enabled`; enabling a flag alone does not establish feedback |
| `m6` | `initialized`, `mode`, `state`, `position` (logical switch evidence, not measured percentage), `lux`, `light`, `limits`, `motor`, `fault`, `reason`, `last_rejection`, `stop_hold`, `physical` |
| `m6.light` | `available`, `valid`, `fresh`; `lux` is null unless fresh available valid finite nonnegative data exists; genuine zero remains zero |
| `m6.limits` | `available`, `valid`, `fresh`, `debounced`, `open`, `closed` (null without credible raw evidence), `endpoint` (Unknown unless qualified; raw contradiction remains visible) |
| `m6.motor` | Logical `direction`, `energize` request and `driver_available`; none proves actual motor movement |
| `m6.physical` | `state` (Unknown), `hardware_enabled`, `driver_implemented`, `transmission_attempted` |
| `results` | Latest eight `{id,feature,result,reason}` outcomes in chronological order |

For E2, `sensor_available` currently describes enabled acquisition, not a device continuity detector. Its valid motion requires Ready phase and enabled I/O. There is no physical LED feedback. M6 position is Unknown when endpoint evidence is stale, invalid, unsettled or inconsistent; switch evidence cannot distinguish every NC wiring fault. No curtain percentage or synthetic sensor measurement is supplied.

## Errors and limits

Errors use `{ "ok": false, "error": "stable_code", "message": "bounded explanation" }`. They never echo credentials or raw payloads.

| HTTP status | Typical codes |
| --- | --- |
| 400 | `invalid_request`, `invalid_json`, `invalid_schema`, `out_of_range`, `incomplete_body` |
| 401 | `unauthorized` (missing/invalid token or invalid/expired command session) |
| 403 | `origin_denied` |
| 404 | `not_found` |
| 408 | `request_timeout` |
| 413 | `payload_too_large` |
| 415 | `unsupported_content` |
| 429 | `rate_limited` |
| 503 | `offline`, `busy`, `stale_status`, `queue_unavailable` |

Queue/resource failures return an error without silently retaining the rejected command. Some malformed HTTP traffic is rejected by the underlying server before a URI handler, so its parser-level error shape may differ. Native tests verify the actual command, policy and JSON serialization components; browser tests use synthetic responses. On-device header/body/socket behavior and timing remain pending physical/device verification.
