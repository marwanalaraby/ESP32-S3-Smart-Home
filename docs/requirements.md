# Requirements and verification register

Reviewed: 2026-12-12. Scope: Implementation Round 1 for E2, M2 and M6.

## Sources and interpretation

The official source is **Project.pdf, Project Description Berlin Winter 2026 - Smart Home with ESP32-S3**, 9 pages. All nine pages were reviewed. Page references below use the PDF page numbers, starting at 1. The source remains in the course directory outside this repository; it is not redistributed here.

Source SHA-256: `CA6B1B41A9B215146BD9FE39640897AF87D4C6F67490D0658612DEF73E22D891`.

Requirements are paraphrased. Keep these sources distinct:

| Prefix | Authority |
| --- | --- |
| U | Official university specification |
| TA | Teaching-assistant approval reported by the user; no separate approval document was supplied |
| R1 | User's authorized Round 1 implementation scope and engineering constraints |
| D | Engineering decision or proposed verification method; not an invented university requirement |

The common platform on PDF p2 is presented in a table headed **Recommendation**. The common base is required by p1, but the listed implementation options must not all be converted into independent mandates. For example, the PDF allows Arduino-ESP32 or ESP-IDF, MQTT or the ESP32 web server, and several dashboard choices. PlatformIO and concurrent FreeRTOS tasks are recommendations. The user specifically selects PlatformIO and Arduino-ESP32 for this project.

The broad learning outcomes on p1 describe skills such as digital, analog, I2C, SPI, UART and PWM interfacing. They do not require adding unused peripherals or interfaces to the selected feature set.

## Status definitions

| Status | Meaning |
| --- | --- |
| Foundation | Round 1 structure, configuration or documentation addresses the requirement; this is not feature acceptance |
| Planned | Deferred to a later implementation round |
| Physical test pending | Requires inspected wiring and actual hardware evidence |
| Administrative evidence pending | Depends on team, submission or approval records |
| Out of scope | Optional work not selected for Round 1 |

Successful compilation is evidence for a software build only. It does not establish correct board memory operation, electrical compatibility, sensor behavior or actuator safety. Actual build results are recorded in [validation](validation.md) and the Round 1 completion report. No physical test is claimed by this register.

## Official common-platform and team requirements

| ID | PDF source | Requirement or recommendation | Round 1 status and remaining evidence |
| --- | --- | --- | --- |
| U-C01 | p1, project overview; p9 | Build a working ESP32-S3 prototype combining sensing, actuation, connectivity and a user interface, and demonstrate the features live. A physical model house is optional. | Foundation only; integrated physical prototype and live demonstration planned. |
| U-C02 | p1, team rules | Team size is 4 or 5 members. | Administrative evidence pending; team roster is not supplied in this repository. |
| U-C03 | p1, team rules | Implement exactly one easy and two medium features. | E2, M2 and M6 are the user-approved selection. Feature implementation planned. |
| U-C04 | p1, approval and selection | Submit team details and feature choices for approval in week 1. The selection-form deadline is stated as Saturday October 24, 11:59 pm. | User reports TA approval. Submission and separate approval records are not independently verified. |
| U-C05 | p1, uniqueness | Two selected features must not reuse the same main sensor. | Preserve TA-01 below: E2 and M2 use two physically distinct PIR devices. Approval is reported by the user, not inferred from the PDF. |
| U-C06 | pp1-2, common base | Use the common ESP32-S3 platform. DevKitC-1 is recommended; N8R8/N16R8 is especially recommended for camera/audio features. | Waveshare ESP32-S3-WROOM-1-N8R8 is the user-selected controller. Exact delivered board/revision and runtime memory detection require physical confirmation. |
| U-C07 | p1, learning outcomes; p2, power/prototyping recommendations | Drive actuators safely with appropriate power and isolation. The recommended base includes 5 V 3 A power, separate 5-12 V actuator power with common ground, breadboard/perfboard and level shifting for 5 V modules. | Physical test pending. Power distribution, current budget, startup levels and voltage compatibility require review before connecting loads. |
| U-C08 | p2, firmware recommendation | Arduino-ESP32 or ESP-IDF; PlatformIO recommended, with FreeRTOS tasks suggested for concurrent features. | User selects PlatformIO and Arduino-ESP32. Round 1 uses a cooperative non-blocking application structure; custom tasks are not required merely to create placeholders. |
| U-C09 | p2, connectivity recommendation | Wi-Fi with MQTT/Mosquitto or an ESP32 built-in web server; BLE where a feature calls for it. | Wi-Fi/web integration planned. MQTT, BLE and a broker are not mandatory for the selected web-dashboard approach. |
| U-C10 | p2, dashboard recommendation; p4, medium-feature introduction | Provide the connectivity/UI and decision logic or scheduling needed by the selected medium features. Node-RED, Home Assistant, Blynk or a custom ESP32 web page are suggested choices. | User selects a web dashboard. Full dashboard, modes and schedules are deferred. |
| U-C11 | p2, version control | Maintain one shared Git repository per team. | Local repository foundation; remote setup result and teammate-access actions are recorded in the completion report. |
| U-C12 | p1, teamwork; p9, demo | Split tasks, integrate subsystems, test and document; demonstrate team participation and answer questions. | Architecture supports separate feature modules. Team responsibilities, integration evidence and demo preparation remain planned. |

## Official selected-feature requirements

| ID | PDF source | Requirement | Status / planned evidence |
| --- | --- | --- | --- |
| U-E201 | p3, E2 | Use an HC-SR501 PIR for the motion-activated hallway light. | Planned; dedicated E2 PIR identity and future wiring, separate from M2. |
| U-E202 | p3, E2 | Use an LED or a 5 V relay with lamp as the light actuator. | Planned; the user's white-LED option fits the specification. Final drive circuit needs review. |
| U-E203 | p3, E2 | Motion switches the light on; a configurable timeout switches it off. | Planned; verify detection, timeout adjustment, retrigger policy and observed off timing. |
| U-E204 | p3, easy-feature introduction | Easy features use direct local control and need no cloud service. | Preserve local E2 operation when Wi-Fi or the dashboard is unavailable. Physical test pending. |
| U-M201 | p4, M2 | Use an LDR and PIR, a 2-4 channel relay module and a WS2812B strip. | Planned; user selects KY-018, a dedicated HC-SR501, two-channel relay and 15-pixel strip. |
| U-M202 | p4, M2 | Control lights remotely from a web page or phone app over Wi-Fi/MQTT. | Planned; user selects web dashboard. Verify commands and displayed state on the real device. |
| U-M203 | p4, M2 | Provide automatic and manual modes. | Planned; define mode behavior, precedence and transitions, then verify both modes. |
| U-M204 | p4, M2 | Provide schedules. | Planned; define editing, execution and clock-validity behavior. User additionally requests configurable schedules. |
| U-M601 | p4, M6 | Use a BH1750 light sensor and limit switches. | Planned; user selects two mechanical limit switches. Two is a user hardware choice; the PDF does not specify their count. |
| U-M602 | p4, M6 | Use a 28BYJ-48 stepper motor and ULN2003 driver. | Planned; no motor movement in Round 1. Supply, wiring and drive behavior need physical validation. |
| U-M603 | p4, M6 | Open/close curtains according to light level, time of day or dashboard commands. | Planned; the user requests support for all three control sources. Define precedence and safely verify each path. |

## TA condition and user constraints

| ID | Source | Mandatory project constraint | Status / preservation rule |
| --- | --- | --- | --- |
| TA-01 | User-reported TA approval | E2 and M2 must use two physically separate PIR motion sensors. | Keep separate module ownership, state, wiring labels and GPIOs when assigned. Never substitute one shared input for two devices. Retain the TA approval record with team administration when available. |
| R1-01 | User, Tasks 1-3 | Inspect existing tools/projects first; create an isolated PlatformIO/Arduino-ESP32 foundation without overwriting unrelated work. | Foundation; environment and configuration evidence recorded separately. |
| R1-02 | User, hardware and Task 3 | Target Waveshare ESP32-S3-WROOM-1-N8R8: 8 MB flash and 8 MB PSRAM. Validate the board configuration rather than accepting a generic S3 default. | Foundation configuration; actual markings, boot and detected memory remain physical tests. |
| R1-03 | User, Task 4 | Initialize serial, identify the project, show basic diagnostics and provide a non-blocking main loop with integration points. Compile without connected hardware. | Foundation firmware; actual build evidence is separate from runtime evidence. |
| R1-04 | User, Tasks 5 and scope restrictions | Create only minimal useful feature architecture. Do not implement complete E2/M2/M6, dashboard, motor movement or physical relay control in Round 1. | Foundation; review code to ensure no feature GPIO actuation. |
| R1-05 | User, reliability | Do not energize motors or relays without verified wiring; plan predictable startup states and Wi-Fi-disconnection behavior. | No actuator initialization in Round 1. Future hardware enablement requires reviewed startup/off states. |
| R1-06 | User, security and Git | Do not hardcode or commit Wi-Fi passwords or other secrets. Ignore generated builds, binaries, temporary files and sensitive local configuration. | Foundation; staged-file and ignore-rule review required before each commit. |
| R1-07 | User, GitHub | Prefer a private repository named ESP32-S3-Smart-Home. Do not make it public without explicit permission. | Record actual account, URL, visibility and pending actions in the completion report. |
| R1-08 | User, hardware | Ordered hardware is untested. Verify the SN74HCT125N replacement against relevant electrical specifications before use. | Datasheet review can support a design decision; actual output waveform, supply and connected-strip operation remain unverified. |
| R1-09 | User, verification | Run an actual PlatformIO build; do not claim success unless the command completes successfully. Do not infer hardware operation from compilation. No flashing of untested firmware in this round. | Build result and exact command recorded in completion report; hardware testing pending. |

## Official deliverables, dates and evaluation

| ID | PDF source | Deliverable or event | Status |
| --- | --- | --- | --- |
| U-D01 | p9 | Working prototype with every selected feature connected and running. | Planned; physical acceptance pending. |
| U-D02 | p9 | Git repository containing commented firmware and README. | Foundation deliverable. |
| U-D03 | p9 | Wiring diagram in Fritzing or KiCad. | Planned; architecture notes do not replace the diagram. |
| U-D04 | p9 | Final report of 5-10 pages covering architecture, features, tests and problems faced. | Planned; the Round 1 completion report is supporting material, not the final submission. |
| U-D05 | p9 | Code repository, wiring diagram and final report due Thursday December 17, 2026. | Official deadline; no submission time or timezone is specified. |
| U-D06 | p9 | Live demos and questions on Friday December 18, 2026. | Planned. |

As of this review on December 12, 2026, the submission date is five calendar days away. The week-by-week milestones on p9 are explicitly suggested milestones, not substitute submission deadlines. They progress from team approval, through connected platform and first features, to integration, wiring documentation, tests and final report.

| Official grading criterion, p9 | Points | Relevant evidence |
| --- | ---: | --- |
| Easy feature works as described | 15 | E2 demonstration and test records |
| Medium feature 1 works as described | 20 | M2 demonstration and test records |
| Medium feature 2 works as described | 20 | M6 demonstration and test records |
| Integration and user interface | 15 | Simultaneous operation and dashboard demonstration |
| Code quality and repository | 10 | Readable modules, comments, configuration, README and shared history |
| Documentation and wiring diagram | 10 | Final report, test evidence and Fritzing/KiCad diagram |
| Demo and teamwork | 10 | Reliable live demonstration and team answers |
| Total | 100 | Round 1 alone does not establish any functional-feature score |

## Engineering verification plan

The PDF requires working hardware, testing/reporting and a live demo, but does not prescribe numeric pass tolerances or formal test cases. The following are engineering acceptance proposals. Define measurable expectations before running them; record firmware revision, wiring revision, procedure, expected result, observed result and pass/fail. Never mark a planned test as passed.

| ID | Proposed test | Current status |
| --- | --- | --- |
| D-T01 | Build the pinned PlatformIO environment; retain command, exit result and meaningful warnings. | Passed: final standard build exited 0; see [validation](validation.md). This is software verification only. |
| D-T02 | Inspect delivered board/module markings and power arrangement; verify serial startup, chip target, flash size and initialized PSRAM after an authorized hardware bring-up. | Physical test pending. |
| D-T03 | Confirm E2 and M2 use separate physical PIRs and independent inputs; stimulate each individually and check no unintended cross-triggering. | Physical test pending. |
| D-T04 | Verify E2 motion-on, configurable off timeout, repeated-motion behavior and operation without network services. | Physical test pending. |
| D-T05 | Verify M2 PIR/LDR interpretation, both relay channels, strip behavior, remote commands, automatic/manual transitions and schedules. | Physical test pending. |
| D-T06 | Verify BH1750 readings and M6 command sources; review mechanics first, then test both endpoints, homing/calibration if adopted, bounded movement and switch faults. | Physical test pending; no movement in Round 1. |
| D-T07 | Verify reset/power-loss states, sensor failure handling, invalid clock, Wi-Fi loss/recovery and simultaneous operation without starving local control. | Planned integration and physical tests. |
| D-T08 | Inspect secret handling, exposed network endpoints and dashboard state consistency. | Initial repository checks in Round 1; runtime network tests later. |
| D-T09 | Run the final live-demo sequence with all features connected; confirm documentation matches wiring and demonstrate team understanding. | Planned before evaluation. |

## Decisions and unresolved details

These are engineering matters to resolve in later rounds, not hidden university requirements:

- Confirm the exact Waveshare board SKU/revision and connector behavior before selecting a physical upload/monitor port. Record actual flash/PSRAM diagnostics after first authorized bring-up.
- Assign GPIOs only after reviewing the board pinout, memory-reserved pins, boot straps, USB pins and actual wiring. E2 and M2 PIR assignments must remain distinct.
- Review actuator power distribution, common ground, current budget, relay input polarity and reset behavior, LED current limiting, level shifting and startup transients before enabling outputs.
- Establish E2 timeout bounds/default and whether motion extends the timeout. The PDF supplies no numeric values.
- Define M2 PIR/LDR logic, calibration, relay/strip relationship, mode precedence, schedule editing and persistence. No threshold, default color or dimming requirement is stated.
- Define M6 light thresholds/hysteresis, control-source precedence, homing/position representation, travel bounds and fault handling. The PDF does not specify a homing algorithm or travel time.
- Choose time synchronization, local timezone/DST policy, schedule behavior before time is valid and after clock changes, and recovery after Wi-Fi loss. These policies must be documented and tested.
- Select dashboard command validation/authentication and configuration storage without committing credentials. No specific authentication technology is prescribed by the PDF.
- Keep any future implementation plan within the selected mandatory feature scope unless the team explicitly adds bonus work.

## Optional requirements excluded from Round 1

PDF pp2 and 7-9 allow up to 5% bonus. A hard feature or a high-quality model can earn at most 2.5% for that pair, even if both are attempted. Cross-team integration can earn another 2.5%. None is mandatory or selected for this round.

If later selected, hard-feature work requires declaration by week 5, operation on the team's ESP32-S3, a live demo and report coverage. High-quality-model criteria cover four rooms, realistic placement, tidy labelled wiring, serviceability and transport robustness. Cross-team integration requires registration by week 6, an authenticated shared/bridged MQTT broker, a written topic/payload/rate contract, independent operation when the peer is offline, and at least two automations with one in each direction during a joint five-minute demo. These optional obligations must not be silently added to the current implementation scope.
