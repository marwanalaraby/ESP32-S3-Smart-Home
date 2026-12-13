"""Check the complete provisional GPIO allocation against its documentation."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
header = (root / "include/gpio_config.h").read_text(encoding="utf-8")
document = (root / "docs/gpio-map.md").read_text(encoding="utf-8")
code_rows = re.findall(r"constexpr\s+std::uint8_t\s+(k\w+)\s*=\s*(\d+)\s*;", header)
doc_rows = re.findall(r"^\| `(k\w+)` \| (\d+) \|", document, re.MULTILINE)
expected = {
    "kE2Pir", "kE2Led", "kM2Pir", "kM2Ldr", "kM2Relay1", "kM2Relay2",
    "kM2StripData", "kM6Sda", "kM6Scl", "kM6MotorIn1", "kM6MotorIn2",
    "kM6MotorIn3", "kM6MotorIn4", "kM6LimitOpen", "kM6LimitClosed",
}
if len(code_rows) != 15 or len(doc_rows) != 15:
    raise SystemExit("FAIL: expected exactly 15 source and document assignments")
code = {name: int(pin) for name, pin in code_rows}
doc = {name: int(pin) for name, pin in doc_rows}
if set(code) != expected or code != doc:
    raise SystemExit("FAIL: GPIO source/document symbols or values differ")
if len(set(code.values())) != 15 or code["kE2Pir"] == code["kM2Pir"]:
    raise SystemExit("FAIL: GPIO sharing violates the simultaneous allocation")
allowed = (set(range(1, 19)) - {3, 15, 16}) | {21, 47, 48}
if not set(code.values()) <= allowed or not 1 <= code["kM2Ldr"] <= 10:
    raise SystemExit("FAIL: reserved GPIO or non-ADC1 LDR allocation")
print("PASS: 15 unique provisional GPIOs; source/docs match; PIRs separate; reserved resources preserved.")
