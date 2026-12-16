#pragma once

namespace startup_storage {
// Arduino 2.0.17 formats NVS when these two init errors escape. Retain the
// original error diagnostically but expose a non-formatting failure to it.
constexpr int initializationResult(int observed,int noFreePages,int newerVersion,int recoveryRequired) {
    return observed==noFreePages || observed==newerVersion?recoveryRequired:observed;
}
int observedInitializationResult();
} // namespace startup_storage
