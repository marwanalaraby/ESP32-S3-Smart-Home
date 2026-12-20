# Team 06 — ESP32-S3 Smart Home submission

German International University (GIU) · Embedded System Architecture · Berlin Winter 2026

| Deliverable | File |
| --- | --- |
| Source code | [Verified source ZIP](ESP32-S3-Smart-Home-Source.zip) or repository root |
| Report | [10-page academic report](ESP32-S3-Smart-Home-Report.pdf) |
| Wiring | [7-sheet wiring PDF](ESP32-S3-Smart-Home-Wiring.pdf) |
| Editable wiring | [Native KiCad project ZIP](ESP32-S3-Smart-Home-KiCad.zip) |
| Additional reference | [Bill of materials](Final-BOM.pdf), [physical commissioning notes](Remaining-Physical-Commissioning.md) |

## Verification

The source archive contains 154 tracked files, all independently compared byte-for-byte via Git blob hashes with source revision [bfefbbba7469](https://github.com/marwanalaraby/ESP32-S3-Smart-Home/commit/bfefbbba7469dadeebaf5f32907062b60a3db2e1). SHA-256: `dc65ea7ef548e7df94e79ecf1cbc8183ce0b3fe0a7cd4a27accee94703e0fc35`. No firmware, configuration, tests or dashboard code were changed in the submission update.

Retained verification for that exact revision: 1,005 native tests, 25 frontend tests, 34 simulated browser checks and four warning-free firmware builds. On 20 December 2026, the supplied archive was independently rechecked: 67 manifest entries matched, both nested ZIP archives passed CRC, 25 frontend tests passed, GPIO/component checks passed, and KiCad 10.0.8 ERC returned zero violations. Firmware compilation and native host tests were not repeated in this review because the pinned PlatformIO dependencies were unavailable; the earlier verified results remain tied to the exact source archive.

The wiring is a proposed low-voltage circuit. Physical qualification, assembly and live evaluation remain separate; all seven hardware gates remain disabled. No physical demonstration results are claimed. Approval of the seven-pixel RGB ring substitution is pending.

Sensor allocation: E2 uses its own PIR; M2 uses its own PIR and LDR; M6 uses BH1750 and two endpoint switches. If the TA's condition requires two sensor devices within each of E2 and M2 rather than separate PIRs, E2 needs further clarification.
