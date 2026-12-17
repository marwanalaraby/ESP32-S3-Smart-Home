#pragma once
#include "../src/hardware/qualification.h"
namespace commissioned {
// No measurements have been supplied. Never replace these with guessed values,
// dashboard preferences, or an NVS-restored permission bit.
inline const hardware::Qualification &profile() { return hardware::uncommissioned(); }
constexpr unsigned kSchema = 1, kRecord = 0;
} // namespace commissioned
