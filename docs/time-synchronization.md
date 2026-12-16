# Time synchronization - Round 6

Implemented sources: `src/services/time/civil_time.*`, `sync_retry.h`, and the SNTP adapter in `src/services/services.cpp`. These are engineering choices supporting PDF M2 schedules and M6 time-of-day control; the university does not prescribe these numerical policies.

## Ownership and trust

The CPU0 storage/SNTP worker configures the pinned ESP-IDF 4.4.7 `esp_sntp` API in immediate poll mode. It uses `pool.ntp.org` and `time.cloudflare.com`, with a 15-minute synchronization interval. DNS/SNTP work never calls a feature controller. The notification callback transfers UTC seconds, fractional milliseconds, `esp_timer` monotonic milliseconds and the active network epoch through a one-entry overwrite mailbox. The Arduino loop alone accepts evidence into `TrustedClock` and propagates trust to M2/M6.

Boot never trusts an existing system clock or a saved value. A sample must have a plausible supported date, valid microseconds, the current connected epoch and a nondecreasing monotonic timestamp. Time is projected from the sample's monotonic anchor, preserving its subsecond phase. No blocking `getLocalTime()` or polling delay is used in the control loop. The application does not infer synchronization from a plausible `time()` value.

| Event | Policy |
| --- | --- |
| First connection / changed epoch | Start a new SNTP attempt; remain untrusted until evidence arrives |
| First attempt receives no callback | Stop after 30 seconds; restart after 1, 2, 4, 8, 16, 32, then at most 60 seconds between attempts |
| Successful synchronization | Reset retry delay; allow normal 15-minute polls |
| No callback after prior success | Restart after 20 minutes without a new callback |
| Sample age reaches 30 minutes | Revoke clock trust, even if Wi-Fi still appears connected |
| Disconnect / network revision changes | Revoke trust immediately; cancel/restart SNTP as appropriate |
| Forward/backward correction greater than two seconds | Advance execution generation; scheduler skips the new current minute |
| Smaller correction | Preserve generation; minute progression, durable date claims and freshness checks still prevent replay |
| Restart | Discard trust/history; require a new synchronization |

The worker checks lifecycle policy approximately every 20 ms. Trust expiry and retry deadlines use 64-bit monotonic milliseconds. Existing E2/M2 inactivity and M6 motion deadlines remain their existing rollover-safe monotonic timers, never civil timestamps. A clock fault prevents new scheduled commands; existing controller behavior remains authoritative and does not automatically resume movement.

## Berlin calendar

Default timezone is **Europe/Berlin**. On ESP32 the supported newlib timezone facilities use `CET-1CEST,M3.5.0/2,M10.5.0/3` with `tzset`, `localtime_r` and `mktime`. On Windows host tests use the installed `W. Europe Standard Time` dynamic timezone and Win32 conversion APIs. No hand-written calendar/DST transition engine was added. The POSIX setting represents current Berlin rules, not a future legislative guarantee.

The supported UTC range is **2024-01-01 inclusive to 2038-01-01 exclusive**, with local occurrence years 2024..2037. This deliberately stays within the pinned SDK's signed 32-bit `time_t` range. Dates outside it fail closed. Leap days, weekday calculation (Monday=0), midnight, CET/CEST and both transitions have host tests. Round-trip conversion rejects nonexistent local times; ambiguous autumn candidates choose the earliest UTC instant. Date searches probe from local noon so a late-night search before the spring change cannot skip the following date.

## API and verification limits

`GET /api/time` returns the unified authenticated service snapshot described in [API reference](api-reference.md). `time` reports `trusted`, `reason`, `timezone`, `generation`, `utc`, `local` and `last_sync_utc`. Before trust, current UTC/local values are null; a previous successful synchronization remains diagnostic only. `/api/status` also includes `services.time` trust metadata. There is no API for setting time or declaring it trusted.

Host tests execute the production calendar, trust and retry policies. The ESP32 adapter compiles against the pinned SDK. Actual DNS, UDP/123 reachability, callback timing, drift, task stack margins and restoration on the board remain unverified. Standard SNTP is unauthenticated: a hostile time server/LAN may provide false but plausible time. Epoch/freshness checks are replay controls, not cryptographic proof of UTC. No TLS/NTS infrastructure was added.

Primary implementation references: [ESP-IDF 4.4.7 system time](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/system_time.html), [Windows UTC-to-local conversion](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-systemtimetotzspecificlocaltimeex), and [Windows local-to-UTC conversion](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-tzspecificlocaltimetosystemtimeex).
