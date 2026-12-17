## S2B resource-aware delivery

Durable occurrence claims remain mandatory. After terminal storage acknowledgment releases the lease, delivery revalidates age, trusted clock, configuration revision, mode, faults, STOP, sensors and common M6 movement permission. Busy, expired and superseded occurrences remain consumed and are not replayed. Startup/current-minute skip behavior, Berlin DST and weekly recurrence remain unchanged.

## Retained design details / historical round evidence


# Scheduling - Round 6

The hardware-independent engine in `src/services/scheduling/` discovers events. `ServiceCore` claims them durably, then submits them through existing M2/M6 interfaces from the Arduino loop. It has no motor, relay, GPIO or sensor implementation. All physical gates remain disabled.

## Definitions and CRUD

At most **16 schedules** are stored. Each has a server-assigned monotonically increasing ID, enabled flag, target, action, local hour/minute, Monday-bit0 through Sunday-bit6 weekday mask (1..127), updated configuration revision and durable last-claimed local date. M2 stores a complete scene: relay 1, relay 2 and strip on/off booleans, RGB and brightness bytes. M6 supports Open or Close only. No interval, monthly, arbitrary script, homing or user-supplied event sequence is accepted.

Create, list/read, update, delete and enable/disable use the [authenticated API](api-reference.md) and dashboard. Clients can list a feature by filtering the returned `target` field; no extra unbounded endpoint is needed. IDs are not reused after deletion. Every change requires the last observed configuration `revision`; stale edits cannot overwrite newer configuration. Enabled schedules for the same feature/time with overlapping weekdays are rejected to avoid contradictory simultaneous actions. Different features may share a minute. Disabled conflicting definitions may be retained, but enabling revalidates conflicts.

## Occurrence policy

| Condition | Deterministic behavior |
| --- | --- |
| Initial synchronization, restoration, major correction or saved definition change | Seed and skip the current minute; begin observing subsequent boundaries |
| Ordinary due minute | Discover only across consecutive UTC minutes and within seconds 0 or 1 |
| Late polling, skipped minute or storage cooldown | Consume/skip the window; no catch-up queue |
| Spring nonexistent local time | Skip that day's occurrence |
| Autumn repeated local time | Only the first UTC occurrence can qualify |
| Repeated polling | Minute observation prevents rediscovery |
| Backward date correction | A schedule's durable date high-water mark prevents earlier/same dates from executing |
| Disabled, deleted or modified definition | Revalidate enabled state and revision; no obsolete dispatch |
| Network/time loss | Stop discovering; revoke delivery eligibility |

`next_utc` is strictly future, respects enabled definitions and durable claimed dates, and is null while untrusted, read-only or not yet computed. It is a calendar prediction, not a promise of actuator eligibility. To bound control-loop work the encoder computes at most one schedule's next occurrence per 250 ms snapshot: a full table can take about four seconds to populate after invalidation. Local-noon date probes avoid DST date skipping.

## Claim before delivery

All due definitions in one minute form a bounded batch. Before any controller submission, the service persists their local-date claims and reserves monotonically increasing event sequences in the same journal transaction. Claim writes do not change the browser configuration revision. After successful commit/readback, delivery rechecks current trust generation, unchanged configuration revision, enabled ID, matching claim, UTC age less than two seconds and monotonic age less than 2000 ms. Expired acknowledgements cannot cause a late start.

A rejected, cancelled or expired claimed event stays consumed. Failed storage causes no delivery and makes storage read-only. A power loss after claim but before action may lose an event; this is intentional **at-most-once attempted delivery**, not exactly-once physical execution. Boot does not catch up or resume interrupted movement. Corruption fallback can recover only the surviving record's definitions/high-water marks; it cannot reconstruct a later lost claim. Reinitializing/erasing storage loses durable history and must be treated as a maintenance action. CRC is corruption detection, not tamper protection.

## Feature restrictions

M2 receives the existing complete `LightingRequest` through `submitSchedule`. Manual mode protects explicit requests; Automatic mode and trusted clock are mandatory. ON intent still passes existing confirmed-calibration, valid fresh PIR/LDR and dark-motion logic. Scheduler acceptance describes logical scene processing; it cannot demonstrate relay/RGB operation.

M6 receives the existing schedule structure with reserved sequence and actual event age. The controller retains its RAM sequence ledger in addition to the service's durable claims. Automatic mode, verified clock, credible fresh limits, known endpoint, driver/direction readiness, settling, deadlines and fault policy remain mandatory. No scheduled homing or automatic fault recovery exists. A priority STOP is dispatched before service deliveries and cancels pending/deliverable M6 claims, including claims awaiting flash acknowledgement. Consumed cancelled claims are never retried. Settings changes preserve faults, position, motion deadlines and the replay ledger.

The bounded `scheduled_results` ring reports `accepted`, `already_at_target`, `rejected`, `expired`, `cancelled` or `skipped`, with reasons. Accepted is logical only. `/api/status` continues to distinguish requested/computed state from unknown physical feedback. Hardware, flash latency and integrated Wi-Fi/schedule behavior remain device tests, listed in [validation](validation.md).
