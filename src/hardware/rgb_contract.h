#pragma once
#include <cstddef>
#include <cstdint>
namespace hardware {
namespace rgb {
// Actual purchased ring. Fifteen is explicit codec alternative coverage only.
constexpr std::size_t kConfiguredPixels = 7;
constexpr bool reviewedPixels(std::size_t n) { return n == 7 || n == 15; }
constexpr std::size_t bytesFor(std::size_t n) { return reviewedPixels(n) ? n * 3 : 0; }
constexpr std::size_t symbolsFor(std::size_t n) {
    return reviewedPixels(n) ? bytesFor(n) * 8 + 1 : 0;
}
constexpr std::uint32_t kResetUs = 300;
constexpr std::uint32_t wireUs(std::size_t n) {
    return reviewedPixels(n) ? static_cast<std::uint32_t>(n * 30 + kResetUs) : 0;
}
// ceil(waveform+latch milliseconds) plus 9 ms worker scheduling allowance.
// This diagnostic policy is not a measured real-time guarantee.
constexpr std::uint32_t deadlineMs(std::size_t n) {
    return reviewedPixels(n) ? (wireUs(n) + 999) / 1000 + 9 : 0;
}
constexpr std::uint32_t kDeadlineMs = deadlineMs(kConfiguredPixels);
static_assert(reviewedPixels(kConfiguredPixels), "Select an explicitly reviewed RGB count");
static_assert(bytesFor(kConfiguredPixels) == 21, "Submission component is a seven-pixel RGB ring");
} // namespace rgb
} // namespace hardware
