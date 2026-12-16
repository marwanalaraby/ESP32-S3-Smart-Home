# Embedded dashboard - Round 6

## Scheduling and Saved settings

Connect as before. Schedules shows device-provided Berlin date/time, trust, last synchronization and storage revision. Before synchronization the clock is explicitly unavailable and schedules are paused; a saved enabled flag is not displayed as execution permission. The empty state guides creation. Choose lighting scene or curtain Open/Close, local time, weekdays and Enabled; lighting adds explicit channels/color/brightness. Save waits for the matching storage result, rather than treating HTTP 202 as persisted. Each list item supports Edit, Enable/Disable and confirmed Delete, and shows the next predicted time when available.

Saved settings provides E2 timeout, M2 motion timeout/ADC threshold/hysteresis/polarity/calibration confirmation/RGB preferences and M6 light thresholds/stability/cooldown. Units are shown. Automatic preference checkboxes do not switch live modes or rearm after restart. Motor, electrical, direction, homing and safety-bypass controls are absent. The hallway card Apply is explicitly transient; use Saved settings for the next-boot default.

Unsaved fields retain the revision captured at first edit. Polling does not overwrite drafts; a concurrent saved change causes a revision rejection instead of silent overwriting. Read stored values confirms draft discard. Loading, stale connection, hidden tab, storage read-only and pending saves disable editing appropriately. Each form has local live feedback; failures retain drafts and never replay POSTs. Disconnect clears authentication and pending intent; late responses cannot restore it. Controls use semantic forms, labels, weekday fieldsets, keyboard focus and live status text. Existing layout/colors remain; the navigation now also links Schedules and Settings.

The service panel uses the existing in-memory authenticated request function, bounded serial GET polling after status refresh, a three-second timeout and epoch/sequence checks. It introduces no credentials in browser storage, third-party scripts or independent cloud connection. Validation exercised production modules and DOM with a synthetic localhost API: see [validation](validation.md). These screenshots/tests do not establish device or actuator behavior.

The dashboard is implemented in editable `web/index.html`, `web/styles.css` `web/app.js` and `web/services.js`. It uses local HTML/CSS and an ES module, inline SVG artwork, system fonts and no runtime CDN/framework/cloud dependency. Its navy/cyan interface adapts from desktop sidebar to touch-friendly mobile navigation. See [API contract](api-reference.md), [network setup](networking.md), [security](security.md) and [actual verification](validation.md).

## Setup and embedding

Configure the ignored local credentials described in networking.md, build the existing environment, and during a later authorized device session read its local IPv4 from serial diagnostics. Open that numeric address over HTTP and enter the locally provisioned token in Connect. There is no default administrator credential or public status endpoint. The token exists only in page memory, is not put in a URL/cookie/browser storage, and is cleared on disconnect/page exit. Reload requires entering it again. The current source template has empty credentials and networking remains disabled.

PlatformIO's pre-build hook runs `tools/embed_web.py` and adds the generated include directory. It deterministically gzips the four editable sources into `.pio/generated/web_assets.h`; generated arrays are compiled into the application image. No filesystem image, npm build, external asset fetch or separate dashboard upload is required. Do not edit/commit the generated header. Build-time generation and actual firmware-asset verification are separate checks:

```powershell
python tools/embed_web.py --check
python tools/check_web_assets.py
```

The second command verifies every gzip byte sequence in the actual built firmware and decompresses it back to the editable source. Run it after the firmware build. A browser file preview alone does not establish embedded serving on an ESP32.

## UI structure and behavior

The shell provides overview/navigation, a connection banner, feature cards, sensor overview, system health, bounded request history and accessible Connect/recovery dialogs. Controls use semantic buttons/forms, labels, keyboard focus, pressed/switch states, live feedback and reduced-motion styling.

| Panel | Implemented controls / information |
| --- | --- |
| Hallway E2 | Accepted motion, logical light, physical Unknown, current timeout, validated seconds-to-ms timeout form, phase and hardware/sensor indicators; no manual override |
| Room M2 | Manual/Automatic selector, master ON/OFF, two relays, strip switch, RGB picker, brightness slider/apply, motion/light/calibration indicators, requested/computed/physical distinction |
| Curtains M6 | Open/Close/Stop, Manual/Automatic selector, state, logical endpoint evidence, lux, motor capability, fault/reason, confirmed recovery; no fabricated percentage or homing button |
| Sensors | Both independent PIR channels, raw LDR, lux and limit qualification; unavailable/stale values shown explicitly |
| System | Connection/IP, version, uptime, heap/PSRAM, feature initialization, hardware readiness, revision/retry/snapshot diagnostics and request outcomes |

M2 Manual controls are disabled in Automatic mode. Ordinary actions require an authenticated fresh visible status; stale/offline/hidden states become read-only. Authenticated STOP remains attemptable with the current session independently of ordinary action availability. This cannot guarantee delivery during a network failure. Recovery opens a confirmation dialog and still passes the controller's actual clear-fault checks; it never promises movement or repaired hardware.

Sliders/colors/timeouts have explicit draft/application behavior and are not overwritten while being edited. Responses acknowledge a queue ID, then a later matching session/result updates the request history. Queued and controller-accepted requests never display a successful physical operation. Missing responses/results become unconfirmed, with no automatic POST retry. Local history is bounded to eight requests and is cleared on logout.

## Refresh and failure handling

`app.js` separates validation/formatting helpers, API requests, dashboard state and DOM rendering without a large framework. Production data comes only from the authenticated API; synthetic browser fixtures are confined to tests.

Polling is serial at 1500 ms, with a 3000 ms request timeout; a pending poll prevents overlapping GET work. The page pauses polling while hidden, aborts the current GET and refreshes when visible again. Ordinary controls expire after 4500 ms without fresh accepted status. Session/request-generation and snapshot-sequence checks prevent old responses from overwriting newer state. A changed device session marks old pending requests unconfirmed and drops old draft intent. Only status GET is retried; commands are never replayed.

Loading, incompatible data, unauthorized token, timeout and connection-loss states are visible. Unknown sensor data is not rendered as zero/Still, Unknown physical output is distinct from a computed OFF, and unverified curtain position remains Position unknown. Text is assigned through DOM text nodes, not raw server HTML insertion. Request errors are bounded and do not display credentials.

## Verification and limits

Run the dependency-free frontend logic tests:

```powershell
node --test tests/frontend.test.mjs
```

Browser DOM verification uses an optional development-only Playwright Core installation with an existing Chromium-based browser. It exercises the real dashboard sources against explicitly synthetic API responses, not a physical ESP32. See the browser verification script's `--help` and validation.md for the exact command, counts, viewport evidence and limitations from this workstation.

Native tests verify production server policy/command/status components; ESP32 compilation verifies integration and embedded assets. Browser tests verify rendering/interaction and connection-loss behavior. Actual Wi-Fi association, HTTP socket handling, memory/stack behavior under load, serving from ESP32 flash and physical controls remain unverified until an authorized device session. No board has been flashed in this round.
