"""Check all Nano-M native GPIO assignments and printed header labels."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
header = (root / "include/gpio_config.h").read_text(encoding="utf-8")
document = (root / "docs/gpio-map.md").read_text(encoding="utf-8")
code_rows = re.findall(r"constexpr\s+std::uint8_t\s+(k\w+)\s*=\s*(\d+)\s*;", header)
doc_rows = re.findall(r"^\| `(k\w+)` \| (\d+) \|", document, re.MULTILINE)
expected = {
    "kE2Pir", "kE2Led", "kM2Pir", "kM2Ldr", "kM2Relay1", "kM2Relay2",
    "kM2StripData", "kM2StripEnable", "kM6Sda", "kM6Scl", "kM6MotorIn1", "kM6MotorIn2",
    "kM6MotorIn3", "kM6MotorIn4", "kM6LimitOpen", "kM6LimitClosed",
}
if len(code_rows) != 16 or len(doc_rows) != 16:
    raise SystemExit("FAIL: expected exactly 16 source and document assignments")
code = {name: int(pin) for name, pin in code_rows}
doc = {name: int(pin) for name, pin in doc_rows}
if set(code) != expected or code != doc:
    raise SystemExit("FAIL: GPIO source/document symbols or values differ")
if len(set(code.values())) != 16 or code["kE2Pir"] == code["kM2Pir"]:
    raise SystemExit("FAIL: GPIO sharing violates the simultaneous allocation")
allowed = (set(range(1, 15)) - {3}) | {17, 21, 38, 47}
if not set(code.values()) <= allowed or not 1 <= code["kM2Ldr"] <= 10:
    raise SystemExit("FAIL: reserved GPIO or non-ADC1 LDR allocation")
pinout = (root / "include/nano_pinout.h").read_text(encoding="utf-8")
labels = {label: int(pin) for label, pin in re.findall(r"#define NANO_GPIO_(\w+) (\d+)", pinout)}
mapped = re.findall(r"^\| `(k\w+)` \| (\d+) \| [^|]+ \| `(\w+)` \|", document, re.MULTILINE)
if len(mapped) != 16 or any(labels.get(label) != int(pin) for _, pin, label in mapped):
    raise SystemExit("FAIL: documented printed Nano labels differ from native GPIOs")
if code['kM6Sda'] != labels['A4'] or code['kM6Scl'] != labels['A5']:
    raise SystemExit("FAIL: BH1750 must use Nano A4/A5 with native arguments")
print("PASS: 16 unique Nano GPIOs and printed headers match; separate PIRs, ADC1 and reserved resources preserved.")
