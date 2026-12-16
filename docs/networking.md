# Networking - Round 6

## Round 6 additions

The existing station/authentication/session architecture is retained. The HTTP server now registers eleven handlers: four static assets, status/commands, three authenticated service GETs and two service POSTs. The service POST path shares framing, preauthentication, 256-byte grammar limits and final session/epoch binding with commands. Typed requests enter a separate two-slot queue; the legacy reserved STOP path cannot be filled by settings traffic. There is one service mutation consumed per loop iteration, with explicit expiry/epoch rejection before staging.

A separate CPU0 worker (priority 1, 12288-byte stack) owns SNTP and NVS. It never mutates E2/M2/M6. The loop observes network link/revision atomics, consumes timestamp/storage evidence and publishes an eight-KiB service snapshot every 250 ms. Service GETs copy only current-epoch snapshots younger than 1500 ms and send outside the mutex; unavailability returns 503. The HTTP stack remains 12288 bytes, with a separate service GET function containing its eight-KiB response buffer so POST parsing does not inherit that frame. Device stack/heap margins remain unmeasured.

SNTP requires DNS and outbound UDP/123 to the two configured time servers; normal browser access remains local HTTP. No inbound NTP service or cloud dashboard was added. Wi-Fi loss revokes clock trust and delivery eligibility; reconnect requires a new sync and never replays requests. See [time](time-synchronization.md), [scheduling](scheduling.md), [storage](persistent-configuration.md) and the [API](api-reference.md). CPU isolation does not eliminate flash-cache stalls: integrated timing measurement is required before any physical activation.

Round 5 implements station-mode Wi-Fi, an embedded HTTP dashboard, authenticated status/control interfaces and bounded command delivery. All sensor/actuator hardware gates remain false. No ESP32 was flashed or physically network-tested. Final native, firmware and browser evidence is recorded separately in [validation](validation.md); a host test or browser mock does not establish an on-device connection.

## Ownership and execution

| Component | Owner and responsibility |
| --- | --- |
| `src/network/local_config.h/.cpp` | Select ignored local credentials or the empty tracked example; values are never returned over HTTP or logged |
| `src/network/net_policy.h/.cpp` | Pure Wi-Fi retry, authentication/session, origin, request-limit and rate policies |
| `src/network/network_service.h/.cpp` | Wi-Fi/HTTP lifecycle, event revisions, session rotation and synchronized command/snapshot access |
| `src/network/commands.h/.cpp` | Bounded JSON command validation, broker, STOP priority, controller dispatch and outcome names |
| `src/network/status_json.h/.cpp` | Bounded structured status; unavailable measurements are null and unverified outputs Unknown |
| `web/` and `tools/embed_web.py` | Editable local dashboard and deterministic gzip assets generated into ignored `.pio/` |

The Arduino loop remains the sole owner of E2/M2/M6 state and hardware adapters. It polls the local modules first, takes at most one eligible remote command using a fresh timestamp, dispatches through the existing validated feature API, then services the owners again before snapshot work. No callback directly operates GPIOs or overrides a safety condition.

Potentially blocking Wi-Fi driver and HTTP lifecycle operations are isolated from that owner. A necessary dedicated network I/O worker runs on CPU0 at priority 1, with a 6144-byte stack and a 20 ms service delay. The built-in ESP-IDF HTTP server runs its own CPU0 task at priority 2 with a 12288-byte stack. These are network I/O tasks, not parallel owners of the feature controllers. The existing Arduino application runs on its configured CPU1.

Every shared-mutex acquisition from the application loop has zero wait. A busy broker/cache is skipped rather than blocking local polling. The I/O worker may wait up to 10 ms for that mutex. Request tasks copy shared values briefly and release the mutex before socket sends; they do not hold it while receiving a body. Status JSON is built outside the mutex in a loop-owned buffer, then installed only if its revision is still current. This isolates control from ordinary socket/driver waits; measured scheduling latency and resource behavior still require device tests.

## Local configuration and disabled startup

Create `include/secrets.h` from `include/secrets.example.h` without replacing an existing local file. Keep the same namespace and names, and fill the values only on the development computer. The tracked example contains empty strings, not a working password or administrator token. The ignored file is selected at compile time by `local_config.cpp`.

| Value | Accepted local configuration |
| --- | --- |
| `kWifiSsid` | 1..32 bytes; the uppercase `REPLACE` placeholder marker is rejected |
| `kWifiPassword` | 8..63 bytes; intended for a WPA2-compatible network, not an open/captive-portal network |
| `kApiToken` | Random 32..64 URL-safe alphanumeric/underscore/hyphen characters; known placeholders/examples and uniform values are rejected |

An invalid/missing network configuration or token stops startup before radio, AP or HTTP initialization. No fallback access point, provisioning listener, cloud service or default administrator secret is created. Mutex/worker allocation failure also does not grant network control. With valid configuration, station mode is selected, HTTP starts in the I/O worker and Wi-Fi acquisition is planned independently. Partial HTTP registration failure is cleaned up in the I/O worker before it terminates; startup does not leave a partially registered listener.

`WiFi.persistent(false)` selects RAM credential handling for this implementation; supplied values are not intentionally saved to Wi-Fi NVS. This does not erase older flash contents. Locally configured values remain present in the compiled firmware and runtime memory. Protect that binary and ignored file as credentials; neither belongs in Git or a shared report. See [security](security.md) for provisioning and transport assumptions.

After a separately authorized device/network test, access the assigned station IPv4 using `http://<device-ip>/`. The worker reports state/IP changes in bounded serial diagnostics without credentials; authenticated status also includes the IP. The router's DHCP/client list is another discovery method. No successful DHCP assignment, Serial IP observation or browser connection to an ESP32 is claimed here. Device access and firmware upload remain separate from host/browser verification.

## Connection planning and failure behavior

`WifiPlanner` stores only a configured Boolean and timing/status values, never an SSID or password. It emits `None`, `BeginStation` or `DisconnectAttempt`; it does not call the driver itself.

| State | Policy |
| --- | --- |
| MissingCredentials | No Wi-Fi action, regardless of elapsed time |
| Disconnected | A due initial call requests station connection once |
| Connecting | Poll status without waiting; after 15000 ms, request one attempt cancellation |
| Backoff | Wait 1000, 2000, 4000, 8000, 16000, then at most 30000 ms between failed attempts |
| Connected | Report connected/IP; successful connection resets the retry delay to 1000 ms |

Elapsed timing uses unsigned subtraction and state transitions record completed waits. Regular servicing is required; a full unobserved 32-bit clock cycle cannot be reconstructed. There is no `while (WiFi.status() != ...)` connection loop.

The application requests `setAutoReconnect(false)`. The pinned Arduino-ESP32 2.0.17 implementation nevertheless has a special first-failure retry branch that precedes the general auto-reconnect setting. Consequently the table describes application planner actions, not a guarantee of exactly one radio association attempt per action. The existing core is not patched. Source: [pinned WiFi event callback](https://github.com/espressif/arduino-esp32/blob/2.0.17/libraries/WiFi/src/WiFiGeneric.cpp).

GOT_IP, DISCONNECTED and LOST_IP events update an atomic network revision. The I/O worker reconciles those events with driver status. Events invalidate old command/session state even when a short outage occurs between worker polls. Event delivery and RF-loss detection latency have not been physically measured.

Disconnect/reconnect never resets a controller, clears its latched safety fault or replays an old remote request. E2 continues its local logic, M2 retains its own sensor-validity rules and M6 continues safety monitoring. A movement already accepted by a controller follows that controller's policy; losing Wi-Fi is not itself a hard emergency-stop circuit. Round 6 supplies civil-time scheduling; browser input cannot assert clock validity.

## HTTP and request bounds

The built-in server listens on port 80. Static GET routes are `/`, `/styles.css` and `/app.js`; authenticated API routes are `GET /api/status` and `POST /api/commands`. Unknown routes and unsupported input receive error responses. Static files contain no credentials. All editable assets are local, require no CDN and are embedded automatically by the PlatformIO pre-build hook; no filesystem upload is needed.

`bblanchon/ArduinoJson@6.21.5` is the pinned JSON dependency. A bounded strict flat-object grammar filter rejects duplicate/escaped keys, nesting, relaxed/trailing syntax and numeric coercion before library deserialization; action-specific exact key/range checks follow. No route accepts raw GPIO, trusted-clock or hardware-enable fields. See the [API reference](api-reference.md) for the actual schemas and error codes.

| Boundary | Implemented limit |
| --- | --- |
| Command body | 1..256 bytes; GET has no body |
| Transport header block | Pinned prebuilt SDK `CONFIG_HTTPD_MAX_REQ_HDR_LEN=1024` |
| Transport URI | Pinned prebuilt SDK `CONFIG_HTTPD_MAX_URI_LEN=512` |
| Logical auth metadata | 1400-byte policy cap on the selected Host/Origin/Authorization/session values; this is not a measurement of every header |
| Content format | Exact `application/json`, Content-Length framing; Transfer-Encoding is rejected, including an empty field |
| Client capacity | Four open sockets/backlog four, with LRU purge enabled |
| Socket waits | One-second receive/send timeout settings in the HTTP I/O task |
| Body work | At most eight receive calls; an elapsed check rejects after 1000 ms, but one blocking receive can overshoot that check |
| Controller status cache | 6144-byte output capacity; stale at age >=1500 ms |

Headers are authenticated before the body is read, without charging the normal request-rate bucket. After bounded parsing, the actual command determines whether it is STOP; full authentication is checked again and the applicable rate policy is applied. Early errors return failure from the HTTP handler after sending a bounded error, intentionally closing the connection so the server does not drain an unread large Content-Length body. None of these settings is a universal denial-of-service or hard wall-clock guarantee.

## Broker, epochs and STOP

The broker holds four normal requests and a separate STOP slot, with eight recent outcomes. A command must be younger than 1000 ms when taken; equality is expired. Queue overflow is rejected, never silently overwritten as accepted. Status and response IDs are interpreted with their current session/epoch, not as durable execution records.

An authenticated, validated M6 STOP bypasses the normal rate bucket, has reserved queue capacity and is selected before normal requests. Enqueueing/taking STOP cancels pending M6 commands, including previously queued mode/recovery requests. It does not cancel E2/M2 commands. This is queue priority, not preemption of an executing controller call or guaranteed remote stop availability: the radio, TCP/server, authentication and cooperative owner must still function. Use separately reviewed local/hardware safety measures for eventual physical operation.

The revision that authorized the actual request is captured and compared with both active and observed revisions at final enqueue. A request authenticated before a reconnect/session rotation cannot enter the new epoch just because a new session is now valid. Epoch and age are checked again before controller dispatch. Disconnect or session rotation clears retained queued intent and outcomes. Responses lost in transit are not automatically retried.

HTTP 202 means queued, not executed or physically successful. Later controller results appear in fresh status. Outcomes can be evicted from the eight-entry ring or lost when a zero-wait acknowledgement/cache operation cannot acquire the mutex; missing confirmation remains unconfirmed. The software never turns an absent result into a success. No relay, LED or curtain is reported physically active merely because a command was accepted.

## Status and verification

The loop attempts a fresh snapshot every 250 ms. HTTP serves a copied current-revision snapshot only while younger than 1500 ms; otherwise it returns a temporary-unavailable/stale-status error. Field validity is independent of request success: unavailable/invalid measurements serialize as null, stale/unqualified endpoint evidence as Unknown, and physical M2/M6 output feedback stays Unknown. The dashboard's polling/recovery and response-order controls are documented in [dashboard](dashboard.md).

Run the normal repository verification workflow:

```powershell
python tools/run_host_tests.py
python tools/check_gpio_map.py
python -m platformio run -e waveshare_n8r8
```

Native tests exercise production retry/security, command parsing/dispatch/broker and status components. Feature regressions retain the earlier evidence. The final aggregate results, firmware build, asset/frontend checks and browser evidence are in [validation](validation.md) and the Round 6 completion report. Native execution does not run the ESP32 Wi-Fi driver, HTTP task or socket handling. Physical network association, IP acquisition, authenticated device requests, reconnect under load, task/heap use and control-loop latency remain unverified; no upload or energized hardware test occurred.
