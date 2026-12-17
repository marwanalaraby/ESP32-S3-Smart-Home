## S2B storage resource grants

Every application journal save reserves a Flash lease before handoff. An exact terminal job/lease acknowledgment after commit and readback releases it. Flash, motion and RGB waveform ownership exclude one another. Timeout quarantines the resource rather than releasing it. Qualification and movement permission are never persisted. The existing journal format, replay protections and safe user preferences remain unchanged.

## Retained design details / historical round evidence


# Persistent configuration - Round 6

## Round 7A framework startup correction

The application journal does not erase NVS, but inspection found Arduino 2.0.17 itself can format on two initialization errors before application code. The new startup linker guard converts those errors to a non-formatting failure while retaining the original code for diagnostics; the service refuses storage after failed initialization. Thus incompatible/full startup storage requires recovery rather than automatic erasure. Normal NVS writes remain unchanged. Physical validation is pending.


`src/services/configuration/` contains the pure schema, strict mutation parser and journal. `ServiceCore` serializes staged updates and acknowledgement-driven installation. The CPU0 service worker alone opens/writes ESP-IDF NVS; HTTP handlers only enqueue typed requests. The Arduino loop alone applies committed settings to feature controllers.

## Schema 1 and safe restoration

| Group | Stored values / accepted bounds |
| --- | --- |
| Metadata | Schema 1; nonzero configuration revision, next schedule ID and next event sequence; overflow fails closed |
| E2 | Timeout 1..3600000 ms |
| M2 | Timeout 1..3600000 ms; 12-bit ADC threshold and positive hysteresis with both threshold +/- hysteresis within 0..4095; higher/lower darkness polarity; operator-confirmed calibration flag; RGB and brightness 0..255; Automatic preference |
| M6 | Dark < bright <=54612 lux; stable duration 1..600000 ms; cooldown 5000..60000 ms; Automatic preference |
| Schedules | Up to 16 validated weekly definitions, enabled state, updated revision and last-claim date; reserved global sequence counter |

M2's existing 60000 ms PIR warm-up, 100 ms acquisition interval and 1000 ms freshness remain fixed. M6 motion/homing deadlines, direction, electrical gates and travel calibration are not user settings here. Sensor calibration confirmation is an operator statement; saving it does not establish a physical measurement.

All saved RGB preference output-on flags must be false. Automatic preferences are remembered and displayed **without rearming the mode on restart**. Existing initialization still starts Manual, outputs off/inhibited and curtain position unknown. No active movement, coil state, homing, position, fault clearance, remote command queue, trusted clock or execution permission is restored. Actual controller faults and safety state are not reset by applying settings. Changing M6 light settings resets its dwell evidence and stops existing light-origin intent with a STOP hold; identical settings are a no-op.

The hallway card's existing Apply command remains a transient runtime adjustment. **Saved settings > Hallway** explicitly persists the default and applies it after commit. Similarly, ordinary RGB/color controls are transient; the Saved settings RGB fields persist preferences. A later transient edit need not equal the saved next-boot default. Mode preference checkboxes are not mode switches.

## NVS layout and transaction

Namespace `smart-home-v1` contains alternating blob keys `record-a` and `record-b` in the existing NVS partition. No partition/GPIO/platform change was made. Each blob contains compact JSON followed by four little-endian CRC32 bytes; the record limit is 8192 bytes and the JSON workspace is fixed at 16384 bytes. JSON root keys are `schema`, `generation`, `revision`, `next_id`, `next_event`, `e2`, `m2`, `rgb`, `m6`, `schedules`. Compact arrays preserve the fields declared by the production encoder/decoder; this is internal storage, not the public API shape.

Load verifies size, CRC, schema, exact required shape/types, bounds, identities and cross-field consistency for each slot, choosing the highest valid generation. Save verifies the currently active slot before overwriting the inactive one, writes with `nvs_set_blob` and `nvs_commit`, then compares a complete readback before acknowledging success. The previous valid record remains available if an inactive write is interrupted. Normal operation never erases/reformats NVS automatically.

| Storage condition | Visible result / policy |
| --- | --- |
| Both slots missing | `empty`: safe defaults, writable; no boot-only write |
| Valid record | `ready`: use complete validated settings |
| Damaged newer slot / intact previous slot | Recover previous complete record; its later lost settings/claims cannot be reconstructed |
| No valid record / corrupt or partial data | `corrupt`: safe defaults, read-only |
| Valid checksum but unsupported schema | `unsupported_schema`: defaults, read-only even if an older supported record exists |
| Read failure | `read_failed`: defaults, read-only; do not silently select possibly stale data |
| Write or exact readback failure | `write_failed`: retain old live settings, read-only; no schedule delivery |

There is **no automatic schema migration** in this first version. Future migration requires an explicit reviewed decoder; unknown versions must not be overwritten. Recovery from read-only conditions requires diagnosis/restart or separately reviewed maintenance, not a dashboard erase button. Actual power-loss behavior and NVS capacity/endurance must be measured on the board.

## Endurance, responsiveness and confidentiality

Only deliberate changed settings and due-occurrence claims generate writes. Equal settings return `unchanged`, without revision churn or flash traffic. Sensor samples, status refreshes and time sync are never persisted. There is one outstanding job, a two-request transport queue and an eight-result ring. Write starts are separated by at least two seconds after the previous completion; a claim arriving in cooldown is skipped rather than delayed beyond its window. Busy updates are rejected explicitly. Requests expire after 1000 ms before staging and cannot survive an epoch change.

The worker uses a 12288-byte stack and one-entry job/reply mailboxes. Loop mutex acquisition never waits; flash jobs are not handed off while logical motor energization is already active. ESP32 flash writes can nevertheless suspend cache on both cores, and an asynchronous write may overlap later activity. This is **not a hard real-time guarantee**. Physical output gates remain false; measure flash/loop/limit/STOP latency and review arbitration before enabling a real motor.

The store contains no API token, Wi-Fi password or session nonce. Existing ignored-source credential provisioning and `WiFi.persistent(false)` are unchanged. Settings, schedule habits and CRC records are not encrypted/authenticated; firmware/device access or a bearer-authorized operator can change them. Primary storage reference: [ESP-IDF 4.4.7 NVS](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/storage/nvs_flash.html).
