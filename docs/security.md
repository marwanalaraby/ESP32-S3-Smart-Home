# Local dashboard security - Round 6

## Focused Round 6 review

| Surface | Reviewed control / remaining limit |
| --- | --- |
| Unauthorized modification / session race | Existing Bearer, current X-Session, exact numeric Host and matching present Origin, final captured-epoch check; bounded queue rechecks epoch/TTL |
| CSRF / request abuse | No CORS; exact JSON framing and 256-byte cap; strict flat ASCII grammar/types/allowed fields; shared rate policy; settings cannot occupy priority STOP storage |
| Schedule injection / time spoofing | Closed target/action enums, numeric/weekday limits, max16, revision/collision checks; no executable expressions, user clock or sequence/claim fields |
| Persistent corruption / unknown schema | CRC, required shape/type and cross-field checks, inactive-slot transaction/readback, explicit read-only states; no automatic erase/migration |
| Replay / stale browser | Durable date claims and event sequence before dispatch; trust/generation/deadline/revision revalidation; draft revision preservation; no automatic retry after uncertain POST |
| Unsafe restoration | Manual safe startup; no ON flags, movement, homing, position, clock trust or command queues restored; faults/STOP/controller checks preserved |
| Secrets | Credential provisioning unchanged; no token/password/session stored in the new NVS namespace or service JSON; generated/private files stay ignored |
| Time source / storage trust | SNTP has no authentication; CRC is not a MAC and NVS settings are not encrypted; an attacker with bearer/device access can alter schedules |
| Responsiveness | Fixed workspaces/rings/queues and zero-wait loop locks; dedicated worker, cooldown and motor-active write handoff gate; actual cache-stall/STOP latency needs device measurement |

Review covered production parser, journal, service ownership, common HTTP authorization, STOP ordering and frontend request/feedback handling. Host tests exercise actual policies and realistic storage faults; browser fixtures test the actual UI but do not independently run ESP-IDF HTTP callbacks. Plain HTTP/LAN interception and physical flash/power-loss behavior remain explicit limits. No hardware-gate API, new unencrypted credential store or unauthenticated configuration endpoint was introduced. See [storage](persistent-configuration.md) for recovery/endurance details.

The dashboard uses a locally configured bearer token plus a short-lived command session, strict request validation and constrained controller delivery. This is an engineering policy for a trusted local university prototype, not a security requirement invented from the PDF. All physical outputs remain inhibited. Implemented policy, compiled firmware, native tests, browser tests and physical tests are different evidence categories; final outcomes are in [validation](validation.md).

## Scope and trust assumptions

The service is plain HTTP on the station's local IPv4, without TLS. Bearer credentials, command-session values, status and commands are therefore not end-to-end confidential or protected against a hostile intermediary on the network. WPA2 protects the wireless link under its own assumptions; it does not make HTTP equivalent to HTTPS or protect against every LAN participant. Use a controlled trusted network. Do not expose port 80 through router forwarding, a public tunnel or the internet. This implementation does not claim resistance to LAN sniffing/MITM, compromised browsers, device memory extraction or universal denial of service.

Possession of the bearer token grants the local API authority; there is no user/role database, administrator default password or OAuth server. The token must be random and kept private. The need to protect bearer values in storage and transport is also described in [RFC 6750's bearer-token security discussion](https://www.rfc-editor.org/rfc/rfc6750.html#section-5); this local HTTP design is not a claim of OAuth/TLS compliance.

## Provisioning and secret handling

The tracked `include/secrets.example.h` contains empty SSID/password/token fields. `local_config.cpp` selects an ignored `include/secrets.h` when present. Without a valid Wi-Fi configuration and valid API token, startup creates no radio connection, AP or HTTP listener. There is no unauthenticated provisioning service.

Use the existing field names and namespace from the template. SSID is 1..32 bytes, password 8..63 bytes for the intended WPA2-compatible network, and token 32..64 ASCII characters drawn from `A-Z`, `a-z`, `0-9`, `_` and `-`. The token validator rejects empty/short/long values, invalid characters, uniform strings, case-insensitive `replace`/`placeholder` prefixes and known example tokens. This filter cannot prove entropy: generate a random value rather than inventing a memorable password.

For example, Python's `secrets.token_urlsafe(32)` generates a suitable 43-character random value. Generate it locally; never put the resulting value into committed files, chat, screenshots, issue/PR text, command-line build flags or test reports. Documentation and tracked examples must remain empty/placeholders. Host-test token/nonce fixtures are deliberately test-only and are not deployed configuration.

`WiFi.persistent(false)` prevents this code from intentionally saving supplied Wi-Fi settings to NVS. It neither erases old storage nor encrypts credentials. The ignored source and resulting firmware still contain real values, and the token/session also exist in RAM. Protect locally built binaries and do not distribute them as credential-free artifacts. Generated firmware, local configuration and credential paths are ignored; inspect the actual staged diff rather than relying solely on ignore patterns.

The frontend retains the entered token in its current JavaScript state, clears the entry field, and does not put it into URLs, cookies, localStorage or sessionStorage. Disconnect/logout clears its application state. This is limited retention, not protection against malicious same-origin JavaScript, browser extensions or an already compromised computer. Device API responses and serial diagnostics do not return the configured token or Wi-Fi password.

## Authentication and command-session lifecycle

All status/control API requests need an exact `Authorization: Bearer <token>` credential. GET status is bearer-only so the client can discover a new command session. Every POST additionally requires the current `X-Session` value; absence, mismatch, invalidation or expiry rejects it.

The I/O owner renders 16 bytes from `esp_fill_random` as 32 hexadecimal characters on a connected network revision and after session rotation. A session expires at elapsed age >=8 hours. Observed expiry latches inactive; later `millis()` wrapping cannot revive it. Disconnection, LOST_IP/GOT_IP revision changes and rotation invalidate prior sessions and queued intent. A new session requires newly supplied nonce material; the policy itself is not a random-number generator.

The root owner performs session rotation, then the status API exposes only the current authenticated session. Tokens and nonce comparisons scan fixed padded windows (64 and 32 positions) rather than exiting at the first differing byte. This is a fixed-work source implementation, not a guarantee of identical instruction/cache timing on every compiler/CPU. Token shape checks, public lengths and other metadata validation have their own bounded branches.

The request's authorized revision is captured under the mutex and bound again at final enqueue. This closes the race where an older authenticated HTTP request could otherwise be stamped with a newly reconnected session's epoch. A queue epoch check immediately before controller dispatch further rejects retained old work. Remote requests are not persisted across reset or automatically replayed after reconnect; the browser treats lost/changed-session outcomes as unconfirmed.

The network session is separate from the M2/M6 trusted civil-time interfaces. A dashboard command cannot set time validity or bypass M6 replay/safety state. The new schedule routes manage validated persistent definitions only. The service adds durable claims; M6's controller-local sequence ledger remains RAM-only as documented in [M6 implementation](m6-implementation.md).

## Host, Origin and browser defenses

The API requires a canonical numeric Host equal to the current trusted device IPv4, optionally followed by `:80`. DNS names, other IPs/ports, leading-zero aliases, URL/user-info forms and noncanonical values are rejected. This narrows DNS-rebinding and host-confusion paths; clients must use the assigned local IP.

An absent Origin is permitted for authenticated same-origin/CLI clients. If an Origin header is present, including an explicitly empty field, it must exactly equal `http://` plus the accepted Host. `null`, HTTPS, a different port spelling, another host and suffix tricks are denied. A Host containing `:80` requires the same spelling in Origin. There is no permissive CORS response or unauthenticated OPTIONS control path. Origin is an additional browser defense, never a substitute for bearer/session authentication. [OWASP's origin-verification guidance](https://cheatsheetseries.owasp.org/cheatsheets/Cross-Site_Request_Forgery_Prevention_Cheat_Sheet.html#using-standard-headers-to-verify-origin) explains the role of these checks.

Application responses set no-store caching, `nosniff`, frame denial, no-referrer and a restrictive Content-Security-Policy. Scripts/styles/connects are restricted to the same origin; the page uses local assets, no CDN and no inline script requirement. Static HTML/CSS/JavaScript are intentionally public and contain no secrets. A client still needs valid authentication for status/control. No security cookie or default account is created.

## Validation and resource restrictions

The server authenticates POST headers before receiving the body, without spending the normal authenticated rate allowance. It then parses a bounded body, validates the exact feature/action schema and reauthenticates before enqueue. Body input cannot label itself as a priority STOP; that classification comes only from the actual parsed M6 STOP action.

The command API accepts only exact `application/json` with Content-Length framing and rejects Transfer-Encoding presence, including empty/oversized values. Maximum command body is 256 bytes; GET bodies are rejected. ArduinoJson 6.21.5 is pinned, and a narrow flat-object grammar filter plus exact-key/type/range validation rejects duplicate/escaped keys, nesting, trailing/relaxed syntax, numeric coercion, unknown actions and safety-override fields. No raw GPIO, hardware gate, civil-clock trust or curtain-percentage endpoint is exposed.

The prebuilt pinned SDK limits the complete HTTP header block to 1024 bytes and URI to 512 bytes. The pure policy's 1400-byte metadata cap covers selected header values only; it is not the transport header-block limit. Selected headers also have small fixed buffers. Four sockets/backlog four, bounded response buffers, eight body-read calls, socket timeouts and fixed queue capacity constrain work. The one-second elapsed body check occurs after reads; an individual blocking read can overshoot it. Early failures close the handler/socket with `ESP_FAIL` to avoid draining a hostile unread Content-Length. These are practical bounds, not a proof against every resource-exhaustion attack.

## Rate limiting and STOP priority

After authentication, normal GET/POST requests share a fixed window of 12 accepted requests per 1000 ms. Invalid authentication does not spend that authenticated allowance. This is not a dedicated unauthenticated-traffic firewall or per-client abuse detector.

The actual authenticated M6 STOP action bypasses only that normal rate bucket. It still must pass token/session, connected epoch, Host/Origin, framing, size and schema validation. It has a reserved broker slot and is selected before normal queued work; it cancels pending M6 commands. All other accepted commands use the four-entry normal queue and expire at age >=1000 ms. Eight recent controller outcomes are retained, and final enqueue is bound to the authenticated epoch.

Priority is cooperative queue behavior, not an emergency-stop guarantee. A remote STOP may fail because the network is down, a request/socket is stalled, credentials/session are invalid, memory/mutex availability fails or the owner has not reached dispatch. The HTTP task can be serving another client. STOP does not preempt a controller call already executing. Eventual physical commissioning needs independently reviewed local stop/safety measures, electrical defaults and measured latency.

Neither HTTP 202 nor a controller-accepted result proves physical action. Queue acceptance, controller outcome, computed request, sensor validity and physical feedback are separate. Missing/evicted acknowledgements remain unconfirmed; they must not trigger automatic retries of potentially unsafe intent. M2/M6 physical feedback remains Unknown, unavailable readings are null and unqualified endpoint/position values remain Unknown.

## Evidence and remaining work

Production policy, parser/broker/dispatch and status tests use native code; they do not execute the ESP32 radio, HTTPD threads or TCP paths. Frontend/browser tests use their documented environment and do not prove device serving unless an actual device was involved. Final commands/counts/build/browser outcomes are in [validation](validation.md), [API reference](api-reference.md), [dashboard](dashboard.md) and the completion report.

Physical association/reconnect, authenticated device requests, exhaustion/recovery, event-delivery timing, task stack/heap use, rejected-body behavior and control-loop latency remain device tests. TLS, persistent secure provisioning, multiple users/roles, durable command audit history and WAN/cloud access are not implemented. No firmware upload, radio-on-device test or actuator energization is claimed in Round 6.
